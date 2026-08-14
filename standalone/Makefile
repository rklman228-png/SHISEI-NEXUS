ARCHS = arm64
TARGET = iphone:clang:latest:15.0
DEBUG = 0
FINALPACKAGE = 1

include $(THEOS)/makefiles/common.mk

TWEAK_NAME = SO2Bootstrap

SO2Bootstrap_FRAMEWORKS = UIKit Foundation AuthenticationServices SafariServices
SO2Bootstrap_CCFLAGS = -std=c++17 -fno-rtti -fno-exceptions -DNDEBUG
SO2Bootstrap_CFLAGS = -fobjc-arc -Wno-deprecated-declarations
SO2Bootstrap_LDFLAGS = -Wl,-install_name,@rpath/SO2Bootstrap.dylib
SO2Bootstrap_FILES = SO2Bootstrap.mm

include $(THEOS_MAKE_PATH)/tweak.mk
