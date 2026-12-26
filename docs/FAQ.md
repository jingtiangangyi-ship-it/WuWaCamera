# 兼容与常见问题

## 哪些渠道已经验证？

稳定版 `v1.3.2` 面向鸣潮 4.0。官服、B 服与国际服共用一个安装包。Steam 玩家已反馈兼容修复候选可以运行。游戏热更新后仍需重新验证兼容性。

安装后按 F11，标题应显示 V1.3.2。日志中的 `1.3.2-4.0-universal` 是该版本的内部构建号。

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
- 如果日志报 `Existing managed cache changed`，退出游戏后把 `WuWaCameraData` 改名备份，保留 `WuWaCamera.settings.ini`，然后重启。
- 如仍无效，提供同次运行的诊断材料。

## 如何提供诊断材料

进入可操作场景后，等待插件初始化并尝试 F11 和 Z。退出游戏，提供同次运行的 `WuWaCamera.log`。若没有这个文件，请提供 `ReShade.log` 中包含 WuWaCamera 的行。提交前移除个人路径与账号信息。

## 去哪里下载？

下载 [WuWaCamera 1.3.2 通用安装包](https://github.com/jingtiangangyi-ship-it/WuWaCamera/releases/download/v1.3.2/WuWaCamera-1.3.2-Universal.zip)。三端共用一个包。[源代码与编译说明](../BUILD.md)单独提供。

[返回首页](../README.md)

## 为什么诊断显示待验证？

进入第一人称，转动视角后立即查看诊断。跟转与视角辅助查看近 5 秒的写入记录，静止或未触发时可能显示等待。切换角色后，遮罩需要重新收到当前模型的绘制确认。若持续受阻，请附上对应提示、客户端渠道和本次 WuWaCamera.log。
