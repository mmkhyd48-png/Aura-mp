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
static constexpr std::uint32_t kMaxResourceSize = 64u * 1024u * 1024u;

class IosResourceTransport final : public aura::ResourceTransport {
public:
    IosResourceTransport() = default;
    ~IosResourceTransport() override {
        _alive->store(false);
        cancel_all();
    }
    std::uint64_t fetch(aura::ResourceRequest request, Completion completion) override {
        if (request.url.empty() || request.expected_size > kMaxResourceSize || !completion) return 0;
        NSURL* url = [NSURL URLWithString:[NSString stringWithUTF8String:request.url.c_str()]];
        if (!url || !url.scheme || !url.host) return 0;
        const auto token = _next.fetch_add(1);
        const auto expected_size = request.expected_size;
        NSString* name = [NSString stringWithFormat:@"aura-%llu.part", (unsigned long long)token];
        NSURL* destination = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
        NSMutableURLRequest* http = [NSMutableURLRequest requestWithURL:url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30.0];
        AuraResourceDownload* delegate = [AuraResourceDownload new];
        delegate.destination = destination;
        delegate.maximumBytes = expected_size ? expected_size : kMaxResourceSize;
        std::shared_ptr<std::atomic<bool>> alive = _alive;
        IosResourceTransport* self = this;
        delegate.completion = ^(NSURL* file, NSError* error) {
            if (!alive->load()) return;
            aura::ResourceResult result;
            if (file && !error) {
                std::ifstream input(file.path.UTF8String, std::ios::binary | std::ios::ate);
                const auto end = input.tellg();
                if (end > 0 && static_cast<std::uint64_t>(end) <= kMaxResourceSize) {
                    const auto size = static_cast<std::size_t>(end); input.seekg(0);
                    std::vector<std::uint8_t> bytes(size); input.read((char*)bytes.data(), (std::streamsize)size);
                    result.ok = static_cast<bool>(input) && (!expected_size || expected_size == size);
                    result.size = static_cast<std::uint32_t>(size); result.checksum = aura::resource_crc32(bytes.data(), size);
                    result.path = file.path.UTF8String ?: "";
                }
            }
            self->finish(token, std::move(result));
        };
        NSOperationQueue* queue = [[NSOperationQueue alloc] init]; queue.maxConcurrentOperationCount = 1;
        NSURLSession* session = [NSURLSession sessionWithConfiguration:NSURLSessionConfiguration.defaultSessionConfiguration delegate:delegate delegateQueue:queue];
        NSURLSessionDownloadTask* task = [session downloadTaskWithRequest:http];
        { std::lock_guard<std::mutex> lock(_mutex); _sessions[token] = session; _delegates[token] = delegate; _tasks[token] = task; _callbacks[token] = std::move(completion); }
        [task resume];
        return token;
    }
    void cancel(std::uint64_t token) override { std::lock_guard<std::mutex> lock(_mutex); auto it=_tasks.find(token); if(it!=_tasks.end()){[it->second cancel]; _tasks.erase(it);} _delegates.erase(token); _callbacks.erase(token); }
private:
    void finish(std::uint64_t token, aura::ResourceResult result) {
        Completion cb;
        {
            std::lock_guard<std::mutex> lock(_mutex);
            auto cbIt = _callbacks.find(token);
            if (cbIt != _callbacks.end()) {
                cb = std::move(cbIt->second);
                _callbacks.erase(cbIt);
            }
            auto sessionIt = _sessions.find(token);
            if (sessionIt != _sessions.end()) {
                [sessionIt->second invalidateAndCancel];
                _sessions.erase(sessionIt);
            }
            _tasks.erase(token);
            _delegates.erase(token);
        }
        if (cb) cb(std::move(result));
    }
    void cancel_all() { std::lock_guard<std::mutex> lock(_mutex); for(auto& p:_tasks)[p.second cancel]; for(auto& p:_sessions)[p.second invalidateAndCancel]; _sessions.clear(); _tasks.clear(); _delegates.clear(); _callbacks.clear(); }
    std::shared_ptr<std::atomic<bool>> _alive{std::make_shared<std::atomic<bool>>(true)};
    std::atomic<std::uint64_t> _next{1}; std::mutex _mutex;
    std::unordered_map<std::uint64_t, NSURLSession*> _sessions;
    std::unordered_map<std::uint64_t, NSURLSessionDownloadTask*> _tasks; std::unordered_map<std::uint64_t, AuraResourceDownload*> _delegates; std::unordered_map<std::uint64_t, Completion> _callbacks;
};
}
namespace aura { std::unique_ptr<ResourceTransport> make_ios_resource_transport() { return std::make_unique<IosResourceTransport>(); } }
