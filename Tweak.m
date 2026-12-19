#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <substrate.h>
#import <dlfcn.h>
#include <string.h>
#include <stdatomic.h>
#include <stdbool.h>
#import <notify.h>

#define MANGO_INSTALL_TITLE @"芒果禁用快捷指令通知"
#define MANGO_INSTALL_VERSION @"0.1.0beta12"
#define MANGO_INSTALL_ID @"com.silentshortcuts17.tweak"
#define MANGO_INSTALL_BUNDLE @"MangoSilentShortcutsPrefs"
#define MANGO_INSTALL_ICON @"MangoIcon.jpg"
#define MANGO_INSTALL_MESSAGE @"静默运行，保留每一份便捷。"
#import "MangoInstallNotice.h"

static atomic_bool masterEnabled = true;
static int preferencesToken;
static NSString * const kSettingsPath = @"/var/mobile/Library/Preferences/com.silentshortcuts17.tweak.plist";
static void ReloadMasterSwitch(void) {
    NSDictionary *p = [NSDictionary dictionaryWithContentsOfFile:kSettingsPath];
    atomic_store(&masterEnabled, p[@"Enabled"] ? [p[@"Enabled"] boolValue] : true);
}
static BOOL Enabled(void) { return atomic_load(&masterEnabled); }

// SilentShortcuts17 0.1.0beta12 — experimental, SpringBoard only.
// Never changes workflow execution, permissions or system daemons.
static BOOL muteNotifications = YES, muteIsland = NO, diagnostic = YES;
static NSArray<NSString *> *extraElementIDs;
static id (*overriderForElement)(id);
static IMP origPost, origPublish, origRegisterVC, origRegisterController, origMinimum;

static const char *Unqualify(const char *s) {
    while (s && *s && strchr("rnNoORV", *s)) ++s;
    return s;
}

static BOOL HasSignature(Class cls, SEL sel, const char *result, const char *args) {
    if (!cls) return NO;
    Method m = class_getInstanceMethod(cls, sel);
    if (!m) return NO;
    NSMethodSignature *sig = [NSMethodSignature signatureWithObjCTypes:method_getTypeEncoding(m)];
    if (!sig || sig.numberOfArguments != strlen(args) + 2) return NO;
    const char *r = Unqualify(sig.methodReturnType);
    if (!r || *r != *result) return NO;
    for (NSUInteger i = 0; i < strlen(args); i++) {
        const char *a = Unqualify([sig getArgumentTypeAtIndex:i + 2]);
        if (!a || *a != args[i]) return NO;
    }
    return YES;
}

static id ReadObject(id obj, NSString *name) {
    SEL sel = NSSelectorFromString(name);
    if (!obj || !HasSignature(object_getClass(obj), sel, "@", "")) return nil;
    return ((id (*)(id, SEL))objc_msgSend)(obj, sel);
}

static NSString *ReadString(id obj, NSString *name) {
    id v = ReadObject(obj, name);
    return [v isKindOfClass:NSString.class] ? v : nil;
}

static BOOL IsShortcutsID(NSString *identifier) {
    if (![identifier isKindOfClass:NSString.class]) return NO;
    NSString *s = identifier.lowercaseString;
    return [s isEqualToString:@"com.apple.shortcuts"] ||
           [s hasPrefix:@"com.apple.shortcuts."];
}

static BOOL IsShortcutsElement(id element) {
    if (!element) return NO;
    NSString *client = ReadString(element, @"clientIdentifier");
    NSString *eid = ReadString(element, @"elementIdentifier");
    id app = ReadObject(element, @"associatedApplication");
    NSString *bundle = ReadString(app, @"bundleIdentifier");
    if (IsShortcutsID(client) || IsShortcutsID(eid) || IsShortcutsID(bundle)) return YES;
    return eid.length > 0 && [extraElementIDs containsObject:eid];
}

static void HookPost(id self, SEL cmd, id request) {
    NSString *section = ReadString(request, @"sectionIdentifier");
    if (Enabled() && muteNotifications && IsShortcutsID(section)) {
        if (diagnostic) NSLog(@"[SilentShortcuts17] muted notification section=%@", section);
        return;
    }
    ((void (*)(id, SEL, id))origPost)(self, cmd, request);
}

static void HookPublish(id self, SEL cmd, id bulletin, unsigned long long destinations) {
    NSString *section = ReadString(bulletin, @"sectionID");
    if (Enabled() && muteNotifications && IsShortcutsID(section)) {
        if (diagnostic) NSLog(@"[SilentShortcuts17] muted bulletin section=%@", section);
        return;
    }
    ((void (*)(id, SEL, id, unsigned long long))origPublish)(self, cmd, bulletin, destinations);
}

static id ElementFromOverrider(id overrider) {
    id target = ReadObject(overrider, @"layoutSpecifyingOverridingTarget");
    id provider = ReadObject(target, @"elementViewProvider");
    return ReadObject(provider, @"element") ?: ReadObject(target, @"element") ?: target;
}

static NSInteger HookMinimum(id self, SEL cmd) {
    NSInteger original = ((NSInteger (*)(id, SEL))origMinimum)(self, cmd);
    if (Enabled() && muteIsland && IsShortcutsElement(ElementFromOverrider(self))) return 0;
    return original;
}

static void TryHideElement(id element, NSUInteger attemptsLeft) {
    if (!Enabled() || !muteIsland || !element || !IsShortcutsElement(element) || !overriderForElement) return;
    SEL isValid = NSSelectorFromString(@"isValid");
    if (HasSignature(object_getClass(element), isValid, "B", "") &&
        !((BOOL (*)(id, SEL))objc_msgSend)(element, isValid)) return;
    id overrider = overriderForElement(element);
    SEL setter = NSSelectorFromString(@"setPreferredLayoutMode:reason:");
    if (!overrider) {
        if (attemptsLeft) {
            __weak id weakElement = element;
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 80 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
                TryHideElement(weakElement, attemptsLeft - 1);
            });
        }
        return;
    }
    if (!HasSignature(object_getClass(overrider), setter, "v", "qq")) return;
    // Private layout values; iOS 16 compatibility requires hardware validation.
    ((void (*)(id, SEL, NSInteger, NSInteger))objc_msgSend)(overrider, setter, 0, 3);
    if (diagnostic) NSLog(@"[SilentShortcuts17] requested hidden layout for Shortcuts element");
}

static void ObserveRegistration(id element, id assertion) {
    if (!Enabled() || !element || !assertion) return;
    if (diagnostic) {
        NSLog(@"[SilentShortcuts17] island class=%@ client=%@ element=%@ app=%@",
              NSStringFromClass(object_getClass(element)),
              ReadString(element, @"clientIdentifier"), ReadString(element, @"elementIdentifier"),
              ReadString(ReadObject(element, @"associatedApplication"), @"bundleIdentifier"));
    }
    if (!muteIsland || !IsShortcutsElement(element)) return;
    __weak id weakElement = element;
    dispatch_async(dispatch_get_main_queue(), ^{ TryHideElement(weakElement, 3); });
}

static id HookRegisterVC(id self, SEL cmd, id element) {
    id result = ((id (*)(id, SEL, id))origRegisterVC)(self, cmd, element);
    ObserveRegistration(element, result);
    return result;
}
static id HookRegisterController(id self, SEL cmd, id element) {
    id result = ((id (*)(id, SEL, id))origRegisterController)(self, cmd, element);
    ObserveRegistration(element, result);
    return result;
}

static BOOL Install(NSString *className, NSString *methodName, const char *ret,
                    const char *args, IMP replacement, IMP *original) {
    Class cls = NSClassFromString(className);
    SEL sel = NSSelectorFromString(methodName);
    if (!HasSignature(cls, sel, ret, args)) {
        NSLog(@"[SilentShortcuts17] skipped %@ %@ (not found or ABI differs)", className, methodName);
        return NO;
    }
    MSHookMessageEx(cls, sel, replacement, original);
    NSLog(@"[SilentShortcuts17] hooked %@ %@", className, methodName);
    return YES;
}

__attribute__((constructor)) static void InitSilentShortcuts17(void) {
    @autoreleasepool {
        if (![[NSBundle mainBundle].bundleIdentifier isEqualToString:@"com.apple.springboard"]) return;
        NSOperatingSystemVersion os = NSProcessInfo.processInfo.operatingSystemVersion;
        BOOL supported = os.majorVersion == 16 || os.majorVersion == 17 || os.majorVersion == 18 || os.majorVersion == 26 || (os.majorVersion == 27 && os.minorVersion == 0 && os.patchVersion <= 2);
        if (!supported) return;
        MangoInstallNoticeStart();
        ReloadMasterSwitch();
        notify_register_dispatch("com.silentshortcuts17.tweak/preferences.changed", &preferencesToken, dispatch_get_main_queue(), ^(int token) { (void)token; ReloadMasterSwitch(); });
        NSDictionary *p = [NSDictionary dictionaryWithContentsOfFile:kSettingsPath];
        if (p[@"MuteNotifications"]) muteNotifications = [p[@"MuteNotifications"] boolValue];
        // Fresh opt-in key: old MuteIsland values must not silently re-enable
        // the private layout path during the status-bar isolation test.
        muteIsland = [p[@"ExperimentalIslandLayout"] isKindOfClass:NSNumber.class] &&
                     [p[@"ExperimentalIslandLayout"] boolValue];
        if (p[@"Diagnostic"]) diagnostic = [p[@"Diagnostic"] boolValue];
        if ([p[@"ExtraElementIDs"] isKindOfClass:NSArray.class]) extraElementIDs = [p[@"ExtraElementIDs"] copy];
        if (muteNotifications) {
            Install(@"NCNotificationDispatcher", @"postNotificationWithRequest:", "v", "@", (IMP)HookPost, &origPost);
            Install(@"BBServer", @"publishBulletin:destinations:", "v", "@Q", (IMP)HookPublish, &origPublish);
        }
        // Do not assume private layout enum values remain identical on newer releases.
        if (os.majorVersion >= 18) {
            NSLog(@"[SilentShortcuts17] newer OS: notification hooks only; island layout not validated");
            return;
        }
        // Compatibility mode: do not even load SystemApertureUI or install
        // any of its hooks, including diagnostic registration hooks.
        if (!muteIsland) {
            NSLog(@"[SilentShortcuts17] compatibility mode: notification hooks only; no island layout hooks");
            return;
        }
        void *handle = dlopen("/System/Library/PrivateFrameworks/SystemApertureUI.framework/SystemApertureUI", RTLD_LAZY);
        if (handle) overriderForElement = (id (*)(id))dlsym(handle, "SAUILayoutSpecifyingOverriderForElement");
        Class cls = NSClassFromString(@"SAUILayoutSpecifyingOverrider");
        if (!overriderForElement || !HasSignature(cls, NSSelectorFromString(@"setPreferredLayoutMode:reason:"), "v", "qq") ||
            !Install(@"SAUILayoutSpecifyingOverrider", @"minimumSupportedLayoutMode", "q", "", (IMP)HookMinimum, &origMinimum)) {
            muteIsland = NO;
            NSLog(@"[SilentShortcuts17] island hiding disabled: unsupported private API");
            return;
        }
        NSLog(@"[SilentShortcuts17] experimental legacy island layout explicitly enabled; respring required to disable");
        Install(@"SBSystemApertureViewController", @"registerElement:", "@", "@", (IMP)HookRegisterVC, &origRegisterVC);
        Install(@"SBSystemApertureController", @"registerElement:", "@", "@", (IMP)HookRegisterController, &origRegisterController);
    }
}
