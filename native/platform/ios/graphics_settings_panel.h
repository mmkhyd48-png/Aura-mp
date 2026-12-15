#import <UIKit/UIKit.h>
typedef void (^AuraGraphicsApply)(double, double, NSInteger, NSInteger);
typedef void (^AuraGraphicsCancel)(void);
@interface AuraGraphicsSettingsPanel : UIViewController
@property(nonatomic, copy) AuraGraphicsApply apply;
@property(nonatomic, copy) AuraGraphicsCancel cancel;
@end
