#import <Foundation/Foundation.h>

// NSURLSession adapter for the shared ResourceTransport contract. The bridge
// is intentionally isolated from RakNet/render threads; native host wiring can
// forward completion to the C++ callback and atomically rename the .part file.
@interface AuraResourceDownload : NSObject<NSURLSessionDownloadDelegate>
@property(nonatomic, copy) void (^completion)(NSURL*, NSError*);
@end
@implementation AuraResourceDownload
- (void)URLSession:(NSURLSession*)session downloadTask:(NSURLSessionDownloadTask*)task
 didFinishDownloadingToURL:(NSURL*)location { if (self.completion) self.completion(location, nil); }
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    if (error && self.completion) self.completion(nil, error);
}
@end
