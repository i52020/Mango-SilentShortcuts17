include $(THEOS)/makefiles/common.mk

BUNDLE_NAME = MangoSilentShortcutsPrefs
MangoSilentShortcutsPrefs_FILES = MangoSilentShortcutsRootController.m
MangoSilentShortcutsPrefs_CFLAGS = -fobjc-arc
MangoSilentShortcutsPrefs_FRAMEWORKS = UIKit Foundation CoreImage QuartzCore
MangoSilentShortcutsPrefs_PRIVATE_FRAMEWORKS = Preferences
MangoSilentShortcutsPrefs_LDFLAGS += -F$(THEOS)/private-stubs
MangoSilentShortcutsPrefs_INSTALL_PATH = /Library/PreferenceBundles
include $(THEOS_MAKE_PATH)/bundle.mk
