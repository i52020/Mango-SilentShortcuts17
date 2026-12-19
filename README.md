# 芒果禁用快捷指令通知

0.1.0beta8

- 目标系统 iOS 16.0–27.0.2，前提是有可用的 Rootless / RootHide 插件注入环境。
- iOS 17.0：Beta1 基础功能由用户实机测试通过；新版设置待测试。
- iOS 16/17：原通知和灵动岛 Hook 按运行时签名检测加载。其他系统及版本未验证。
- iOS 18/26/27：仅尝试已知通知接口，灵动岛暂时禁用，避免使用未确认的布局枚举；不代表已经适配成功。
- 设置入口与顶部卡片使用用户提供的粉紫图标；CI 根据 MangoIcon.jpg 生成 1x/2x/3x PNG。
- 保留包标识与配置路径，支持覆盖升级。

Beta5：为共享 PreferenceLoader 目录中的全部图标使用插件专属文件名，修复与其他插件的 icon.png / icon@2x.png / icon@3x.png 重名冲突。不使用 Replaces、Conflicts 或强制覆盖其他软件包。

Beta6：精简软件包简介，保留 Beta5 的功能、系统范围限制及文件冲突修复。

### 0.1.0beta7
New installation receipt notice: postinst writes a package-specific, unique receipt on configure (including reinstall/upgrade/downgrade with supported package), and SpringBoard snapshots it at injection. On confirmed unlocked home screen, display a compact pink glass card with app icon, package version, QQ group link when resource is available, and 3-second manual/automatic close. Consume receipt once; postrm removes on uninstall. Two Mango tweaks coordinate through a process-wide associated-object queue. No forced respring, network requests or notification hooks changed. Rootless and RootHide package script verification is included; actual installation/unlock/UI compatibility needs device testing.

### 0.1.0beta8
统一软件包名称、设置入口、设置顶部卡片、安装弹窗和 CI 安装包名为「芒果禁用快捷指令通知」。保留原包标识、设置域、图标、通知拦截逻辑和安装后首次注销三秒提示。CI 改为与芒果自动滑动已成功构建的 iOS 16.5 SDK 工具链一致，并显式链接 QuartzCore；上一轮失败未返回可用日志，不能确认具体原因。仍需真机验证。

### 0.1.0beta9
修复用户报告两个插件安装注销后不弹窗。安装凭据不再是启动提示的唯一条件；使用版本、安装资源 inode/创建时间及可选 postinst 凭据组成安装标识，延迟到 SpringBoard 主线程读取，用 SpringBoard 私有设置保存已读状态，避免因删除凭据失败而立即销毁卡片。增加桌面窗口兼容探测及非 key、触摸穿透专用窗口；仍需确认解锁，不改原功能。诊断文件 /var/mobile/Library/Preferences/com.silentshortcuts17.tweak.install-status.txt。真实根因仍需真机日志确认。

### 0.1.0beta10
将安装提示移至屏幕底部安全区域上方18pt，倒计时改为6.6秒并以一位小数显示；沿用已验证能显示的安装提示方案，保留手动关闭、QQ入口、双插件顺序显示和安装去重逻辑。实际底部布局及计时仍需真机确认。

### 0.1.0beta11
修复关闭按钮文字偶发空白：使用独立 UILabel、整数倒计时 7→1 秒，单秒刷新文字。安装卡片窗口改为底部卡片尺寸、UIWindowLevelNormal+2，保持非 key、不覆盖状态栏，不调用状态栏隐藏或外观接口。现有快捷指令通知及灵动岛拦截保持不变；灵动岛私有布局 hook 仅匹配快捷指令元素，但不能仅凭源码排除其与其他插件的间接冲突。状态栏闪烁根因待真机隔离测试。

### 0.1.0beta12
用户确认状态栏时间、信号、电池偶发消失早于安装弹窗，故提供默认兼容性隔离版本。普通通知拦截保持原样；全新 ExperimentalIslandLayout 选项默认 false，旧 MuteIsland 不迁移。在默认模式下不加载 SystemApertureUI，不注册 minimumSupportedLayoutMode、registerElement: hooks，不调用 setPreferredLayoutMode:reason:，也不安装岛诊断 hooks。旧版灵动岛屏蔽仅在 iOS16/17 主动开启实验开关并注销后恢复，未证明安全或修复。保留7秒底部安装弹窗及设置总开关；使用默认模式观察状态栏，若仍闪烁再禁用整个插件注入并注销以隔离普通通知路径，不能仅凭源码认定故障根因。
