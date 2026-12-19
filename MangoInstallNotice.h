#import <math.h>
// Mango install receipt card. Included once by each tweak; all functions are local.
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <dlfcn.h>
#import <sys/stat.h>
static NSString *const MInstallReceiptPath = @"/var/mobile/Library/Preferences/" MANGO_INSTALL_ID @".install-receipt";
static NSDictionary *MInstallIdentity;
static NSString *const MInstallSeenKey = MANGO_INSTALL_ID @".install-seen.v2";
static NSString *const MInstallStatusPath = @"/var/mobile/Library/Preferences/" MANGO_INSTALL_ID @".install-status.txt";
static UIWindow *MInstallWindow;
static NSUInteger MInstallAttempts;
static NSString *MInstallLastStatus;
@interface MangoSilentInstallWindow : UIWindow
@property(nonatomic,weak) UIView *installControl;
@end
@implementation MangoSilentInstallWindow
- (BOOL)canBecomeKeyWindow { return NO; }
- (UIView *)hitTest:(CGPoint)p withEvent:(UIEvent *)event {
    UIView *control = self.installControl;
    if (!control || control.hidden || control.alpha < .01) return nil;
    CGPoint point = [self convertPoint:p toView:control];
    return [control pointInside:point withEvent:event] ? [control hitTest:point withEvent:event] : nil;
}
@end
static void MInstallStatus(NSString *message) {
    if ([message isEqualToString:MInstallLastStatus]) return;
    MInstallLastStatus = [message copy];
    NSLog(@"[MangoInstall %@] %@", MANGO_INSTALL_ID, message);
    [message writeToFile:MInstallStatusPath atomically:YES encoding:NSUTF8StringEncoding error:nil];
}
static UIVisualEffectView *MInstallCard;
static UIButton *MInstallCloseButton;
static UILabel *MInstallCloseLabel;
static NSInteger MInstallLastSecond = -1;
static NSTimer *MInstallTimer;
static double MInstallUntil;
static const NSTimeInterval MInstallDuration = 7.0;
static id MInstallToken;
static const void *MInstallQueueKey(void) {
    // The selector is interned process-wide; both plugins share one queue,
    // while all actual implementation symbols remain local to their dylib.
    return (const void *)sel_registerName("mangoInstallCardQueue_v1");
}
static NSMethodSignature *MInstallSignature(id object, SEL sel) {
    if (!object || ![object respondsToSelector:sel]) return nil;
    Method method = class_getInstanceMethod(object_getClass(object), sel);
    const char *type = method ? method_getTypeEncoding(method) : NULL;
    return type ? [NSMethodSignature signatureWithObjCTypes:type] : [object methodSignatureForSelector:sel];
}
static BOOL MInstallBool(id object, NSString *name, BOOL *result) {
    SEL sel = NSSelectorFromString(name);
    NSMethodSignature *sig = MInstallSignature(object, sel);
    if (!sig || sig.numberOfArguments != 2 ||
        (sig.methodReturnType[0] != 'B' && sig.methodReturnType[0] != 'c')) return NO;
    *result = ((BOOL (*)(id, SEL))objc_msgSend)(object, sel);
    return YES;
}
static id MInstallObject(id object, NSString *name) {
    SEL sel = NSSelectorFromString(name);
    NSMethodSignature *sig = MInstallSignature(object, sel);
    if (!sig || sig.numberOfArguments != 2 || sig.methodReturnType[0] != '@') return nil;
    return ((id (*)(id, SEL))objc_msgSend)(object, sel);
}
static BOOL MInstallVisibleHome(UIView *root) {
    if (!root) return NO;
    NSMutableArray<UIView *> *queue = [NSMutableArray arrayWithObject:root];
    NSUInteger scanned = 0;
    while (queue.count && scanned++ < 1500) {
        UIView *v = queue.lastObject; [queue removeLastObject];
        if (v.hidden || v.alpha < .01 || !v.window) continue;
        NSString *name = NSStringFromClass(v.class);
        if (([name isEqualToString:@"SBHomeScreenView"] || [name isEqualToString:@"SBRootFolderView"] ||
             [name isEqualToString:@"SBIconListView"]) && CGRectIntersectsRect([v convertRect:v.bounds toView:v.window], v.window.bounds)) return YES;
        [queue addObjectsFromArray:v.subviews];
    }
    return NO;
}
static UIWindow *MInstallHomeWindow(void) {
    @try {
        UIApplication *app = UIApplication.sharedApplication;
        BOOL locked = YES;
        id lock = MInstallObject(NSClassFromString(@"SBLockScreenManager"), @"sharedInstance");
        if (!MInstallBool(lock, @"isUILocked", &locked) || locked) {
            MInstallStatus(@"等待解锁：锁屏或锁屏状态不可读"); return nil;
        }
        SEL frontSel = NSSelectorFromString(@"_accessibilityFrontMostApplication");
        NSMethodSignature *sig = MInstallSignature(app, frontSel);
        BOOL frontKnown = sig && sig.numberOfArguments == 2 && sig.methodReturnType[0] == '@';
        if (frontKnown && MInstallObject(app, @"_accessibilityFrontMostApplication")) {
            MInstallStatus(@"等待返回桌面"); return nil;
        }
        id icons = MInstallObject(NSClassFromString(@"SBIconController"), @"sharedInstance");
        BOOL home = NO;
        BOOL homeKnown = MInstallBool(icons, @"isShowingHomescreen", &home);
        id switcher = MInstallObject(NSClassFromString(@"SBMainSwitcherController"), @"sharedInstance");
        BOOL switching = NO;
        if (MInstallBool(switcher, @"isVisible", &switching) && switching) return nil;
        NSMutableArray<UIWindow *> *windows = [NSMutableArray array];
        for (UIScene *scene in app.connectedScenes) {
            if (![scene isKindOfClass:UIWindowScene.class] ||
                (scene.activationState != UISceneActivationStateForegroundActive &&
                 scene.activationState != UISceneActivationStateForegroundInactive)) continue;
            [windows addObjectsFromArray:((UIWindowScene *)scene).windows];
        }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        for (UIWindow *w in app.windows) if (![windows containsObject:w]) [windows addObject:w];
#pragma clang diagnostic pop
        UIWindow *fallback = nil;
        for (UIWindow *w in windows) {
            if (w == MInstallWindow || w.hidden || w.alpha < .01 || w.windowLevel != UIWindowLevelNormal ||
                !w.rootViewController || w.bounds.size.width < 240) continue;
            if (w.rootViewController.presentedViewController) continue;
            if (w.windowScene && w.windowScene.activationState == UISceneActivationStateBackground) continue;
            BOOL visibleHome = MInstallVisibleHome(w);
            if (visibleHome) return w;
            if ((homeKnown && home) || (frontKnown && !homeKnown)) {
                if (w.isKeyWindow) return w;
                if (!fallback) fallback = w;
            }
        }
        if (!fallback) MInstallStatus(@"已解锁，等待可见桌面窗口");
        return fallback;
    } @catch (NSException *exception) {
        MInstallStatus([NSString stringWithFormat:@"桌面检查异常：%@", exception.name]); return nil;
    }
}
static NSString *MInstallResource(NSString *file) {
    Dl_info info = {0};
    if (!dladdr((const void *)&MInstallResource, &info) || !info.dli_fname) return nil;
    NSString *path = [NSString stringWithUTF8String:info.dli_fname];
    if (![path isAbsolutePath]) return nil;
    for (NSString *marker in @[@"/Library/MobileSubstrate/DynamicLibraries/", @"/usr/lib/TweakInject/", @"/Library/TweakInject/"]) {
        NSRange r = [path rangeOfString:marker];
        if (r.location != NSNotFound) {
            NSString *prefix = [path substringToIndex:r.location];
            NSString *base = [prefix stringByAppendingString:@"/Library/PreferenceBundles/" MANGO_INSTALL_BUNDLE @".bundle"];
            return [base stringByAppendingPathComponent:file];
        }
    }
    return nil;
}
static NSDictionary *MInstallReadIdentity(void) {
    NSString *resource = MInstallResource(@"Info.plist");
    struct stat st = {0};
    NSString *fingerprint = nil;
    if (resource.length && stat(resource.fileSystemRepresentation, &st) == 0) {
        fingerprint = [NSString stringWithFormat:@"resource:%llu:%lld:%ld", (unsigned long long)st.st_ino,
                       (long long)st.st_birthtimespec.tv_sec, st.st_birthtimespec.tv_nsec];
    } else {
        Dl_info info = {0};
        if (dladdr((const void *)&MInstallReadIdentity, &info) && info.dli_fname && stat(info.dli_fname, &st) == 0)
            fingerprint = [NSString stringWithFormat:@"dylib:%llu:%lld:%ld", (unsigned long long)st.st_ino,
                           (long long)st.st_birthtimespec.tv_sec, st.st_birthtimespec.tv_nsec];
    }
    NSData *data = [NSData dataWithContentsOfFile:MInstallReceiptPath];
    NSString *receipt = data.length && data.length <= 512 ? [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] : nil;
    if (![receipt hasPrefix:MANGO_INSTALL_VERSION @"\n"]) receipt = nil;
    // Package identity is independent of whether postinst or receipt deletion works.
    // Prefer birth time + inode of a non-executable packaged file, not mtime/ctime
    // (which may change during signing, reboot or package manager operations).
    return @{@"version":MANGO_INSTALL_VERSION, @"file":fingerprint?:@"", @"receipt":receipt?:@""};
}
static NSDictionary *MInstallReadSeen(void) {
    id seen = [NSUserDefaults.standardUserDefaults objectForKey:MInstallSeenKey];
    return [seen isKindOfClass:NSDictionary.class] ? seen : nil;
}
static BOOL MInstallAlreadyShown(NSDictionary *identity) {
    NSDictionary *seen = MInstallReadSeen();
    if (![seen[@"version"] isEqual:identity[@"version"]]) return NO;
    NSString *a = identity[@"file"], *b = seen[@"file"];
    NSString *r = identity[@"receipt"], *old = seen[@"receipt"];
    if (a.length && b.length && ![a isEqual:b]) return NO;
    if (r.length && old.length && ![r isEqual:old]) return NO;
    return YES;
}
static BOOL MInstallSaveSeen(void) {
    // SpringBoard's own preferences are writable without deleting root-owned
    // receipts. Do not consume the pending state until the card is attached.
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    [defaults setObject:MInstallIdentity forKey:MInstallSeenKey];
    return [defaults synchronize];
}
static UILabel *MInstallLabel(NSString *text, CGFloat size, UIFontWeight weight, UIColor *color) {
    UILabel *label = [UILabel new];
    label.text = text; label.font = [UIFont systemFontOfSize:size weight:weight];
    label.textColor = color; label.textAlignment = NSTextAlignmentCenter;
    label.adjustsFontSizeToFitWidth = YES; label.minimumScaleFactor = .75;
    return label;
}
static void MInstallFinish(void) {
    [MInstallCard removeFromSuperview]; MInstallCard = nil; MInstallCloseButton = nil;
    MInstallCloseLabel = nil; MInstallLastSecond = -1;
    MInstallWindow.hidden = YES; MInstallWindow.rootViewController = nil; MInstallWindow = nil;
    [MInstallTimer invalidate]; MInstallTimer = nil;
    UIApplication *app = UIApplication.sharedApplication;
    if (MInstallToken && objc_getAssociatedObject(app, MInstallQueueKey()) == MInstallToken)
        objc_setAssociatedObject(app, MInstallQueueKey(), nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    MInstallToken = nil; MInstallIdentity = nil; MInstallUntil = 0;
}
static CGRect MInstallBottomFrame(UIWindow *w) {
    CGRect safe = UIEdgeInsetsInsetRect(w.bounds, w.safeAreaInsets);
    CGFloat width = MIN(342, safe.size.width - 28);
    CGFloat height = 190;
    CGRect frame = CGRectMake(CGRectGetMidX(safe) - width / 2, MAX(CGRectGetMinY(safe), CGRectGetMaxY(safe) - height - 18), width, height);
    // Convert the host's safe-area placement into scene coordinates. The
    // notice window itself covers only the card, not the status bar.
    id<UICoordinateSpace> space = w.windowScene ? w.windowScene.coordinateSpace : w.screen.coordinateSpace;
    return space ? [w convertRect:frame toCoordinateSpace:space] : frame;
}
static void MInstallLayout(UIWindow *host) {
    if (!host || !MInstallWindow || !MInstallCard) return;
    CGRect frame = MInstallBottomFrame(host);
    if (!CGRectEqualToRect(MInstallWindow.frame, frame)) MInstallWindow.frame = frame;
    CGRect bounds = MInstallWindow.rootViewController.view.bounds;
    if (!CGRectEqualToRect(MInstallCard.frame, bounds)) MInstallCard.frame = bounds;
}
static void MInstallUpdateCountdown(double remaining) {
    NSInteger second = MAX(1, MIN(7, (NSInteger)ceil(remaining)));
    if (second == MInstallLastSecond) return;
    MInstallLastSecond = second;
    NSString *text = [NSString stringWithFormat:@"关闭（%lds）", (long)second];
    // Independent label: no UIButton configuration/title updates or state
    // transitions can erase the countdown's visible text.
    MInstallCloseLabel.text = text;
    MInstallCloseButton.accessibilityLabel = text;
}
static void MInstallShow(UIWindow *w) {
    UIApplication *app = UIApplication.sharedApplication;
    if (objc_getAssociatedObject(app, MInstallQueueKey())) return;
    // Don't show an install that occurred after this process took its snapshot.
    if (![MInstallReadIdentity() isEqualToDictionary:MInstallIdentity]) {
        MInstallStatus(@"安装记录已变化，等待下次注销"); MInstallFinish(); return;
    }
    MInstallToken = [NSObject new];
    objc_setAssociatedObject(app, MInstallQueueKey(), MInstallToken, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    @try {
        UIColor *accent = [UIColor colorWithRed:.57 green:.24 blue:.47 alpha:1];
        UIVisualEffectView *card = [[UIVisualEffectView alloc] initWithEffect:[UIBlurEffect effectWithStyle:UIBlurEffectStyleSystemMaterialLight]];
        MInstallCard = card;
        card.layer.cornerRadius = 27; card.layer.cornerCurve = kCACornerCurveContinuous;
        card.clipsToBounds = YES; card.layer.borderWidth = 1;
        card.layer.borderColor = [UIColor colorWithWhite:1 alpha:.8].CGColor;
        card.layer.zPosition = 1100;
        UIView *tint = [UIView new]; tint.userInteractionEnabled = NO;
        tint.frame = CGRectMake(0, 0, 342, 190);
        tint.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        tint.backgroundColor = [UIColor colorWithRed:1 green:.78 blue:.89 alpha:.27];
        [card.contentView addSubview:tint];
        NSString *iconPath = MInstallResource(MANGO_INSTALL_ICON);
        UIImage *image = iconPath ? [UIImage imageWithContentsOfFile:iconPath] : nil;
        UIImageView *icon = [[UIImageView alloc] initWithImage:image ?: [UIImage systemImageNamed:@"checkmark.seal.fill"]];
        icon.contentMode = UIViewContentModeScaleAspectFill; icon.clipsToBounds = YES;
        icon.tintColor = accent; icon.layer.cornerRadius = 12;
        icon.translatesAutoresizingMaskIntoConstraints = NO;
        [icon.widthAnchor constraintEqualToConstant:42].active = YES;
        [icon.heightAnchor constraintEqualToConstant:42].active = YES;
        UILabel *title = MInstallLabel(MANGO_INSTALL_TITLE, 18, UIFontWeightSemibold, [UIColor colorWithRed:.23 green:.12 blue:.23 alpha:1]);
        UILabel *status = MInstallLabel(@"安装成功  ·  " MANGO_INSTALL_VERSION, 12, UIFontWeightMedium, accent);
        title.textAlignment = NSTextAlignmentLeft; status.textAlignment = NSTextAlignmentLeft;
        UIStackView *labels = [[UIStackView alloc] initWithArrangedSubviews:@[title, status]];
        labels.axis = UILayoutConstraintAxisVertical; labels.spacing = 3;
        UIStackView *top = [[UIStackView alloc] initWithArrangedSubviews:@[icon, labels]];
        top.alignment = UIStackViewAlignmentCenter; top.spacing = 10;
        UILabel *message = MInstallLabel(MANGO_INSTALL_MESSAGE, 13, UIFontWeightRegular, [UIColor colorWithRed:.36 green:.21 blue:.35 alpha:1]);
        message.numberOfLines = 2;
        UILabel *brand = MInstallLabel(@"M A N G O   ·   感谢使用", 11, UIFontWeightMedium, accent);
        UIButton *close = [UIButton buttonWithType:UIButtonTypeCustom];
        MInstallCloseButton = close;
        UILabel *closeText = MInstallLabel(@"关闭（7s）", 14, UIFontWeightSemibold, [UIColor colorWithRed:.29 green:.13 blue:.25 alpha:1]);
        closeText.font = [UIFont monospacedDigitSystemFontOfSize:14 weight:UIFontWeightSemibold];
        closeText.userInteractionEnabled = NO;
        closeText.isAccessibilityElement = NO;
        closeText.translatesAutoresizingMaskIntoConstraints = NO;
        [close addSubview:closeText];
        [NSLayoutConstraint activateConstraints:@[
            [closeText.leadingAnchor constraintEqualToAnchor:close.leadingAnchor constant:4],
            [closeText.trailingAnchor constraintEqualToAnchor:close.trailingAnchor constant:-4],
            [closeText.topAnchor constraintEqualToAnchor:close.topAnchor],
            [closeText.bottomAnchor constraintEqualToAnchor:close.bottomAnchor]
        ]];
        MInstallCloseLabel = closeText;
        MInstallLastSecond = -1;
        MInstallUpdateCountdown(MInstallDuration);
        close.backgroundColor = [UIColor colorWithRed:1 green:.70 blue:.84 alpha:1];
        close.layer.cornerRadius = 17; close.layer.cornerCurve = kCACornerCurveContinuous;
        [close addAction:[UIAction actionWithHandler:^(__kindof UIAction *action){ MInstallFinish(); }] forControlEvents:UIControlEventTouchUpInside];
        NSString *communityPath = MInstallResource(@"Community.plist");
        NSDictionary *community = communityPath ? [NSDictionary dictionaryWithContentsOfFile:communityPath] : nil;
        NSString *invite = [community[@"QQInviteURL"] isKindOfClass:NSString.class] ? community[@"QQInviteURL"] : nil;
        NSURL *url = invite.length ? [NSURL URLWithString:invite] : nil;
        UIStackView *buttons = [[UIStackView alloc] initWithArrangedSubviews:@[close]];
        if (url && ([@[@"https", @"http", @"mqqapi", @"mqq"] containsObject:url.scheme.lowercaseString])) {
            UIButton *qq = [UIButton buttonWithType:UIButtonTypeSystem];
            [qq setTitle:@"加入 QQ 群" forState:UIControlStateNormal];
            [qq setTitleColor:accent forState:UIControlStateNormal];
            qq.titleLabel.font = [UIFont systemFontOfSize:14 weight:UIFontWeightSemibold];
            qq.backgroundColor = [UIColor colorWithWhite:1 alpha:.58];
            qq.layer.cornerRadius = 17; qq.layer.cornerCurve = kCACornerCurveContinuous;
            [qq addAction:[UIAction actionWithHandler:^(__kindof UIAction *action){
                MInstallFinish();
                [UIApplication.sharedApplication openURL:url options:@{} completionHandler:^(BOOL success){
                    if (!success) UIPasteboard.generalPasteboard.string = invite;
                }];
            }] forControlEvents:UIControlEventTouchUpInside];
            [buttons insertArrangedSubview:qq atIndex:0];
        }
        buttons.distribution = UIStackViewDistributionFillEqually; buttons.spacing = 9;
        [buttons.heightAnchor constraintEqualToConstant:37].active = YES;
        UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[top, message, brand, buttons]];
        stack.axis = UILayoutConstraintAxisVertical; stack.spacing = 9;
        stack.translatesAutoresizingMaskIntoConstraints = NO;
        [card.contentView addSubview:stack];
        [NSLayoutConstraint activateConstraints:@[
            [stack.leadingAnchor constraintEqualToAnchor:card.contentView.leadingAnchor constant:16],
            [stack.trailingAnchor constraintEqualToAnchor:card.contentView.trailingAnchor constant:-16],
            [stack.centerYAnchor constraintEqualToAnchor:card.contentView.centerYAnchor]
        ]];
        // Non-key, card-sized window below the status-bar window level.
        // No full-screen overlay or status-bar appearance modifications.
        CGRect noticeFrame = MInstallBottomFrame(w);
        MangoSilentInstallWindow *overlay = w.windowScene ? [[MangoSilentInstallWindow alloc] initWithWindowScene:w.windowScene] : [[MangoSilentInstallWindow alloc] initWithFrame:noticeFrame];
        overlay.frame = noticeFrame; overlay.backgroundColor = UIColor.clearColor;
        overlay.windowLevel = UIWindowLevelNormal + 2;
        UIViewController *host = [UIViewController new];
        host.view.backgroundColor = UIColor.clearColor;
        overlay.rootViewController = host;
        MInstallWindow = overlay;
        overlay.installControl = card;
        [host.view addSubview:card];
        card.frame = host.view.bounds;
        card.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        overlay.hidden = NO;
        [host.view layoutIfNeeded];
        MInstallLayout(w);
        MInstallUntil = NSProcessInfo.processInfo.systemUptime + MInstallDuration;
        if (MInstallSaveSeen()) MInstallStatus(@"弹窗已显示：7秒自动关闭");
        else MInstallStatus(@"弹窗已显示，但保存已读记录失败");
    } @catch (NSException *exception) {
        MInstallStatus([NSString stringWithFormat:@"弹窗创建异常：%@", exception.name]);
        MInstallFinish();
    }
}
static void MInstallPoll(void) {
    if (!MInstallIdentity) {
        // Deferred startup read accommodates files unavailable at dylib injection.
        MInstallIdentity = MInstallReadIdentity();
        if (MInstallAlreadyShown(MInstallIdentity)) { MInstallStatus(@"本次安装已提示"); MInstallFinish(); return; }
        MInstallStatus([MInstallIdentity[@"receipt"] length] ? @"检测到安装凭据，等待解锁" : @"安装凭据缺失，使用版本及安装文件标识，等待解锁");
    }
    UIWindow *w = MInstallHomeWindow();
    if (MInstallCard) {
        double remaining = MInstallUntil - NSProcessInfo.processInfo.systemUptime;
        if (!w || !MInstallWindow || (w.windowScene && w.windowScene != MInstallWindow.windowScene) || remaining <= 0) { MInstallFinish(); return; }
        MInstallLayout(w);
        MInstallUpdateCountdown(remaining);
        return;
    }
    if (w && !objc_getAssociatedObject(UIApplication.sharedApplication, MInstallQueueKey())) MInstallShow(w);
    else if (++MInstallAttempts >= 9000) { MInstallStatus(@"等待桌面超时，保留待提示状态"); MInstallFinish(); }
}
static void MangoInstallNoticeStart(void) {
    if (![NSBundle.mainBundle.bundleIdentifier isEqualToString:@"com.apple.springboard"]) return;
    // Always start the deferred check, even if postinst failed to write its
    // receipt or the path is unavailable at injection. Never run in other apps.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        if (MInstallTimer) return;
        MInstallAttempts = 0;
        MInstallTimer = [NSTimer timerWithTimeInterval:.20 repeats:YES block:^(NSTimer *timer){ MInstallPoll(); }];
        [[NSRunLoop mainRunLoop] addTimer:MInstallTimer forMode:NSRunLoopCommonModes];
        MInstallPoll();
    });
}
