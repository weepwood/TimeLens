# TimeLens · 个人电脑时光机

**Windows 11 x64** · [下载安装程序](https://github.com/weepwood/TimeLens/releases/download/cpp-m2.1-preview.1/TimeLens-Windows-x64-Setup.exe) · [便携 ZIP](https://github.com/weepwood/TimeLens/releases/download/cpp-m2.1-preview.1/TimeLens-Windows-x64-Portable.zip) · [版本说明和 SHA-256](https://github.com/weepwood/TimeLens/releases/tag/cpp-m2.1-preview.1) · [自动构建](.github/workflows/qt-windows.yml)

当前用户安装，卸载保留历史。构建未签名，请先校验文件。

**Windows C++ / Qt M2.1 预览版** · [试用与隐私控制](cpp/M2.md) · [构建](cpp/README.md) · [最新验证](cpp/M2.1.md) · [交接](AI_HANDOFF.md)

默认暂停，先选择应用和授权范围。仅活动模式记录程序名与前台时段。截图模式将窗口按规则遮黑，再在本机识别文字、去重并加密保存。可在时间轴按应用、日期、小时和关键词查找、放大或跨页回放。建议先用「查看示例」或随附测试卡。当前构建仅供非敏感资料试用。

![Qt M2 示例时间轴](cpp/docs/day.png)

[English](README.en.md) · [自动打包与发布](cpp/PUBLISH.md) · [隐私与安全](SECURITY.md) · [第三方依赖](cpp/THIRD_PARTY.md)

## 第一次体验 Qt 版

1. 从开始菜单打开 **TimeLens Qt**，或解压便携包运行 **TimeLens.exe**。点击「查看示例」，用合成记录体验时间轴。
2. 搜索「山野」，选择日期和小时，按空格回放。真实记录需另行授权。请先确认 Windows 英语和简体中文 OCR 组件可用，非 MSIX 环境的 OCR 支持因系统而异。
3. 升级前从托盘退出旧版。便携版和安装版共用当前用户的历史库。Go 版数据独立。

<details>
<summary>Go / Wails 旧版使用说明</summary>

以下下载、说明和 CI 徽章对应 Go 版本。两版使用独立目录和密钥。

[![Windows CI](https://github.com/weepwood/TimeLens/actions/workflows/ci.yml/badge.svg)](https://github.com/weepwood/TimeLens/actions/workflows/ci.yml)
![Windows 11 x64](https://img.shields.io/badge/Windows_11-x64-176b88)
![Stage](https://img.shields.io/badge/M2-preview-08796e)

[English](README.en.md) · [下载预览版](https://github.com/weepwood/TimeLens/releases/tag/v0.2.0-preview.1) · [使用指南](docs/M2-Windows.md) · [从源码构建](docs/development.md) · [隐私与安全](SECURITY.md)

TimeLens 是一款在本机运行的 Windows 桌面工具。它把获准应用的前台时段排成时间轴。单独开启截图后，你还能用记得的几个字，找回当时的窗口画面。

例如，你记得昨晚在编辑器里看过一段有关「关键帧回放」的笔记。按 **Ctrl+F**，输入 `关键帧 回放`，选择日期或勾选「全部日期」，再打开匹配的画面。左右键可以浏览相邻的搜索结果。

![按半小时显示前台活动，点击时段右侧的帧数查看当时的画面](docs/images/timeline.png)

## 第一次运行

1. 准备 Windows 11 x64、WebView2、[.NET 9 Desktop Runtime x64](https://dotnet.microsoft.com/download/dotnet/9.0) 和 Windows 中英文 OCR 语言组件。
2. 从 [Releases](https://github.com/weepwood/TimeLens/releases/tag/v0.2.0-preview.1) 下载 `TimeLens-M2-Windows-x64.zip`，将整个压缩包解压到同一文件夹。启动 **TimeLensDesktop.exe**。预览版未签名，建议先核对发布页的 SHA-256。
3. 在「编辑应用」中添加记事本，保存后点击「开始记录」。此时只记录进程名和时段。
4. 关闭记事本中其他私人文档，点「选择截图应用」，授权记事本。在记事本中输入「蓝色海岸 TimeLens」，停留约 10 秒。修改一句话，再停留约 10 秒。
5. 返回 TimeLens，暂停记录并搜索 `蓝色海岸`。打开结果后可查看识别文字、逐帧浏览或自动回放。试用结束可以点「忘记最近 5 分钟」，这也会删除该时间段内其他活动和画面。

> **授权前请注意**　截图按进程文件名授权，会覆盖同名程序的所有前台窗口，可能包含被其他窗口遮住的区域。遮挡框不会跟随控件移动，敏感文字检测也可能漏识别。请勿授权含密码、个人资料或机密文档的应用。

![按画面文字检索并查看对应的应用、时间和识别片段](docs/images/search.png)

两张截图均由实际前端加载虚构数据生成，没有使用个人活动记录。

## 当前能做什么

|能力|M2 预览版的行为|
|---|---|
|应用计时|首次启动暂停。按允许列表采样，空闲 2 分钟停止采样。时间轴显示的是估算时长。|
|窗口截图|每次授权一个受支持的进程名。约每 6 秒尝试一次，只捕获目标前台窗口。暂停、改列表或退出都会撤销授权。|
|本地检索|Windows OCR 识别中英文，SQLCipher 保存图片和文字，FTS5 支持多词组合。连续相似画面会合并。|
|回看与清理|按天、时段或关键词查找，支持逐帧回放、单张删除、删除时段、忘记最近 5 分钟和清空历史。|
|存储|默认保留 14 天，已用数据库页约达 2 GiB 时停止新增截图。应用无需云端账号。|

支持截图的应用包括记事本、VS Code、画图、Word、Excel、PowerPoint、Obsidian、Typora、Sublime Text 和 Notepad++。兼容性仍在验证。当前不提供浏览器网页截图、链接追溯、自然语言语义搜索、音视频录制或跨设备同步。macOS 目录仅含实验性探针。

## 项目文档

- [用户手册](docs/M2-Windows.md) 介绍授权、遮挡、托盘、快捷键和删除范围。
- [开发与故障排查](docs/development.md) 提供 Windows 构建、自动测试、打包和常见问题的排查步骤。
- [架构与数据流](docs/architecture.md) 解释窗口校验、去重、索引及删除如何配合。
- [验收记录](docs/M2-results.md) 区分已经实测的路径与仍需验证的场景。
- [更新记录](CHANGELOG.md) · [提交问题](CONTRIBUTING.md) · [安全说明](SECURITY.md)

## 依赖与许可

桌面端基于 [Go](https://go.dev/)、[Wails](https://github.com/wailsapp/wails)、[systray](https://github.com/energye/systray)、[go-keyring](https://github.com/zalando/go-keyring) 和 [go-sqlcipher](https://github.com/mutecomm/go-sqlcipher)。[ActivityWatch 与 Windrecorder 的对照实验](docs/archive/Windows-results.md)为时段合并与画面去重提供了参考。

仓库公开可读，目前没有为项目原创代码指定开源许可证。第三方依赖保留各自的许可条款。

</details>
