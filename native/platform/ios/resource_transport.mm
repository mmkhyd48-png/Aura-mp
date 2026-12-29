#import <Foundation/Foundation.h>
#include "resource_transport.hpp"
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <fstream>
#include <vector>

@interface AuraResourceDownload : NSObject<NSURLSessionDownloadDelegate>
@property(nonatomic, copy) void (^completion)(NSURL*, NSError*);
@property(nonatomic, copy) NSURL* destination;
@property(nonatomic) NSUInteger maximumBytes;
@end

@implementation AuraResourceDownload
- (void)URLSession:(NSURLSession*)session downloadTask:(NSURLSessionDownloadTask*)task
 didWriteData:(int64_t)bytesWritten totalBytesWritten:(int64_t)totalBytesWritten
 totalBytesExpectedToWrite:(int64_t)totalBytesExpectedToWrite {
    if (totalBytesWritten > (int64_t)self.maximumBytes ||
        (totalBytesExpectedToWrite > 0 && totalBytesExpectedToWrite > (int64_t)self.maximumBytes)) {
        [task cancel];
    }
}
- (void)URLSession:(NSURLSession*)session downloadTask:(NSURLSessionDownloadTask*)task
 didFinishDownloadingToURL:(NSURL*)location {
    const auto status = [task.response isKindOfClass:NSHTTPURLResponse.class]
        ? [(NSHTTPURLResponse*)task.response statusCode] : 0;
    NSNumber* fileSize = nil;
    if (status < 200 || status >= 300 ||
        ![location getResourceValue:&fileSize forKey:NSURLFileSizeKey error:nil] ||
        !fileSize || fileSize.unsignedLongLongValue == 0 ||
        fileSize.unsignedLongLongValue > self.maximumBytes) {
        if (self.completion) self.completion(nil, [NSError errorWithDomain:@"com.auramp.resource"
            code:1 userInfo:nil]);
        return;
    }
    NSError* error = nil;
    // A UUID destination is unique to this request; never overwrite another request.
    if (![[NSFileManager defaultManager] moveItemAtURL:location toURL:self.destination error:&error]) {
        if (self.completion) self.completion(nil, error);
        return;
    }
    if (self.completion) self.completion(self.destination, nil);
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    if (error && self.completion) self.completion(nil, error);
}
@end

namespace {
static constexpr std::uint32_t kMaxResourceSize = 64u * 1024u * 1024u;

// Delegate blocks have shared state, never a raw transport owner. Results are
// delivered on the gameplay/main thread, serialized against view/session teardown.
struct Job {
    NSURLSession* session;
    NSURLSessionDownloadTask* task;
    NSURL* destination;
    aura::ResourceTransport::Completion callback;
};
struct State {
    std::atomic<std::uint64_t> next{1};
    std::mutex mutex;
    bool accepting = true;
    std::unordered_map<std::uint64_t, Job> jobs;
};
void dispose(Job& job, bool keepFile) {
    [job.task cancel];
    [job.session invalidateAndCancel];
    if (!keepFile) [[NSFileManager defaultManager] removeItemAtURL:job.destination error:nil];
}

class IosResourceTransport final : public aura::ResourceTransport {
public:
    ~IosResourceTransport() override {
        std::unordered_map<std::uint64_t, Job> jobs;
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            state_->accepting = false;
            jobs.swap(state_->jobs);
        }
        for (auto& pair : jobs) dispose(pair.second, false);
    }
    std::uint64_t fetch(aura::ResourceRequest request, Completion completion) override {
        if (request.url.empty() || request.expected_size > kMaxResourceSize || !completion) return 0;
        NSURL* url = [NSURL URLWithString:[NSString stringWithUTF8String:request.url.c_str()]];
        if (!url || !url.host || !([url.scheme.lowercaseString isEqualToString:@"https"] ||
                                   [url.scheme.lowercaseString isEqualToString:@"http"])) return 0;
        const auto state = state_;
        const auto token = state->next.fetch_add(1);
        const auto expected_size = request.expected_size;
        const auto expected_checksum = request.checksum;
        NSString* suffix = url.pathExtension.lowercaseString;
        if (![suffix isEqualToString:@"dff"] && ![suffix isEqualToString:@"txd"]) suffix = @"part";
        NSString* name = [NSString stringWithFormat:@"aura-%@.%@", NSUUID.UUID.UUIDString, suffix];
        NSURL* destination = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
        NSMutableURLRequest* http = [NSMutableURLRequest requestWithURL:url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30.0];
        AuraResourceDownload* delegate = [AuraResourceDownload new];
        delegate.destination = destination;
        delegate.maximumBytes = expected_size ? expected_size : kMaxResourceSize;
        delegate.completion = ^(NSURL* file, NSError* error) {
            // Validate the downloaded file off the render thread.
            aura::ResourceResult result;
            if (file && !error) {
                std::ifstream input(file.path.UTF8String, std::ios::binary | std::ios::ate);
                const auto end = input.tellg();
                if (end > 0 && static_cast<std::uint64_t>(end) <= kMaxResourceSize) {
                    const auto size = static_cast<std::size_t>(end);
                    input.seekg(0);
                    std::vector<std::uint8_t> bytes(size);
                    input.read((char*)bytes.data(), (std::streamsize)size);
                    result.size = static_cast<std::uint32_t>(size);
                    result.checksum = aura::resource_crc32(bytes.data(), size);
                    result.ok = static_cast<bool>(input) &&
                        (!expected_size || expected_size == size) &&
                        (!expected_checksum || expected_checksum == result.checksum);
                    if (result.ok) result.path = file.path.UTF8String ?: "";
                }
            }
            dispatch_async(dispatch_get_main_queue(), ^{
                Job job;
                bool found = false;
                {
                    std::lock_guard<std::mutex> lock(state->mutex);
                    auto it = state->jobs.find(token);
                    if (state->accepting && it != state->jobs.end()) {
                        job = std::move(it->second);
                        state->jobs.erase(it);
                        found = true;
                    }
                }
                // A late delegate after cancel/destruction must remove its file
                // and must never dereference the previous GameplaySession.
                if (!found) {
                    if (file) [[NSFileManager defaultManager] removeItemAtURL:file error:nil];
                    return;
                }
                dispose(job, result.ok);
                if (job.callback) job.callback(result);
            });
        };
        NSOperationQueue* queue = [[NSOperationQueue alloc] init];
        queue.maxConcurrentOperationCount = 1;
        NSURLSession* session = [NSURLSession sessionWithConfiguration:NSURLSessionConfiguration.ephemeralSessionConfiguration delegate:delegate delegateQueue:queue];
        NSURLSessionDownloadTask* task = [session downloadTaskWithRequest:http];
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (!state->accepting) { [session invalidateAndCancel]; return 0; }
            state->jobs.emplace(token, Job{session, task, destination, std::move(completion)});
        }
        [task resume];
        return token;
    }
    void cancel(std::uint64_t token) override {
        Job job;
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            auto it = state_->jobs.find(token);
            if (it == state_->jobs.end()) return;
            job = std::move(it->second);
            state_->jobs.erase(it);
        }
        dispose(job, false);
    }
private:
    const std::shared_ptr<State> state_ = std::make_shared<State>();
};
}
namespace aura { std::unique_ptr<ResourceTransport> make_ios_resource_transport() { return std::make_unique<IosResourceTransport>(); } }
