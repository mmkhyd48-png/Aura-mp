#import <Foundation/Foundation.h>
#include "resource_transport.hpp"
#include <atomic>
#include <unordered_map>
#include <fstream>
#include <vector>

static constexpr std::uint32_t kMaxResourceSize = 64u * 1024u * 1024u;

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
    NSError* error = nil;
    [[NSFileManager defaultManager] removeItemAtURL:self.destination error:nil];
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
class IosResourceTransport final : public aura::ResourceTransport {
    struct Pending {
        NSURLSession* session;
        Completion callback;
    };
    // The Metal host issues requests, cancels them and tears down on the main
    // queue. Delegate queues only perform I/O and never dereference the host.
    using Requests = std::unordered_map<std::uint64_t, Pending>;
    std::shared_ptr<Requests> requests_ = std::make_shared<Requests>();
public:
    IosResourceTransport() = default;
    ~IosResourceTransport() override {
        for (auto& entry : *requests_) [entry.second.session invalidateAndCancel];
    }
    std::uint64_t fetch(aura::ResourceRequest request, Completion completion) override {
        if (request.url.empty() || request.expected_size > kMaxResourceSize || !completion) return 0;
        NSURL* url = [NSURL URLWithString:[NSString stringWithUTF8String:request.url.c_str()]];
        if (!url || !url.scheme || !url.host) return 0;
        const auto token = _next.fetch_add(1);
        NSString* name = [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"part"];
        NSURL* destination = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
        NSMutableURLRequest* http = [NSMutableURLRequest requestWithURL:url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30.0];
        AuraResourceDownload* delegate = [AuraResourceDownload new];
        delegate.destination = destination;
        delegate.maximumBytes = request.expected_size ? request.expected_size : kMaxResourceSize;
        const std::weak_ptr<Requests> pending = requests_;
        delegate.completion = ^(NSURL* file, NSError* error) {
            aura::ResourceResult result;
            if (file && !error) {
                std::ifstream input(file.path.UTF8String, std::ios::binary | std::ios::ate);
                const auto end = input.tellg();
                if (end > 0 && static_cast<std::uint64_t>(end) <= kMaxResourceSize) {
                    const auto size = static_cast<std::size_t>(end); input.seekg(0);
                    std::vector<std::uint8_t> bytes(size); input.read((char*)bytes.data(), (std::streamsize)size);
                    result.ok = static_cast<bool>(input) && (!request.expected_size || request.expected_size == size);
                    result.size = static_cast<std::uint32_t>(size); result.checksum = aura::resource_crc32(bytes.data(), size);
                    result.path = file.path.UTF8String ?: "";
                }
            }
            dispatch_async(dispatch_get_main_queue(), ^{
                auto requests = pending.lock();
                if (requests && requests->count(token)) {
                    auto entry = std::move(requests->at(token));
                    requests->erase(token);
                    [entry.session finishTasksAndInvalidate];
                    entry.callback(result);
                } else if (file) {
                    [[NSFileManager defaultManager] removeItemAtURL:file error:nil];
                }
            });
        };
        NSOperationQueue* queue = [[NSOperationQueue alloc] init]; queue.maxConcurrentOperationCount = 1;
        NSURLSession* session = [NSURLSession sessionWithConfiguration:NSURLSessionConfiguration.defaultSessionConfiguration delegate:delegate delegateQueue:queue];
        NSURLSessionDownloadTask* task = [session downloadTaskWithRequest:http];
        requests_->emplace(token, Pending{session, std::move(completion)});
        [task resume];
        return token;
    }
    void cancel(std::uint64_t token) override {
        auto it = requests_->find(token);
        if (it == requests_->end()) return;
        [it->second.session invalidateAndCancel];
        requests_->erase(it);
    }
private:
    std::atomic<std::uint64_t> _next{1};
};
}
namespace aura { std::unique_ptr<ResourceTransport> make_ios_resource_transport() { return std::make_unique<IosResourceTransport>(); } }
