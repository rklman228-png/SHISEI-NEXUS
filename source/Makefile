ARCHS = arm64
TARGET = iphone:clang:latest:15.0
DEBUG = 0
FINALPACKAGE = 1

include $(THEOS)/makefiles/common.mk

TWEAK_NAME = SO2ESP

SO2ESP_FRAMEWORKS = UIKit Foundation Security QuartzCore CoreGraphics CoreText AVFoundation Accelerate GLKit SystemConfiguration GameController Metal MetalKit JavaScriptCore
SO2ESP_CCFLAGS = -std=c++17 -fno-rtti -fno-exceptions -DNDEBUG
SO2ESP_CFLAGS = -fobjc-arc -Wno-deprecated-declarations -Wno-unused-variable -Wno-unused-value
SO2ESP_LDFLAGS = -Wl,-install_name,@rpath/SO2ESP.dylib
SO2ESP_OBJ_FILES = 5Toubun/libdobby.a
SO2ESP_FILES = ImGuiDrawView.mm $(wildcard Esp/*.mm) $(wildcard Esp/*.m) $(wildcard IMGUI/*.cpp) $(wildcard IMGUI/*.mm)

include $(THEOS_MAKE_PATH)/tweak.mk
