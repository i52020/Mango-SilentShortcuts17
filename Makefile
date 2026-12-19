ARCHS = arm64 arm64e
TARGET = iphone:clang:latest:16.0
THEOS_PACKAGE_SCHEME ?= rootless
INSTALL_TARGET_PROCESSES = SpringBoard

include $(THEOS)/makefiles/common.mk
TWEAK_NAME = SilentShortcuts17
SilentShortcuts17_FILES = Tweak.m
SilentShortcuts17_CFLAGS = -fobjc-arc
SilentShortcuts17_FRAMEWORKS = Foundation UIKit QuartzCore
SilentShortcuts17_LIBRARIES = substrate
include $(THEOS_MAKE_PATH)/tweak.mk

SUBPROJECTS += prefs
include $(THEOS_MAKE_PATH)/aggregate.mk
