<div align="center">

# WuWaCamera

### 换个视角，走进鸣潮。

第一人称 · 越肩镜头 · 沉浸式 UI

[下载最新版本](https://github.com/jingtiangangyi-ship-it/WuWaCamera/releases/tag/compat-1.0.3.3) · [安装说明](docs/INSTALL.md) · [兼容与常见问题](docs/FAQ.md) · [English](README.en.md)

</div>

**新版 1.1 源码** · [查看代码](source) · [编译说明与版本对应表](BUILD.md) · [GPL-3.0-only](LICENSE)

这份源码对应 `1.0.3.84`。早期 GameBanana 同名 1.1 使用 `1.0.3.19`，下方 GitHub 下载链接则指向更早的 1.0。三个构建不同。新版尚未验证鸣潮 4.0。

---

WuWaCamera 是为《鸣潮》制作的 ReShade 相机附加组件。用第一人称探索世界，用越肩视角观察角色与动作，也可以通过沉浸式 UI 减少画面中的界面元素。

> **风险提示：使用第三方 MOD 可能存在封号风险，请自行评估后使用。**

![第一人称实机示例：俯瞰城市，保留角色手部与待机动作](assets/screenshots/first-person.png)

*第一人称实机示例*

## 你可以用它做什么

| 功能 | 体验 |
| --- | --- |
| 第一人称 | 从角色视角探索，支持镜头高度、视野与头部显示设置。 |
| 越肩镜头 | 调整肩位、距离与视野，搭配动作镜头。 |
| 飞行 / 载具动态追拍 | 可选的转弯倾斜、弹性跟随与速度视野变化；默认关闭。 |
| 沉浸式 UI | 按需隐藏界面，配置脱战显示策略与 HUD 布局。 |
| 游戏内设置 | 按 `F11` 打开独立设置窗口，也可在 ReShade 的 WuWaCamera 标签页调整。 |

支持键鼠与手柄使用；具体构建的输入设备验证范围随版本说明记录。

## 实机示例

### 越肩镜头

![越肩镜头实机示例：角色靠近镜头，保留前方街景](assets/screenshots/over-the-shoulder.png)

### 沉浸式 UI

![沉浸式 UI 实机示例：队伍信息、状态条与技能图标布局](assets/screenshots/immersive-ui.png)

## 开始使用

需要 **Windows x64、游戏 DirectX 12 模式，以及支持完整附加组件的 ReShade**。

1. [下载三端通用包](https://github.com/jingtiangangyi-ship-it/WuWaCamera/releases/download/compat-1.0.3.3/WuWaCamera-1.0-Universal.zip)，官服、B 服和国际服使用同一份文件。
2. 正常退出游戏，将同一安装包中的两个文件放进游戏 `Client/Binaries/Win64` 目录。
3. 启动游戏，确认 ReShade 已启用 WuWaCamera，等待初始化完成。
4. 默认按 `Z` 切换视角，按 `F11` 打开设置。已安装用户沿用自己的键位。

首次安装、升级与卸载步骤见 [安装说明](docs/INSTALL.md)。

## 版本与兼容

| 项目 | 当前记录 |
| --- | --- |
| 最新下载 | V1.0 · `compat-1.0.3.3` |
| 对应游戏版本 | 鸣潮 3.8 |
| 包的目标渠道 | 官服、B 服、国际服共用 Universal 包 |
| 实机验证 | 官服反馈正常；B 服、国际服待对应端实机确认 |

本次更新改善多插件共存兼容，增加 ReShade 内嵌设置面板，并修复体力条恢复异常。详见 [兼容说明](docs/FAQ.md) 与 [更新记录](CHANGELOG.md)。

## 反馈与交流

遇到问题时，请在 [Issues](https://github.com/jingtiangangyi-ship-it/WuWaCamera/issues) 提供游戏版本、渠道、MOD 版本、输入设备、其他插件，以及复现步骤。镜头或显示问题最好附上截图或短视频。

诊断包生成方式见 [排查说明](docs/FAQ.md#如何提供诊断材料)。公开提交前请检查附件，去掉账号信息和不希望分享的本机路径。
