#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN
@interface ModelPreview : NSObject
+ (void)loadDff:(NSString*)dff txd:(NSString*)txd
     completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(load(dff:txd:completion:));
+ (void)loadIde:(NSString*)ide ipl:(NSString*)ipl img:(NSString*)img
     completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(load(ide:ipl:img:completion:));
+ (void)playIde:(NSString*)ide ipl:(NSString*)ipl img:(NSString*)img cols:(NSArray<NSString*>*)cols
              x:(double)x y:(double)y z:(double)z interior:(NSInteger)interior
     completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(play(ide:ipl:img:cols:x:y:z:interior:completion:));
@end
NS_ASSUME_NONNULL_END
