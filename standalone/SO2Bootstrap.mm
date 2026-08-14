#import <UIKit/UIKit.h>
#import <Foundation/Foundation.h>
#import <AuthenticationServices/AuthenticationServices.h>
#import <SafariServices/SafariServices.h>
#import <objc/runtime.h>
#import <objc/message.h>
#include <dlfcn.h>

static void *gLabHandle = nullptr;
static BOOL gInstalled = NO;
static NSString * const kGoogleCallbackScheme = @"com.googleusercontent.apps.959787743929-8lu975dd3rordb5cmu5snaheb0d96m9n";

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

static UIWindow *SO2BestWindow(void) {
    UIViewController *vc = SO2TopController();
    if (vc.view.window) return vc.view.window;
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:UIWindowScene.class]) continue;
        for (UIWindow *w in ((UIWindowScene *)scene).windows) {
            if (w.isKeyWindow) return w;
            if (!w.hidden) return w;
        }
    }
    return UIApplication.sharedApplication.windows.firstObject;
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

static NSString *SO2DocumentsPath(void) {
    NSArray *paths = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    return paths.firstObject ?: NSTemporaryDirectory();
}

static void SO2AuthLog(NSString *line) {
    if (!line.length) return;
    @autoreleasepool {
        NSString *path = [SO2DocumentsPath() stringByAppendingPathComponent:@"SO2AuthBridge.log"];
        NSString *text = [NSString stringWithFormat:@"%@ %@\n", [NSDate date], line];
        NSFileHandle *fh = [NSFileHandle fileHandleForWritingAtPath:path];
        if (!fh) {
            [text writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:nil];
            return;
        }
        [fh seekToEndOfFile];
        [fh writeData:[text dataUsingEncoding:NSUTF8StringEncoding]];
        [fh closeFile];
    }
}

static BOOL SO2IsGoogleCallbackURL(NSURL *url) {
    return url && [url.scheme.lowercaseString isEqualToString:kGoogleCallbackScheme.lowercaseString];
}

static BOOL SO2IsGoogleExternalAppScheme(NSString *scheme) {
    if (!scheme.length) return NO;
    NSString *s = scheme.lowercaseString;
    static NSSet<NSString *> *blocked;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        blocked = [NSSet setWithArray:@[
            @"com.google.gidsignin",
            @"googlechrome", @"googlechromes", @"googlechrome-x-callback",
            @"googleapp", @"gplus",
            @"com-google-gidconsent", @"com-google-gidconsent-google",
            @"com-google-gidconsent-youtube", @"com.google.gppconsent"
        ]];
    });
    return [blocked containsObject:s] || [s hasPrefix:@"com.google.gppconsent."];
}

static BOOL SO2ForwardGoogleURL(NSURL *url, NSString *sourceApplication, id annotation) {
    if (!SO2IsGoogleCallbackURL(url)) return NO;
    Class gidClass = NSClassFromString(@"GIDSignIn");
    if (!gidClass) {
        SO2AuthLog(@"Google callback arrived but GIDSignIn is unavailable");
        return NO;
    }
    SEL sharedSel = NSSelectorFromString(@"sharedInstance");
    if (![gidClass respondsToSelector:sharedSel]) return NO;
    id shared = ((id (*)(id, SEL))objc_msgSend)((id)gidClass, sharedSel);
    if (!shared) return NO;

    SEL legacy = NSSelectorFromString(@"handleURL:sourceApplication:annotation:");
    if ([shared respondsToSelector:legacy]) {
        BOOL handled = ((BOOL (*)(id, SEL, NSURL *, NSString *, id))objc_msgSend)(shared, legacy, url, sourceApplication, annotation);
        SO2AuthLog([NSString stringWithFormat:@"Google callback -> legacy GID handler: %@", handled ? @"YES" : @"NO"]);
        return handled;
    }
    SEL modern = NSSelectorFromString(@"handleURL:");
    if ([shared respondsToSelector:modern]) {
        BOOL handled = ((BOOL (*)(id, SEL, NSURL *))objc_msgSend)(shared, modern, url);
        SO2AuthLog([NSString stringWithFormat:@"Google callback -> GID handleURL: %@", handled ? @"YES" : @"NO"]);
        return handled;
    }
    SO2AuthLog(@"Google callback arrived but GIDSignIn has no URL handler");
    return NO;
}

@interface UIApplication (SO2AuthBridge)
- (BOOL)so2_canOpenURL:(NSURL *)url;
@end

@implementation UIApplication (SO2AuthBridge)
- (BOOL)so2_canOpenURL:(NSURL *)url {
    if (SO2IsGoogleExternalAppScheme(url.scheme)) {
        SO2AuthLog([NSString stringWithFormat:@"Disabled Google app-switch scheme=%@", url.scheme ?: @"<nil>"]);
        return NO;
    }
    return [self so2_canOpenURL:url];
}
@end

@interface SO2ASWebPresentationProvider : NSObject <ASWebAuthenticationPresentationContextProviding>
+ (instancetype)shared;
@end

@implementation SO2ASWebPresentationProvider
+ (instancetype)shared {
    static SO2ASWebPresentationProvider *provider;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ provider = [SO2ASWebPresentationProvider new]; });
    return provider;
}
- (ASPresentationAnchor)presentationAnchorForWebAuthenticationSession:(ASWebAuthenticationSession *)session API_AVAILABLE(ios(12.0)) {
    (void)session;
    return SO2BestWindow() ?: [UIWindow new];
}
@end

@interface ASWebAuthenticationSession (SO2AuthBridge)
- (instancetype)so2_initWithURL:(NSURL *)URL callbackURLScheme:(NSString *)callbackURLScheme completionHandler:(ASWebAuthenticationSessionCompletionHandler)completionHandler;
- (BOOL)so2_start;
@end

@implementation ASWebAuthenticationSession (SO2AuthBridge)
- (instancetype)so2_initWithURL:(NSURL *)URL callbackURLScheme:(NSString *)callbackURLScheme completionHandler:(ASWebAuthenticationSessionCompletionHandler)completionHandler {
    SO2AuthLog([NSString stringWithFormat:@"ASWebAuth init host=%@ callback=%@", URL.host ?: @"<nil>", callbackURLScheme ?: @"<nil>"]);
    ASWebAuthenticationSessionCompletionHandler wrapped = ^(NSURL *callbackURL, NSError *error) {
        if (callbackURL) {
            // Never log query/fragment because an OAuth code can be present there.
            SO2AuthLog([NSString stringWithFormat:@"ASWebAuth completed scheme=%@ path=%@", callbackURL.scheme ?: @"<nil>", callbackURL.path ?: @"<nil>"]);
        } else {
            SO2AuthLog([NSString stringWithFormat:@"ASWebAuth completed without URL domain=%@ code=%ld", error.domain ?: @"<nil>", (long)error.code]);
        }
        if (completionHandler) completionHandler(callbackURL, error);
    };
    return [self so2_initWithURL:URL callbackURLScheme:callbackURLScheme completionHandler:wrapped];
}
- (BOOL)so2_start {
    if (@available(iOS 13.0, *)) {
        if (!self.presentationContextProvider) self.presentationContextProvider = [SO2ASWebPresentationProvider shared];
        self.prefersEphemeralWebBrowserSession = NO;
    }
    BOOL ok = [self so2_start];
    SO2AuthLog([NSString stringWithFormat:@"ASWebAuth start=%@", ok ? @"YES" : @"NO"]);
    return ok;
}
@end

static void SO2Swizzle(Class cls, SEL original, SEL replacement) {
    Method a = class_getInstanceMethod(cls, original);
    Method b = class_getInstanceMethod(cls, replacement);
    if (a && b) method_exchangeImplementations(a, b);
}

static IMP gOpenOptionsOriginal = NULL;
static IMP gOpenLegacyOriginal = NULL;
static IMP gSceneOpenOriginal = NULL;
static Class gHookedAppDelegateClass = Nil;
static Class gHookedSceneDelegateClass = Nil;

static BOOL SO2ApplicationOpenOptions(id self, SEL cmd, UIApplication *application, NSURL *url, NSDictionary *options) {
    BOOL handled = NO;
    if (gOpenOptionsOriginal) handled = ((BOOL (*)(id, SEL, UIApplication *, NSURL *, NSDictionary *))gOpenOptionsOriginal)(self, cmd, application, url, options);
    if (!handled && SO2IsGoogleCallbackURL(url)) {
        handled = SO2ForwardGoogleURL(url, options[UIApplicationOpenURLOptionsSourceApplicationKey], options[UIApplicationOpenURLOptionsAnnotationKey]);
    }
    return handled;
}

static BOOL SO2ApplicationOpenLegacy(id self, SEL cmd, UIApplication *application, NSURL *url, NSString *sourceApplication, id annotation) {
    BOOL handled = NO;
    if (gOpenLegacyOriginal) handled = ((BOOL (*)(id, SEL, UIApplication *, NSURL *, NSString *, id))gOpenLegacyOriginal)(self, cmd, application, url, sourceApplication, annotation);
    if (!handled && SO2IsGoogleCallbackURL(url)) handled = SO2ForwardGoogleURL(url, sourceApplication, annotation);
    return handled;
}

static void SO2SceneOpenURLContexts(id self, SEL cmd, UIScene *scene, NSSet *contexts) {
    if (gSceneOpenOriginal) ((void (*)(id, SEL, UIScene *, NSSet *))gSceneOpenOriginal)(self, cmd, scene, contexts);
    for (id raw in contexts) {
        NSURL *url = [raw respondsToSelector:@selector(URL)] ? [raw URL] : nil;
        if (SO2IsGoogleCallbackURL(url)) SO2ForwardGoogleURL(url, @"com.apple.SafariViewService", nil);
    }
}

static void SO2InstallURLCallbackBridge(void) {
    id appDelegate = UIApplication.sharedApplication.delegate;
    Class appClass = appDelegate ? [appDelegate class] : Nil;
    if (appClass && appClass != gHookedAppDelegateClass) {
        Method m = class_getInstanceMethod(appClass, @selector(application:openURL:options:));
        if (m) gOpenOptionsOriginal = method_setImplementation(m, (IMP)SO2ApplicationOpenOptions);
        Method legacy = class_getInstanceMethod(appClass, @selector(application:openURL:sourceApplication:annotation:));
        if (legacy) gOpenLegacyOriginal = method_setImplementation(legacy, (IMP)SO2ApplicationOpenLegacy);
        gHookedAppDelegateClass = appClass;
        SO2AuthLog([NSString stringWithFormat:@"Installed Google callback bridge on app delegate %@", NSStringFromClass(appClass)]);
    }

    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        id delegate = scene.delegate;
        Class sceneClass = delegate ? [delegate class] : Nil;
        if (!sceneClass || sceneClass == gHookedSceneDelegateClass) continue;
        Method m = class_getInstanceMethod(sceneClass, @selector(scene:openURLContexts:));
        if (m) {
            gSceneOpenOriginal = method_setImplementation(m, (IMP)SO2SceneOpenURLContexts);
            gHookedSceneDelegateClass = sceneClass;
            SO2AuthLog([NSString stringWithFormat:@"Installed Google callback bridge on scene delegate %@", NSStringFromClass(sceneClass)]);
        }
    }
}

static void SO2InstallAuthCompatibility(void) {
    SO2Swizzle(UIApplication.class, @selector(canOpenURL:), @selector(so2_canOpenURL:));
    if (@available(iOS 12.0, *)) {
        SO2Swizzle(ASWebAuthenticationSession.class, @selector(initWithURL:callbackURLScheme:completionHandler:), @selector(so2_initWithURL:callbackURLScheme:completionHandler:));
        SO2Swizzle(ASWebAuthenticationSession.class, @selector(start), @selector(so2_start));
    }
    SO2AuthLog([NSString stringWithFormat:@"SO2AuthBridge loaded callback=%@ GID=%@ AppleProvider=%@", kGoogleCallbackScheme, NSClassFromString(@"GIDSignIn") ? @"YES" : @"NO", NSClassFromString(@"ASAuthorizationAppleIDProvider") ? @"YES" : @"NO"]);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)NSEC_PER_SEC), dispatch_get_main_queue(), ^{ SO2InstallURLCallbackBridge(); });
    [[NSNotificationCenter defaultCenter] addObserverForName:UIApplicationDidBecomeActiveNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(__unused NSNotification *note) { SO2InstallURLCallbackBridge(); }];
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
    // Clean Start: auth/bootstrap compatibility only. No IL2CPP, Dobby, ESP,
    // ImGui/Metal, JavaScript or Lab engine is started here.
    SO2InstallAuthCompatibility();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(4 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        [[SO2LabBootstrap shared] installActivationGesture];
    });
}

- (void)installActivationGesture {
    if (gInstalled) return;
    UIViewController *vc = SO2TopController();
    if (!vc || !vc.view) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [self installActivationGesture]; });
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
        SO2ShowMessage(@"Lab engine failed to load", err ? [NSString stringWithUTF8String:err] : @"unknown dlopen error");
        return;
    }
    SO2ShowMessage(@"Standoff Lab", @"Lab engine loaded for this process only. Double-tap with 3 fingers to open the menu. A normal relaunch starts clean again.");
}
@end
