ARCHS = arm64
TARGET = iphone:clang:latest:15.0
DEBUG = 0
FINALPACKAGE = 1

include $(THEOS)/makefiles/common.mk

TWEAK_NAME = SO2LoginFix
SO2LoginFix_FILES = SO2LoginFix.mm
SO2LoginFix_FRAMEWORKS = UIKit Foundation AuthenticationServices SafariServices
SO2LoginFix_CFLAGS = -fobjc-arc -Wno-deprecated-declarations
SO2LoginFix_LDFLAGS = -Wl,-install_name,@rpath/SO2LoginFix.dylib

include $(THEOS_MAKE_PATH)/tweak.mk
