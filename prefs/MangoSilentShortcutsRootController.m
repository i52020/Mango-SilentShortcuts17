#import <Preferences/PSListController.h>
#import <Preferences/PSSpecifier.h>
#import <UIKit/UIKit.h>
#import <CoreImage/CoreImage.h>
#import <QuartzCore/QuartzCore.h>
#import <notify.h>
#include <math.h>

static NSString * const kSettingsPath = @"/var/mobile/Library/Preferences/com.silentshortcuts17.tweak.plist";


static UIColor *MangoAccent(void) {
    return [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits) {
        return traits.userInterfaceStyle == UIUserInterfaceStyleDark ?
            [UIColor colorWithRed:0.89 green:0.69 blue:1.0 alpha:1.0] :
            [UIColor colorWithRed:0.64 green:0.29 blue:0.62 alpha:1.0];
    }];
}

@interface MangoGradientCard : UIView
@end
@implementation MangoGradientCard
+ (Class)layerClass { return CAGradientLayer.class; }
- (void)layoutSubviews {
    [super layoutSubviews];
    BOOL dark = self.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark;
    UIColor *a = dark ? [UIColor colorWithRed:0.32 green:0.18 blue:0.32 alpha:1] : [UIColor colorWithRed:1.0 green:0.89 blue:0.93 alpha:1];
    UIColor *b = dark ? [UIColor colorWithRed:0.24 green:0.20 blue:0.37 alpha:1] : [UIColor colorWithRed:0.90 green:0.86 blue:0.99 alpha:1];
    CAGradientLayer *gradient = (CAGradientLayer *)self.layer;
    gradient.colors = @[(__bridge id)a.CGColor, (__bridge id)b.CGColor];
    gradient.startPoint = CGPointMake(0, 0);
    gradient.endPoint = CGPointMake(1, 1);
    self.layer.cornerRadius = 24;
    self.layer.cornerCurve = kCACornerCurveContinuous;
    self.layer.masksToBounds = YES;
}
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
- (void)traitCollectionDidChange:(UITraitCollection *)previousTraitCollection {
    [super traitCollectionDidChange:previousTraitCollection];
    [self setNeedsLayout];
}
#pragma clang diagnostic pop
@end

static UITableView *MangoFindTable(UIView *view) {
    if ([view isKindOfClass:UITableView.class]) return (UITableView *)view;
    for (UIView *child in view.subviews) {
        UITableView *found = MangoFindTable(child);
        if (found) return found;
    }
    return nil;
}

static void MangoTintSwitches(UIView *view) {
    if ([view isKindOfClass:UISwitch.class]) {
        ((UISwitch *)view).onTintColor = MangoAccent();
        return;
    }
    for (UIView *child in view.subviews) MangoTintSwitches(child);
}

static UILabel *MangoLabel(NSString *text, UIFont *font, UIColor *color) {
    UILabel *label = [UILabel new];
    label.text = text;
    label.font = font;
    label.textColor = color;
    label.numberOfLines = 0;
    label.adjustsFontForContentSizeCategory = YES;
    return label;
}

@interface MangoSilentShortcutsRootController : PSListController
@property(nonatomic, weak) UITableView *mangoTable;
@property(nonatomic, strong) UIView *mangoHeader;
@end

@implementation MangoSilentShortcutsRootController

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.tintColor = MangoAccent();
}
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    UITableView *table = MangoFindTable(self.view);
    if (!table) return;
    if (!self.mangoHeader || self.mangoTable != table) {
        self.mangoTable = table;
        self.mangoHeader = [self mangoMakeHeader];
        self.mangoHeader.frame = CGRectMake(0, 0, CGRectGetWidth(table.bounds), 182);
        table.tableHeaderView = self.mangoHeader;
    }
    CGFloat width = CGRectGetWidth(table.bounds);
    if (width > 0 && fabs(CGRectGetWidth(self.mangoHeader.frame) - width) > 1.0) {
        self.mangoHeader.frame = CGRectMake(0, 0, width, 182);
        table.tableHeaderView = self.mangoHeader;
    }
    table.tintColor = MangoAccent();
    for (UITableViewCell *cell in table.visibleCells) MangoTintSwitches(cell);
}
- (UIView *)mangoMakeHeader {
    UIView *header = [UIView new];
    header.backgroundColor = UIColor.clearColor;
    MangoGradientCard *card = [MangoGradientCard new];
    card.translatesAutoresizingMaskIntoConstraints = NO;
    [header addSubview:card];

    UILabel *brand = MangoLabel(@"🥭  M A N G O", [UIFont systemFontOfSize:14 weight:UIFontWeightSemibold], MangoAccent());
    UILabel *title = MangoLabel(@"芒果禁用快捷指令通知", [UIFont systemFontOfSize:25 weight:UIFontWeightBold], UIColor.labelColor);
    title.adjustsFontSizeToFitWidth = YES;
    title.minimumScaleFactor = 0.75;
    title.numberOfLines = 1;
    UILabel *tagline = MangoLabel(@"静默运行，保留每一份便捷。", [UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline], UIColor.secondaryLabelColor);
    UILabel *version = MangoLabel(@"iOS 16–27.0.2  ·  0.1.0beta12", [UIFont monospacedDigitSystemFontOfSize:12 weight:UIFontWeightMedium], MangoAccent());
    NSString *imagePath = [[NSBundle bundleForClass:self.class] pathForResource:@"MangoIcon" ofType:@"jpg"];
    UIImage *image = imagePath ? [UIImage imageWithContentsOfFile:imagePath] : nil;
    UIImageView *icon = [[UIImageView alloc] initWithImage:image];
    icon.contentMode = UIViewContentModeScaleAspectFit;
    icon.layer.cornerRadius = 12;
    icon.layer.cornerCurve = kCACornerCurveContinuous;
    icon.clipsToBounds = YES;
    icon.translatesAutoresizingMaskIntoConstraints = NO;
    [NSLayoutConstraint activateConstraints:@[
        [icon.widthAnchor constraintEqualToConstant:44],
        [icon.heightAnchor constraintEqualToConstant:44]
    ]];
    UIStackView *brandRow = [[UIStackView alloc] initWithArrangedSubviews:image ? @[icon, brand] : @[brand]];
    brandRow.axis = UILayoutConstraintAxisHorizontal;
    brandRow.alignment = UIStackViewAlignmentCenter;
    brandRow.spacing = 10;
    UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[brandRow, title, tagline, version]];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.alignment = UIStackViewAlignmentLeading;
    stack.spacing = 6;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [card addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [card.leadingAnchor constraintEqualToAnchor:header.leadingAnchor constant:16],
        [card.trailingAnchor constraintEqualToAnchor:header.trailingAnchor constant:-16],
        [card.topAnchor constraintEqualToAnchor:header.topAnchor constant:10],
        [card.bottomAnchor constraintEqualToAnchor:header.bottomAnchor constant:-10],
        [stack.leadingAnchor constraintEqualToAnchor:card.leadingAnchor constant:20],
        [stack.trailingAnchor constraintEqualToAnchor:card.trailingAnchor constant:-20],
        [stack.centerYAnchor constraintEqualToAnchor:card.centerYAnchor]
    ]];
    return header;
}
- (NSArray *)specifiers {
    if (!_specifiers) {
        _specifiers = [[self loadSpecifiersFromPlistName:@"Root" target:self] mutableCopy];
    }
    return _specifiers;
}
- (id)readPreferenceValue:(PSSpecifier *)specifier {
    NSDictionary *p = [NSDictionary dictionaryWithContentsOfFile:kSettingsPath];
    return p[[specifier propertyForKey:@"key"]] ?: [specifier propertyForKey:@"default"];
}
- (void)setPreferenceValue:(id)value specifier:(PSSpecifier *)specifier {
    NSString *key = [specifier propertyForKey:@"key"];
    if (![key isEqualToString:@"Enabled"] && ![key isEqualToString:@"ExperimentalIslandLayout"]) return;
    NSMutableDictionary *p = [[NSDictionary dictionaryWithContentsOfFile:kSettingsPath] mutableCopy] ?: [NSMutableDictionary dictionary];
    p[key] = @([value boolValue]);
    if ([p writeToFile:kSettingsPath atomically:YES]) {
        notify_post("com.silentshortcuts17.tweak/preferences.changed");
    } else {
        UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"无法保存设置" message:@"请检查越狱环境，或注销桌面后重试。" preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"确定" style:UIAlertActionStyleDefault handler:nil]];
        [self presentViewController:alert animated:YES completion:nil];
        [self reloadSpecifiers];
    }
}
- (NSDictionary *)community {
    NSString *path = [[NSBundle bundleForClass:self.class] pathForResource:@"Community" ofType:@"plist"];
    return path ? [NSDictionary dictionaryWithContentsOfFile:path] : nil;
}
- (void)joinQQ:(PSSpecifier *)specifier {
    (void)specifier;
    NSDictionary *info = [self community];
    NSString *link = info[@"QQInviteURL"];
    NSURL *url = link.length ? [NSURL URLWithString:link] : nil;
    if (!url) return;
    __weak typeof(self) weakSelf = self;
    [[UIApplication sharedApplication] openURL:url options:@{} completionHandler:^(BOOL success) {
        if (success) return;
        dispatch_async(dispatch_get_main_queue(), ^{
            __strong typeof(weakSelf) strongSelf = weakSelf;
            if (!strongSelf) return;
            UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"加入 QQ 群（推荐）" message:[NSString stringWithFormat:@"无法打开邀请链接，请在 QQ 搜索群号 %@，或复制链接后打开。", info[@"QQGroupNumber"]] preferredStyle:UIAlertControllerStyleAlert];
            [alert addAction:[UIAlertAction actionWithTitle:@"复制群号" style:UIAlertActionStyleDefault handler:^(__unused UIAlertAction *action) { UIPasteboard.generalPasteboard.string = info[@"QQGroupNumber"]; }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"复制链接" style:UIAlertActionStyleDefault handler:^(__unused UIAlertAction *action) { UIPasteboard.generalPasteboard.string = link; }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"关闭" style:UIAlertActionStyleCancel handler:nil]];
            [strongSelf presentViewController:alert animated:YES completion:nil];
        });
    }];
}
- (void)showWeChat:(PSSpecifier *)specifier {
    (void)specifier;
    NSString *payload = [self community][@"WeChatQRPayload"];
    if (!payload.length) return;
    CIFilter *filter = [CIFilter filterWithName:@"CIQRCodeGenerator"];
    [filter setValue:[payload dataUsingEncoding:NSUTF8StringEncoding] forKey:@"inputMessage"];
    [filter setValue:@"M" forKey:@"inputCorrectionLevel"];
    CIImage *qr = filter.outputImage;
    if (!qr) return;
    CIImage *scaled = [qr imageByApplyingTransform:CGAffineTransformMakeScale(12, 12)];
    CGImageRef rendered = [[CIContext contextWithOptions:nil] createCGImage:scaled fromRect:scaled.extent];
    if (!rendered) return;
    UIImage *image = [UIImage imageWithCGImage:rendered];
    CGImageRelease(rendered);

    UIViewController *page = [UIViewController new];
    page.title = @"添加 Mango 微信";
    page.view.backgroundColor = UIColor.systemGroupedBackgroundColor;
    page.view.tintColor = MangoAccent();
    UILabel *name = [UILabel new];
    name.text = @"🥭 Mango";
    name.textColor = MangoAccent();
    name.font = [UIFont preferredFontForTextStyle:UIFontTextStyleTitle1];
    name.textAlignment = NSTextAlignmentCenter;
    UIImageView *code = [[UIImageView alloc] initWithImage:image];
    code.contentMode = UIViewContentModeScaleAspectFit;
    code.layer.magnificationFilter = @"nearest";
    UIView *whiteCard = [UIView new];
    whiteCard.backgroundColor = UIColor.whiteColor;
    whiteCard.layer.cornerRadius = 24;
    whiteCard.layer.cornerCurve = kCACornerCurveContinuous;
    whiteCard.layer.masksToBounds = YES;
    code.translatesAutoresizingMaskIntoConstraints = NO;
    [whiteCard addSubview:code];
    [NSLayoutConstraint activateConstraints:@[
        [whiteCard.widthAnchor constraintEqualToConstant:260],
        [whiteCard.heightAnchor constraintEqualToConstant:260],
        [code.topAnchor constraintEqualToAnchor:whiteCard.topAnchor constant:22],
        [code.bottomAnchor constraintEqualToAnchor:whiteCard.bottomAnchor constant:-22],
        [code.leadingAnchor constraintEqualToAnchor:whiteCard.leadingAnchor constant:22],
        [code.trailingAnchor constraintEqualToAnchor:whiteCard.trailingAnchor constant:-22]
    ]];
    UILabel *note = [UILabel new];
    note.text = @"请截图后在微信扫一扫中识别二维码，或用另一台设备扫码添加好友。\n推荐优先加入 QQ 群获取更新及反馈问题。";
    note.font = [UIFont preferredFontForTextStyle:UIFontTextStyleFootnote];
    note.textColor = UIColor.secondaryLabelColor;
    note.numberOfLines = 0;
    note.textAlignment = NSTextAlignmentCenter;
    UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[name, whiteCard, note]];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.alignment = UIStackViewAlignmentCenter;
    stack.spacing = 18;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [page.view addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.centerXAnchor constraintEqualToAnchor:page.view.centerXAnchor],
        [stack.topAnchor constraintEqualToAnchor:page.view.safeAreaLayoutGuide.topAnchor constant:24],
        [stack.leadingAnchor constraintGreaterThanOrEqualToAnchor:page.view.leadingAnchor constant:20],
        [stack.trailingAnchor constraintLessThanOrEqualToAnchor:page.view.trailingAnchor constant:-20],
        [note.widthAnchor constraintLessThanOrEqualToAnchor:page.view.widthAnchor constant:-40]
    ]];
    [self.navigationController pushViewController:page animated:YES];
}
@end
