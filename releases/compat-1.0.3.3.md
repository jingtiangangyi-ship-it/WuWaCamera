# WuWaCamera V1.0 · compat-1.0.3.3

鸣潮 3.8 官服、B 服、国际服三端通用包。

> **风险提示：使用第三方 MOD 可能存在封号风险，请自行评估后使用。**

## 功能

- 第一人称与越肩镜头，可调视野、肩位、距离和镜头高度。
- 可选的飞行 / 载具动态追拍。
- 沉浸式 UI 与 HUD 布局设置。
- F11 独立设置窗口与 ReShade 内嵌设置页。

## 实机示例

**第一人称**

![第一人称实机示例](https://github.com/jingtiangangyi-ship-it/WuWaCamera/blob/main/assets/screenshots/first-person.png?raw=true)

**越肩镜头**

![越肩镜头实机示例](https://github.com/jingtiangangyi-ship-it/WuWaCamera/blob/main/assets/screenshots/over-the-shoulder.png?raw=true)

**沉浸式 UI**

![沉浸式 UI 实机示例](https://github.com/jingtiangangyi-ship-it/WuWaCamera/blob/main/assets/screenshots/immersive-ui.png?raw=true)

## 本次更新

- 改善 RenoDX HDR、DLSS 5、MFG Unlock、OptiScaler、WuWa Enhancer 共存环境下的兼容问题，修复相关头发遮罩、切视角黑屏超时与转镜头卡顿。
- 在 ReShade 的 WuWaCamera 标签页提供设置界面，F11 继续打开独立窗口。
- 修复体力条跑步途中消失、关闭沉浸式 UI 后无法恢复的问题。

## 下载与安装

下载附件 **`WuWaCamera-1.0-Universal.zip`**。三个渠道使用同一文件，不需要分别下载。

正常退出游戏后，将包内 `WuWaCamera.addon64` 与 `WuWaCameraReShade.ini` 一起放入游戏 `Client/Binaries/Win64`。升级时备份并移走旧 `WuWaCameraData`，保留自己的设置文件。

需要 Windows x64、游戏 DX12 模式与支持完整附加组件的 ReShade。默认 `Z` 切视角，`F11` 打开设置。

官服已有正常使用反馈；B 服与国际服待对应端实机确认。本版本作为维护预览提供，既有稳定基线保留。

ZIP SHA256：

```text
975c3eab9745d000b59e9ad76ac333f98f50161509a7469a3b75aa5d95dda350
```
