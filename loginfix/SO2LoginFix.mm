#import <UIKit/UIKit.h>
#import <AuthenticationServices/AuthenticationServices.h>
#import <SafariServices/SafariServices.h>
#import <objc/runtime.h>

static NSString * const kGoogleCallbackScheme = @"com.googleusercontent.apps.959787743929-8lu975dd3rordb5cmu5snaheb0d96m9n";

static NSString *LFDocumentsPath(void) {
    NSArray *paths = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    return paths.firstObject ?: NSTemporaryDirectory();
}

static void LFLog(NSString *line) {
    if (!line) return;
    @autoreleasepool {
        NSString *path = [LFDocumentsPath() stringByAppendingPathComponent:@"SO2LoginFix.log"];
        NSString *safe = [NSString stringWithFormat:@"%@ %@\n", [NSDate date], line];
        NSFileHandle *fh = [NSFileHandle fileHandleForWritingAtPath:path];
        if (!fh) {
            [safe writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:nil];
            return;
        }
        [fh seekToEndOfFile];
        [fh writeData:[safe dataUsingEncoding:NSUTF8StringEncoding]];
        [fh closeFile];
    }
}

static BOOL LFIsExternalGoogleOrFacebookScheme(NSString *scheme) {
    if (!scheme.length) return NO;
    NSString *s = scheme.lowercaseString;
    // Do NOT block Standoff's own callback schemes. We only disable third-party
    // app-switch targets so the SDK falls back to AuthenticationServices.
    static NSSet<NSString *> *blocked;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        blocked = [NSSet setWithArray:@[
            @"googlechrome", @"googlechromes", @"googlechrome-x-callback",
            @"googleapp", @"gplus", @"com-google-gidconsent",
            @"com-google-gidconsent-google", @"com-google-gidconsent-youtube",
            @"com.google.gppconsent", @"fbauth2", @"fbapi",
            @"fb-messenger-api", @"fbshareextension"
        ]];
    });
    if ([blocked containsObject:s]) return YES;
    if ([s hasPrefix:@"com.google.gppconsent."]) return YES;
    return NO;
}

@interface LFPresentationProvider : NSObject <ASWebAuthenticationPresentationContextProviding>
+ (instancetype)shared;
@end

@implementation LFPresentationProvider
+ (instancetype)shared {
    static LFPresentationProvider *p;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ p = [LFPresentationProvider new]; });
    return p;
}
- (ASPresentationAnchor)presentationAnchorForWebAuthenticationSession:(ASWebAuthenticationSession *)session API_AVAILABLE(ios(12.0)) {
    UIWindow *best = nil;
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:UIWindowScene.class]) continue;
        UIWindowScene *ws = (UIWindowScene *)scene;
        if (ws.activationState != UISceneActivationStateForegroundActive && !best) {
            if (ws.windows.count) best = ws.windows.firstObject;
            continue;
        }
        for (UIWindow *w in ws.windows) {
            if (w.isKeyWindow) return w;
            if (!best && !w.hidden) best = w;
        }
    }
    if (!best) best = UIApplication.sharedApplication.windows.firstObject;
    return best ?: [UIWindow new];
}
@end

@interface UIApplication (SO2LoginFix)
- (BOOL)lf_canOpenURL:(NSURL *)url;
@end

@implementation UIApplication (SO2LoginFix)
- (BOOL)lf_canOpenURL:(NSURL *)url {
    NSString *scheme = url.scheme.lowercaseString;
    if (LFIsExternalGoogleOrFacebookScheme(scheme)) {
        LFLog([NSString stringWithFormat:@"force web auth: canOpenURL(%@) -> NO", scheme]);
        return NO;
    }
    return [self lf_canOpenURL:url];
}
@end

@interface ASWebAuthenticationSession (SO2LoginFix)
- (instancetype)lf_initWithURL:(NSURL *)URL callbackURLScheme:(NSString *)callbackURLScheme completionHandler:(ASWebAuthenticationSessionCompletionHandler)completionHandler;
- (BOOL)lf_start;
@end

@implementation ASWebAuthenticationSession (SO2LoginFix)
- (instancetype)lf_initWithURL:(NSURL *)URL callbackURLScheme:(NSString *)callbackURLScheme completionHandler:(ASWebAuthenticationSessionCompletionHandler)completionHandler {
    NSString *scheme = callbackURLScheme ?: @"<nil>";
    NSString *host = URL.host ?: @"<nil>";
    LFLog([NSString stringWithFormat:@"ASWebAuth init host=%@ callbackScheme=%@", host, scheme]);

    // Never log the callback URL itself: it may contain an authorization code.
    ASWebAuthenticationSessionCompletionHandler wrapped = ^(NSURL *callbackURL, NSError *error) {
        if (callbackURL) {
            LFLog([NSString stringWithFormat:@"ASWebAuth completed callbackScheme=%@", callbackURL.scheme ?: @"<nil>"]);
        } else {
            LFLog([NSString stringWithFormat:@"ASWebAuth completed without URL errorDomain=%@ code=%ld", error.domain ?: @"<nil>", (long)error.code]);
        }
        if (completionHandler) completionHandler(callbackURL, error);
    };

    id obj = [self lf_initWithURL:URL callbackURLScheme:callbackURLScheme completionHandler:wrapped];
    return obj;
}

- (BOOL)lf_start {
    if (@available(iOS 13.0, *)) {
        if (!self.presentationContextProvider) {
            self.presentationContextProvider = [LFPresentationProvider shared];
            LFLog(@"ASWebAuth: installed LiveContainer-safe presentation anchor");
        }
        // Keep normal shared authentication state. This is not a credential bypass;
        // it only avoids old SDK app-switch paths that LiveContainer cannot receive.
        self.prefersEphemeralWebBrowserSession = NO;
    }
    BOOL ok = [self lf_start];
    LFLog([NSString stringWithFormat:@"ASWebAuth start -> %@", ok ? @"YES" : @"NO"]);
    return ok;
}
@end

static void LFSwizzle(Class cls, SEL original, SEL replacement) {
    Method a = class_getInstanceMethod(cls, original);
    Method b = class_getInstanceMethod(cls, replacement);
    if (a && b) method_exchangeImplementations(a, b);
}

__attribute__((constructor)) static void SO2LoginFixInit(void) {
    @autoreleasepool {
        NSString *bid = NSBundle.mainBundle.bundleIdentifier ?: @"";
        // Limit this tweak to Standoff 2 even if the tweak folder is accidentally reused.
        if (![bid isEqualToString:@"com.axlebolt.standoff2"]) return;

        LFLog(@"SO2LoginFix loaded");
        LFSwizzle(UIApplication.class, @selector(canOpenURL:), @selector(lf_canOpenURL:));

        if (@available(iOS 12.0, *)) {
            LFSwizzle(ASWebAuthenticationSession.class,
                      @selector(initWithURL:callbackURLScheme:completionHandler:),
                      @selector(lf_initWithURL:callbackURLScheme:completionHandler:));
            LFSwizzle(ASWebAuthenticationSession.class, @selector(start), @selector(lf_start));
        }

        // Diagnostic only: confirm the expected legacy Google SDK is present.
        Class gid = NSClassFromString(@"GIDSignIn");
        Class gidWeb = NSClassFromString(@"GIDSignInWebViewController");
        LFLog([NSString stringWithFormat:@"GIDSignIn=%@ GIDSignInWebViewController=%@ callback=%@",
               gid ? @"YES" : @"NO", gidWeb ? @"YES" : @"NO", kGoogleCallbackScheme]);
    }
}
