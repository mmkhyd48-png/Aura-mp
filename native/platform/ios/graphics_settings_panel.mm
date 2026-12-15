#import <UIKit/UIKit.h>

// Source-level iPadOS graphics panel. The host supplies apply/cancel callbacks
// so draft values are never persisted until Apply is pressed.
@interface AuraGraphicsSettingsPanel : UIViewController
@property(nonatomic, copy) void (^apply)(double scale, double distance, NSInteger fps, NSInteger preset);
@property(nonatomic, copy) void (^cancel)(void);
@end

@implementation AuraGraphicsSettingsPanel {
    UISlider* _scale; UISlider* _distance; UISegmentedControl* _fps; UISegmentedControl* _preset;
    UILabel* _scaleValue; UILabel* _distanceValue;
}
- (void)viewDidLoad { [super viewDidLoad]; self.view.backgroundColor=UIColor.systemBackgroundColor;
    _preset=[[UISegmentedControl alloc] initWithItems:@[@"Low",@"Medium",@"High",@"Custom"]];
    _scale=[[UISlider alloc] init]; _scale.minimumValue=.5; _scale.maximumValue=1; _scale.value=.85;
    _distance=[[UISlider alloc] init]; _distance.minimumValue=32; _distance.maximumValue=1000; _distance.value=150;
    _fps=[[UISegmentedControl alloc] initWithItems:@[@"30 FPS",@"60 FPS"]]; _fps.selectedSegmentIndex=1;
    _scaleValue=[UILabel new]; _distanceValue=[UILabel new];
    UIStackView* stack=[[UIStackView alloc] initWithArrangedSubviews:@[_preset,_scaleValue,_scale,_distanceValue,_distance,_fps]]; stack.axis=UILayoutConstraintAxisVertical; stack.spacing=14; stack.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:stack]; UIButton* apply=[UIButton buttonWithType:UIButtonTypeSystem]; [apply setTitle:@"Apply" forState:UIControlStateNormal]; [apply addTarget:self action:@selector(commit) forControlEvents:UIControlEventTouchUpInside]; apply.translatesAutoresizingMaskIntoConstraints=NO; [self.view addSubview:apply]; UIButton* cancel=[UIButton buttonWithType:UIButtonTypeSystem]; [cancel setTitle:@"Cancel" forState:UIControlStateNormal]; [cancel addTarget:self action:@selector(dismissPanel) forControlEvents:UIControlEventTouchUpInside]; cancel.translatesAutoresizingMaskIntoConstraints=NO; [self.view addSubview:cancel];
    [NSLayoutConstraint activateConstraints:@[[stack.leadingAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.leadingAnchor constant:24],[stack.trailingAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.trailingAnchor constant:-24],[stack.topAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.topAnchor constant:24],[apply.topAnchor constraintEqualToAnchor:stack.bottomAnchor constant:20],[apply.leadingAnchor constraintEqualToAnchor:stack.leadingAnchor],[cancel.topAnchor constraintEqualToAnchor:stack.bottomAnchor constant:20],[cancel.trailingAnchor constraintEqualToAnchor:stack.trailingAnchor]]]; [self refreshLabels]; [_scale addTarget:self action:@selector(refreshLabels) forControlEvents:UIControlEventValueChanged]; [_distance addTarget:self action:@selector(refreshLabels) forControlEvents:UIControlEventValueChanged];
}
- (void)refreshLabels { _scaleValue.text=[NSString stringWithFormat:@"Resolution: %.0f%%",_scale.value*100]; _distanceValue.text=[NSString stringWithFormat:@"Draw distance: %.0f",_distance.value]; }
- (void)commit { if(self.apply) self.apply(_scale.value,_distance.value,_fps.selectedSegmentIndex?60:30,_preset.selectedSegmentIndex); [self dismissViewControllerAnimated:YES completion:nil]; }
- (void)dismissPanel { if(self.cancel) self.cancel(); [self dismissViewControllerAnimated:YES completion:nil]; }
@end
