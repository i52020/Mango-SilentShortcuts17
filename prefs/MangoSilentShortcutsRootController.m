#import <Preferences/PSListController.h>
#import <Preferences/PSSpecifier.h>
#import <UIKit/UIKit.h>
#import <CoreImage/CoreImage.h>
#import <notify.h>

static NSString * const kSettingsPath = @"/var/mobile/Library/Preferences/com.silentshortcuts17.tweak.plist";

@interface MangoSilentShortcutsRootController : PSListController
@end

@implementation MangoSilentShortcutsRootController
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
    if (![key isEqualToString:@"Enabled"]) return;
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
    UILabel *name = [UILabel new];
    name.text = @"Mango";
    name.font = [UIFont preferredFontForTextStyle:UIFontTextStyleTitle1];
    name.textAlignment = NSTextAlignmentCenter;
    UIImageView *code = [[UIImageView alloc] initWithImage:image];
    code.contentMode = UIViewContentModeScaleAspectFit;
    code.layer.magnificationFilter = @"nearest";
    UIView *whiteCard = [UIView new];
    whiteCard.backgroundColor = UIColor.whiteColor;
    whiteCard.layer.cornerRadius = 16;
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
