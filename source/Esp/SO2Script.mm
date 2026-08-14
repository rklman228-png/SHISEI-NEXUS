#import "SO2Script.h"
#import "SO2ESP.h"
#import "../IMGUI/imgui.h"
#import <Foundation/Foundation.h>
#import <JavaScriptCore/JavaScriptCore.h>
#include <string>

namespace {
static JSContext* gContext = nil;
static NSDate* gLastModified = nil;
static CFAbsoluteTime gLastStat = 0;
static std::string gStatus = "script not loaded";

static NSString* ScriptDirectory() {
    NSArray* paths = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    NSString* docs = paths.firstObject ?: NSTemporaryDirectory();
    return [docs stringByAppendingPathComponent:@"SO2Lab"];
}

static NSString* ScriptPath() {
    return [ScriptDirectory() stringByAppendingPathComponent:@"esp.js"];
}

static NSString* DefaultScript() {
    return @"function render(players) {\n"
           "  const out = [];\n"
           "  for (const p of players) {\n"
           "    const topY = p.screenHeight - p.ty;\n"
           "    const bottomY = p.screenHeight - p.by;\n"
           "    const h = Math.abs(bottomY - topY);\n"
           "    if (!isFinite(h) || h < 2) continue;\n"
           "    const w = h * 0.45;\n"
           "    const cx = (p.bx + p.tx) * 0.5;\n"
           "    out.push({type:'box', x1:cx-w*0.5, y1:topY, x2:cx+w*0.5, y2:bottomY, thickness:1.5});\n"
           "    out.push({type:'text', x:cx-w*0.5, y:topY-17, text:Math.round(p.distance)+'m'});\n"
           "  }\n"
           "  return out;\n"
           "}\n";
}

static bool EnsureDirectoryAndDefault() {
    NSFileManager* fm = NSFileManager.defaultManager;
    NSError* err = nil;
    if (![fm createDirectoryAtPath:ScriptDirectory() withIntermediateDirectories:YES attributes:nil error:&err]) {
        gStatus = std::string("script dir error: ") + (err.localizedDescription.UTF8String ?: "unknown");
        return false;
    }
    if (![fm fileExistsAtPath:ScriptPath()]) {
        if (![DefaultScript() writeToFile:ScriptPath() atomically:YES encoding:NSUTF8StringEncoding error:&err]) {
            gStatus = std::string("default script error: ") + (err.localizedDescription.UTF8String ?: "unknown");
            return false;
        }
    }
    return true;
}

static bool ReloadIfNeeded(bool force=false) {
    if (!EnsureDirectoryAndDefault()) return false;
    CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
    if (!force && now - gLastStat < 0.35) return gContext != nil;
    gLastStat = now;

    NSError* attrErr = nil;
    NSDictionary* attrs = [NSFileManager.defaultManager attributesOfItemAtPath:ScriptPath() error:&attrErr];
    NSDate* modified = attrs[NSFileModificationDate];
    if (!force && gContext && modified && gLastModified && [modified isEqualToDate:gLastModified]) return true;

    NSError* readErr = nil;
    NSString* source = [NSString stringWithContentsOfFile:ScriptPath() encoding:NSUTF8StringEncoding error:&readErr];
    if (!source) {
        gStatus = std::string("script read error: ") + (readErr.localizedDescription.UTF8String ?: "unknown");
        return false;
    }

    JSContext* ctx = [JSContext new];
    __block std::string exceptionText;
    ctx.exceptionHandler = ^(JSContext* context, JSValue* exception) {
        (void)context;
        exceptionText = std::string("JS exception: ") + (exception.toString.UTF8String ?: "unknown");
    };
    [ctx evaluateScript:source withSourceURL:[NSURL fileURLWithPath:ScriptPath()]];
    if (!exceptionText.empty() || ctx.exception) {
        gStatus = exceptionText.empty() ? std::string("JS exception") : exceptionText;
        return false;
    }
    JSValue* render = ctx[@"render"];
    if (!render || render.isUndefined || render.isNull) {
        gStatus = "esp.js must define render(players)";
        return false;
    }

    gContext = ctx;
    gLastModified = modified;
    gStatus = "hot reload ready: Documents/SO2Lab/esp.js";
    return true;
}

static float F(id v, float fallback=0.0f) {
    return [v respondsToSelector:@selector(floatValue)] ? [v floatValue] : fallback;
}

static void DrawCommands(ImDrawList* drawList, NSArray* commands) {
    if (!drawList || ![commands isKindOfClass:NSArray.class]) return;
    for (id raw in commands) {
        if (![raw isKindOfClass:NSDictionary.class]) continue;
        NSDictionary* cmd = (NSDictionary*)raw;
        NSString* type = cmd[@"type"];
        if (![type isKindOfClass:NSString.class]) continue;

        if ([type isEqualToString:@"box"]) {
            float x1=F(cmd[@"x1"]), y1=F(cmd[@"y1"]), x2=F(cmd[@"x2"]), y2=F(cmd[@"y2"]);
            float thickness=F(cmd[@"thickness"],1.5f);
            drawList->AddRect(ImVec2(x1,y1), ImVec2(x2,y2), IM_COL32(255,255,255,235), 0.0f, 0, thickness);
        } else if ([type isEqualToString:@"line"]) {
            float x1=F(cmd[@"x1"]), y1=F(cmd[@"y1"]), x2=F(cmd[@"x2"]), y2=F(cmd[@"y2"]);
            float thickness=F(cmd[@"thickness"],1.2f);
            drawList->AddLine(ImVec2(x1,y1), ImVec2(x2,y2), IM_COL32(255,255,255,220), thickness);
        } else if ([type isEqualToString:@"text"]) {
            NSString* text = cmd[@"text"];
            if (![text isKindOfClass:NSString.class]) continue;
            drawList->AddText(ImVec2(F(cmd[@"x"]),F(cmd[@"y"])), IM_COL32(255,255,255,240), text.UTF8String);
        }
    }
}
}

void SO2Script_EnsureDefault() {
    @autoreleasepool { ReloadIfNeeded(true); }
}

const char* SO2Script_Status() { return gStatus.c_str(); }

void SO2Script_Render(ImDrawList* drawList, const ImVec2& displaySize) {
    (void)displaySize;
    @autoreleasepool {
        if (!ReloadIfNeeded(false) || !gContext) return;
        SO2ESP_Update();
        SO2ESPSnapshot snapshots[64]{};
        int n = SO2ESP_CopySnapshots(snapshots, 64);
        NSMutableArray* players = [NSMutableArray arrayWithCapacity:(NSUInteger)n];
        for (int i=0;i<n;i++) {
            const SO2ESPSnapshot& s=snapshots[i];
            [players addObject:@{
                @"bx":@(s.bx), @"by":@(s.by), @"tx":@(s.tx), @"ty":@(s.ty),
                @"distance":@(s.distance), @"screenWidth":@(s.screenWidth), @"screenHeight":@(s.screenHeight)
            }];
        }
        JSValue* fn = gContext[@"render"];
        if (!fn || fn.isUndefined || fn.isNull) return;
        JSValue* result = [fn callWithArguments:@[players]];
        if (gContext.exception) {
            gStatus = std::string("JS runtime exception: ") + (gContext.exception.toString.UTF8String ?: "unknown");
            gContext.exception = nil;
            return;
        }
        id obj = [result toObject];
        if ([obj isKindOfClass:NSArray.class]) DrawCommands(drawList,(NSArray*)obj);
    }
}
