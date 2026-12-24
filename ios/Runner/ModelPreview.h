#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN
@interface ModelPreview : NSObject
+ (BOOL)gameDirectoryReady:(NSString*)directory NS_SWIFT_NAME(gameDirectoryReady(_:));
+ (NSString* _Nullable)gameDirectoryValidationError:(NSString*)directory NS_SWIFT_NAME(gameDirectoryValidationError(_:));
+ (void)loadCompanion:(NSString*)directory
            completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(loadCompanion(directory:completion:));
+ (BOOL)applyCompanion:(UIView*)view sequence:(NSInteger)sequence
              localId:(NSInteger)localId actors:(NSArray<NSNumber*>*)actors
    NS_SWIFT_NAME(applyCompanion(view:sequence:localId:actors:));
+ (NSArray<NSNumber*>* _Nullable)sampleCompanion:(UIView*)view
    NS_SWIFT_NAME(sampleCompanion(view:));
+ (void)playServer:(NSString*)host port:(NSInteger)port nickname:(NSString*)nickname
            directory:(NSString*)directory
           completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(playServer(host:port:nickname:directory:completion:));
+ (void)loadDff:(NSString*)dff txd:(NSString*)txd
     completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(load(dff:txd:completion:));
+ (void)loadIde:(NSString*)ide ipl:(NSString*)ipl img:(NSString*)img
     completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(load(ide:ipl:img:completion:));
+ (void)playIde:(NSString*)ide ipl:(NSString*)ipl img:(NSString*)img cols:(NSArray<NSString*>*)cols
              x:(double)x y:(double)y z:(double)z interior:(NSInteger)interior
              dff:(NSString* _Nullable)dff txd:(NSString* _Nullable)txd ifp:(NSString* _Nullable)ifp
              vehicleDff:(NSString* _Nullable)vehicleDff vehicleTxd:(NSString* _Nullable)vehicleTxd
     completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(play(ide:ipl:img:cols:x:y:z:interior:dff:txd:ifp:vehicleDff:vehicleTxd:completion:));
+ (void)playGameDirectory:(NSString*)directory x:(double)x y:(double)y z:(double)z interior:(NSInteger)interior
                completion:(void (^)(UIView* _Nullable, NSError* _Nullable))completion
    NS_SWIFT_NAME(play(gameDirectory:x:y:z:interior:completion:));
@end
NS_ASSUME_NONNULL_END
