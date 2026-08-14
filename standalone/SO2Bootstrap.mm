#import <UIKit/UIKit.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>

namespace {
static void *gLabHandle = nullptr;
static BOOL gInstalled = NO;

static UIViewController *SO2TopController(void) {
    UIWindow *window = nil;
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:UIWindowScene.class]) continue;
        UIWindowScene *ws = (UIWindowScene *)scene;
        if (ws.activationState != UISceneActivationStateForegroundActive) continue;
        for (UIWindow *candidate in ws.windows) {
            if (candidate.isKeyWindow) { window = candidate; break; }
            if (!window && !candidate.hidden) window = candidate;
        }
        if (window) break;
    }
    if (!window) window = UIApplication.sharedApplication.windows.firstObject;
    UIViewController *vc = window.rootViewController;
    while (vc.presentedViewController) vc = vc.presentedViewController;
    return vc;
}

static void SO2ShowMessage(NSString *title, NSString *message) {
    dispatch_async(dispatch_get_main_queue(), ^{
        UIViewController *vc = SO2TopController();
        if (!vc) return;
        UIAlertController *alert = [UIAlertController alertControllerWithTitle:title message:message preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
        [vc presentViewController:alert animated:YES completion:nil];
    });
}
}

@interface SO2LabBootstrap : NSObject
+ (instancetype)shared;
- (void)installActivationGesture;
- (void)activateLabEngine:(UITapGestureRecognizer *)gesture;
@end

@implementation SO2LabBootstrap

+ (instancetype)shared {
    static SO2LabBootstrap *instance;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ instance = [SO2LabBootstrap new]; });
    return instance;
}

+ (void)load {
    [super load];
    // Clean Start: this bootstrap deliberately does not resolve IL2CPP, does not
    // link Dobby, does not create ImGui/Metal overlays and does not load the lab engine.
    // The engine is loaded only after an explicit 4-finger triple tap.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(4 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        [[SO2LabBootstrap shared] installActivationGesture];
    });
}

- (void)installActivationGesture {
    if (gInstalled) return;
    UIViewController *vc = SO2TopController();
    if (!vc || !vc.view) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            [self installActivationGesture];
        });
        return;
    }
    UITapGestureRecognizer *gesture = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(activateLabEngine:)];
    gesture.numberOfTouchesRequired = 4;
    gesture.numberOfTapsRequired = 3;
    gesture.cancelsTouchesInView = NO;
    [vc.view addGestureRecognizer:gesture];
    gInstalled = YES;
}

- (void)activateLabEngine:(UITapGestureRecognizer *)gesture {
    if (gesture.state != UIGestureRecognizerStateRecognized) return;
    if (gLabHandle) {
        SO2ShowMessage(@"Standoff Lab", @"Lab engine is already loaded. Double-tap with 3 fingers to open the Lab menu.");
        return;
    }

    NSString *path = [NSBundle.mainBundle.bundlePath stringByAppendingPathComponent:@"Frameworks/SO2LabEngine.dylib"];
    if (![NSFileManager.defaultManager fileExistsAtPath:path]) {
        SO2ShowMessage(@"Standoff Lab", @"SO2LabEngine.dylib is missing from the app bundle.");
        return;
    }

    dlerror();
    gLabHandle = dlopen(path.fileSystemRepresentation, RTLD_NOW | RTLD_LOCAL);
    if (!gLabHandle) {
        const char *err = dlerror();
        NSString *text = err ? [NSString stringWithUTF8String:err] : @"unknown dlopen error";
        SO2ShowMessage(@"Lab engine failed to load", text);
        return;
    }

    SO2ShowMessage(@"Standoff Lab", @"Lab engine loaded for this process only. Double-tap with 3 fingers to open the menu. A normal relaunch starts clean again.");
}

@end
