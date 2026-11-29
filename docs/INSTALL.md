# 安装、升级与卸载

> **风险提示：使用第三方 MOD 可能存在封号风险，请自行评估后使用。**

[下载最新三端通用包](https://github.com/jingtiangangyi-ship-it/WuWaCamera/releases/download/compat-1.0.3.3/WuWaCamera-1.0-Universal.zip)。官服、B 服和国际服使用同一 ZIP。

## 安装前提

- Windows x64。
- 游戏使用 DirectX 12 模式。
- 已安装支持完整附加组件、允许加载 `.addon64` 的 ReShade。
- 使用与游戏版本对应的 WuWaCamera 包；ReShade 本体需要单独安装。

## 首次安装

1. 正常退出游戏。
2. 找到自己所用客户端的 `Client/Binaries/Win64` 目录，确认其中有 `Client-Win64-Shipping.exe`。
3. 把同一个安装包里的两个文件一起放入该目录：

   ```text
   Client/Binaries/Win64/
   ├── WuWaCamera.addon64
   └── WuWaCameraReShade.ini
   ```

4. 正常启动游戏，在 ReShade 附加组件列表中确认 WuWaCamera 已启用。首次启动会自动释放运行依赖，按当前安装说明至少等待 30 秒，再进入可操作场景检查。
5. 默认 `Z` 切换视角，`F11` 打开设置。

首次安装无需预先创建设置文件或 `WuWaCameraData` 缓存。

## 升级旧版

1. 正常退出游戏。
2. 备份旧插件、配套 INI、`WuWaCamera.settings.ini` 和整个 `WuWaCameraData` 文件夹；如果存在 `WuWaCamera.developer.ini`，也一并保留。
3. 把旧 `WuWaCameraData` 整体移到备份目录，让新版本自行生成。
4. 从同一个新 ZIP 替换插件与配套 INI，保留自己的设置文件。
5. 启动游戏并检查设置与功能。不要从其他电脑或客户端复制缓存。

## 默认操作

| 操作 | 默认键位 |
| --- | --- |
| 切换视角 | `Z` |
| 打开设置 | `F11` |

已安装用户可能使用自定义键位，以自己的设置为准。飞行 / 载具动态追拍默认关闭，可在通用设置中开启。

## 卸载

正常退出游戏后，移除 `WuWaCamera.addon64` 与 `WuWaCameraReShade.ini`。个人设置和 `WuWaCameraData` 可留作备份。ReShade 本体按其自身方式管理。

若曾安装其他相机代理，按原作者说明处理。不要仅凭 `d3d12.dll` 等文件名删除其他工具的文件。

[返回首页](../README.md)
