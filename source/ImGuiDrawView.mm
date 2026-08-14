#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

#import "Esp/ImGuiDrawView.h"
#import "Esp/SO2ESP.h"
#import "Esp/SO2Script.h"
#import "IMGUI/imgui.h"
#import "IMGUI/imgui_impl_metal.h"
#import "IMGUI/Honkai.h"

@interface ImGuiDrawView () <MTKViewDelegate>
@property(nonatomic,strong) id<MTLDevice> device;
@property(nonatomic,strong) id<MTLCommandQueue> commandQueue;
@end

@implementation ImGuiDrawView
static bool MenDeal = true;
static bool gLabActivated = false;
static bool gEspEnabled = false;

- (instancetype)initWithNibName:(NSString*)nibNameOrNil bundle:(NSBundle*)nibBundleOrNil {
    self = [super initWithNibName:nibNameOrNil bundle:nibBundleOrNil];
    if (!self) return nil;
    _device = MTLCreateSystemDefaultDevice();
    _commandQueue = [_device newCommandQueue];
    if (!_device) abort();
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    ImGui::StyleColorsDark();
    io.Fonts->AddFontFromMemoryCompressedTTF((void*)Honkai_compressed_data, Honkai_compressed_size, 45.0f, nullptr, io.Fonts->GetGlyphRangesDefault());
    ImGui_ImplMetal_Init(_device);
    // Clean Start: no resolver, no hooks and no ESP until the user explicitly activates Lab mode.
    SO2ESP_SetEnabled(false);
    SO2Script_EnsureDefault();
    return self;
}

+ (void)showChange:(BOOL)open { MenDeal = open; }
- (MTKView*)mtkView { return (MTKView*)self.view; }

- (void)loadView {
    UIWindow* w = UIApplication.sharedApplication.windows.firstObject;
    CGRect frame = w.rootViewController.view.bounds;
    self.view = [[MTKView alloc] initWithFrame:frame];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.mtkView.device = self.device;
    self.mtkView.delegate = self;
    self.mtkView.clearColor = MTLClearColorMake(0,0,0,0);
    self.mtkView.backgroundColor = UIColor.clearColor;
    self.mtkView.opaque = NO;
    self.mtkView.preferredFramesPerSecond = 120;
}

- (void)updateIOWithTouchEvent:(UIEvent*)event {
    UITouch* t = event.allTouches.anyObject;
    if (!t) return;
    CGPoint p = [t locationInView:self.view];
    ImGuiIO& io = ImGui::GetIO();
    io.MousePos = ImVec2(p.x,p.y);
    BOOL down = NO;
    for (UITouch* x in event.allTouches) if (x.phase != UITouchPhaseEnded && x.phase != UITouchPhaseCancelled) { down = YES; break; }
    io.MouseDown[0] = down;
}
- (void)touchesBegan:(NSSet*)touches withEvent:(UIEvent*)event { [self updateIOWithTouchEvent:event]; }
- (void)touchesMoved:(NSSet*)touches withEvent:(UIEvent*)event { [self updateIOWithTouchEvent:event]; }
- (void)touchesCancelled:(NSSet*)touches withEvent:(UIEvent*)event { [self updateIOWithTouchEvent:event]; }
- (void)touchesEnded:(NSSet*)touches withEvent:(UIEvent*)event { [self updateIOWithTouchEvent:event]; }

- (void)drawInMTKView:(MTKView*)view {
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(view.bounds.size.width, view.bounds.size.height);
    CGFloat scale = view.window.screen.scale ?: UIScreen.mainScreen.scale;
    io.DisplayFramebufferScale = ImVec2(scale,scale);
    io.DeltaTime = 1.0f / (float)(view.preferredFramesPerSecond ?: 60);

    id<MTLCommandBuffer> commandBuffer = [self.commandQueue commandBuffer];
    MTLRenderPassDescriptor* pass = view.currentRenderPassDescriptor;
    if (!pass || !view.currentDrawable) { [commandBuffer commit]; return; }
    id<MTLRenderCommandEncoder> enc = [commandBuffer renderCommandEncoderWithDescriptor:pass];
    ImGui_ImplMetal_NewFrame(pass);
    ImGui::NewFrame();

    [self.view setUserInteractionEnabled:(MenDeal ? YES : NO)];
    if (MenDeal) {
        ImGui::SetNextWindowSize(ImVec2(390,230), ImGuiCond_FirstUseEver);
        ImGui::Begin("Standoff 2 Lab", &MenDeal, ImGuiWindowFlags_NoCollapse);

        if (!gLabActivated) {
            ImGui::TextWrapped("CLEAN START: resolver and ESP are not running.");
            ImGui::Separator();
            ImGui::TextWrapped("This is still an unofficial modified build. Activating Lab mode can violate game rules and can risk the account.");
            if (ImGui::Button("Activate Lab mode", ImVec2(220,42))) {
                gLabActivated = true;
                gEspEnabled = true;
                SO2ESP_Start();
                SO2ESP_SetEnabled(true);
            }
        } else {
            ImGui::Checkbox("ESP", &gEspEnabled);
            SO2ESP_SetEnabled(gEspEnabled);
            ImGui::Separator();
            ImGui::TextWrapped("Resolver: %s", SO2ESP_Status());
            ImGui::TextWrapped("Hot reload: %s", SO2Script_Status());
            ImGui::TextDisabled("Edit Documents/SO2Lab/esp.js and save; no IPA rebuild is needed.");
        }
        ImGui::End();
    }

    if (gLabActivated) {
        SO2ESP_SetEnabled(gEspEnabled);
        if (gEspEnabled) SO2Script_Render(ImGui::GetBackgroundDrawList(), io.DisplaySize);
    } else {
        SO2ESP_SetEnabled(false);
    }

    ImGui::Render();
    ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), commandBuffer, enc);
    [enc endEncoding];
    [commandBuffer presentDrawable:view.currentDrawable];
    [commandBuffer commit];
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size { (void)view; (void)size; }
@end
