#import <math.h>
// Mango install receipt card. Included once by each tweak; all functions are local.
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <dlfcn.h>
static NSString *const MInstallReceiptPath = @"/var/mobile/Library/Preferences/" MANGO_INSTALL_ID @".install-receipt";
static NSData *MInstallReceipt;
static UIVisualEffectView *MInstallCard;
static UIButton *MInstallCloseButton;
static NSTimer *MInstallTimer;
static double MInstallUntil;
static id MInstallToken;
static const void *MInstallQueueKey(void) {
    // The selector is interned process-wide; both plugins share one queue,
    // while all actual implementation symbols remain local to their dylib.
    return (const void *)sel_registerName("mangoInstallCardQueue_v1");
}
static BOOL MInstallBool(id object, NSString *name, BOOL *result) {
    SEL sel = NSSelectorFromString(name);
    NSMethodSignature *sig = [object methodSignatureForSelector:sel];
    if (!sig || sig.numberOfArguments != 2 ||
        (sig.methodReturnType[0] != 'B' && sig.methodReturnType[0] != 'c')) return NO;
    *result = ((BOOL (*)(id, SEL))objc_msgSend)(object, sel);
    return YES;
}
static id MInstallObject(id object, NSString *name) {
    SEL sel = NSSelectorFromString(name);
    NSMethodSignature *sig = [object methodSignatureForSelector:sel];
    if (!sig || sig.numberOfArguments != 2 || sig.methodReturnType[0] != '@') return nil;
    return ((id (*)(id, SEL))objc_msgSend)(object, sel);
}
static UIWindow *MInstallHomeWindow(void) {
    @try {
        UIApplication *app = UIApplication.sharedApplication;
        BOOL locked = YES;
        id lock = MInstallObject(NSClassFromString(@"SBLockScreenManager"), @"sharedInstance");
        if (!MInstallBool(lock, @"isUILocked", &locked) || locked) return nil;
        SEL frontSel = NSSelectorFromString(@"_accessibilityFrontMostApplication");
        NSMethodSignature *sig = [app methodSignatureForSelector:frontSel];
        if (!sig || sig.numberOfArguments != 2 || sig.methodReturnType[0] != '@' ||
            MInstallObject(app, @"_accessibilityFrontMostApplication")) return nil;
        id icons = MInstallObject(NSClassFromString(@"SBIconController"), @"sharedInstance");
        BOOL home = NO;
        if (!MInstallBool(icons, @"isShowingHomescreen", &home) || !home) return nil;
        id switcher = MInstallObject(NSClassFromString(@"SBMainSwitcherController"), @"sharedInstance");
        BOOL switching = NO;
        if (MInstallBool(switcher, @"isVisible", &switching) && switching) return nil;
        UIWindow *fallback = nil;
        for (UIScene *scene in app.connectedScenes) {
            if (![scene isKindOfClass:UIWindowScene.class] ||
                scene.activationState != UISceneActivationStateForegroundActive) continue;
            for (UIWindow *w in ((UIWindowScene *)scene).windows) {
                if (w.hidden || w.alpha < .01 || w.windowLevel != UIWindowLevelNormal ||
                    !w.rootViewController || w.bounds.size.width < 240) continue;
                if (w.rootViewController.presentedViewController) continue;
                if (w.isKeyWindow) return w;
                if (!fallback) fallback = w;
            }
        }
        return fallback;
    } @catch (NSException *exception) { return nil; }
}
static NSString *MInstallResource(NSString *file) {
    Dl_info info = {0};
    if (!dladdr((const void *)&MInstallResource, &info) || !info.dli_fname) return nil;
    NSString *path = [NSString stringWithUTF8String:info.dli_fname];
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
static UILabel *MInstallLabel(NSString *text, CGFloat size, UIFontWeight weight, UIColor *color) {
    UILabel *label = [UILabel new];
    label.text = text; label.font = [UIFont systemFontOfSize:size weight:weight];
    label.textColor = color; label.textAlignment = NSTextAlignmentCenter;
    label.adjustsFontSizeToFitWidth = YES; label.minimumScaleFactor = .75;
    return label;
}
static void MInstallFinish(void) {
    [MInstallCard removeFromSuperview]; MInstallCard = nil; MInstallCloseButton = nil;
    [MInstallTimer invalidate]; MInstallTimer = nil;
    UIApplication *app = UIApplication.sharedApplication;
    if (MInstallToken && objc_getAssociatedObject(app, MInstallQueueKey()) == MInstallToken)
        objc_setAssociatedObject(app, MInstallQueueKey(), nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    MInstallToken = nil; MInstallReceipt = nil; MInstallUntil = 0;
}
static void MInstallLayout(UIWindow *w) {
    CGRect safe = UIEdgeInsetsInsetRect(w.bounds, w.safeAreaInsets);
    CGFloat width = MIN(342, safe.size.width - 28);
    CGFloat height = 190;
    MInstallCard.frame = CGRectMake(CGRectGetMidX(safe) - width / 2, CGRectGetMinY(safe) + 18, width, height);
}
static void MInstallShow(UIWindow *w) {
    UIApplication *app = UIApplication.sharedApplication;
    if (objc_getAssociatedObject(app, MInstallQueueKey())) return;
    // Only consume the exact receipt observed in this SpringBoard process at
    // startup. An install performed later must remain pending for next respring.
    NSData *current = [NSData dataWithContentsOfFile:MInstallReceiptPath];
    if (![current isEqualToData:MInstallReceipt]) { MInstallFinish(); return; }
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
        UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
        MInstallCloseButton = close;
        [close setTitle:@"关闭（3s）" forState:UIControlStateNormal];
        [close setTitleColor:[UIColor colorWithRed:.29 green:.13 blue:.25 alpha:1] forState:UIControlStateNormal];
        close.titleLabel.font = [UIFont monospacedDigitSystemFontOfSize:14 weight:UIFontWeightSemibold];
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
        MInstallLayout(w);
        [w addSubview:card]; [w bringSubviewToFront:card];
        if (![NSFileManager.defaultManager removeItemAtPath:MInstallReceiptPath error:nil]) {
            // Do not leave a persistent UI or replay every respring if receipt
            // consumption is not permitted. Fail closed and log.
            NSLog(@"[MangoInstall] receipt removal failed");
            MInstallFinish(); return;
        }
        MInstallUntil = NSProcessInfo.processInfo.systemUptime + 3.0;
    } @catch (NSException *exception) {
        NSLog(@"[MangoInstall] unable to present card: %@", exception.name);
        MInstallFinish();
    }
}
static void MInstallPoll(void) {
    if (!MInstallReceipt) { MInstallFinish(); return; }
    UIWindow *w = MInstallHomeWindow();
    if (MInstallCard) {
        double remaining = MInstallUntil - NSProcessInfo.processInfo.systemUptime;
        if (!w || w != MInstallCard.window || remaining <= 0) { MInstallFinish(); return; }
        MInstallLayout(w);
        [MInstallCloseButton setTitle:[NSString stringWithFormat:@"关闭（%lds）", (long)ceil(remaining)] forState:UIControlStateNormal];
        return;
    }
    if (w && !objc_getAssociatedObject(UIApplication.sharedApplication, MInstallQueueKey())) MInstallShow(w);
}
static void MangoInstallNoticeStart(void) {
    if (![NSBundle.mainBundle.bundleIdentifier isEqualToString:@"com.apple.springboard"]) return;
    // Snapshot only at injection, before the later unlock polling.
    NSData *receipt = [NSData dataWithContentsOfFile:MInstallReceiptPath];
    if (!receipt.length || receipt.length > 512) return;
    NSString *value = [[NSString alloc] initWithData:receipt encoding:NSUTF8StringEncoding];
    if (![value hasPrefix:MANGO_INSTALL_VERSION @"\n"]) return;
    dispatch_async(dispatch_get_main_queue(), ^{
        MInstallReceipt = receipt;
        MInstallTimer = [NSTimer timerWithTimeInterval:.20 repeats:YES block:^(NSTimer *timer){ MInstallPoll(); }];
        [[NSRunLoop mainRunLoop] addTimer:MInstallTimer forMode:NSRunLoopCommonModes];
    });
}
