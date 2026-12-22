# 兼容与常见问题

## 哪些渠道已经验证？

当前稳定基线 `v1.1-r84` 面向鸣潮 3.8，使用一份 Universal 包适配官服、B 服与国际服。已记录的最终稳定包实机确认来自官服；B 服与国际服待对应端实机确认。

游戏更新后，兼容状态需要重新确认。仓库中的游戏版本表示已记录的适配范围。

## 能与其他画面插件一起使用吗？

历史版本 `compat-1.0.3.3` 针对 RenoDX HDR、DLSS 5、MFG Unlock、OptiScaler、WuWa Enhancer 共存环境修复了索引回读与设备隔离问题。作者反馈该官服测试环境下头发遮罩、视角切换与转镜头恢复正常。

这项记录适用于该候选与已测试环境，不覆盖所有插件版本及任意组合。旧稳定包与候选的兼容修复应分别查看。

## F11 和 ReShade 内嵌设置页有什么关系？

在最新候选中，`F11` 继续打开独立设置窗口；ReShade 的 `WuWaCamera` 标签页提供同款内嵌设置界面。两种入口使用同一套设置。旧版请以对应说明为准。

## 支持手柄吗？

项目同时维护键鼠与手柄输入，作者使用 DualSense。具体设备与动作的验证范围按版本记录，反馈时请注明设备型号和输入映射软件。

## 安装后没有效果

- 确认插件放进了实际启动的客户端目录。
- 确认 ReShade 已加载并启用 WuWaCamera。
- 确认插件和配套 INI 来自同一 ZIP。
- 升级时按安装说明移走整份旧缓存，并保留个人设置。
- 如仍无效，提供同次运行的诊断材料。

## 如何提供诊断材料

普通版默认关闭详细诊断。需要复现问题时：

1. 正常退出游戏，备份 `WuWaCameraReShade.ini`。
2. 将其中的 `DetailedDiagnostics=0` 改为 `1`。动作或镜头异常可同时将 `ActionPoseTrace=0` 改为 `1`。
3. 正常启动游戏，复现问题后正常退出。
4. 双击游戏 `Win64` 目录下的 `Export-WuWaCameraDiagnostics.cmd`，收集生成的 `WuWaCamera-Diagnostics.zip`。
5. 排查结束后，把此次开启的诊断选项恢复原值。

提交前检查截图与附件，删除账号信息和不希望公开的本机路径。如果没有生成导出工具，请说明这一情况，并提供现有的 `WuWaCamera.log` 和 `WuWaCamera-addon-status.json`。

## 去哪里下载？

下载 [WuWaCamera 1.1 通用安装包](https://github.com/jingtiangangyi-ship-it/WuWaCamera/releases/download/v1.1-r84/WuWaCamera-1.1-Universal.zip)。三端共用一个包。[源代码与编译说明](../BUILD.md)单独提供。

[返回首页](../README.md)
