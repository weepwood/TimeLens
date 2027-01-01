## Windows 11 x64 · C++ / Qt 开发预览

首次使用建议下载 **TimeLens-Windows-x64-Setup.exe**，运行后从开始菜单打开 TimeLens Qt。只为当前用户安装，无需管理员权限。便携版请选择 **TimeLens-Windows-x64-Portable.zip**，解压后运行 TimeLens.exe。两种方式使用同一份本地记录，请勿同时运行。升级前先从托盘彻底退出旧版。

- 按应用授权，在前台窗口截图前后复查权限。遮罩先于 OCR 和存储，默认暂停。
- 本地加密检索、按小时筛选、正文高亮、双尺度去重、跨页和倍速回放。
- 本机完成 20,000 帧窗口轮换和 60 轮暂停或撤权测试。后台句柄仍有缓慢增长，8/72 小时长测尚未完成。

**限制**　此预览未签名，Windows 可能提示未知发布者。请先校验 SHA256SUMS.txt。OCR 依赖 Windows 英语和简体中文识别组件，非 MSIX 环境可用性因系统而异。建议先点「查看示例」，仅用非敏感内容试用。遮罩和敏感词识别可能漏检。卸载保留当前用户的本地数据，需要清空时请先在应用中操作。Go 版数据独立，暂不支持 macOS。

[使用指南](https://github.com/weepwood/TimeLens/blob/main/cpp/M2.md) · [测试报告](https://github.com/weepwood/TimeLens/blob/main/cpp/M2.1.md) · [第三方依赖](https://github.com/weepwood/TimeLens/blob/main/cpp/THIRD_PARTY.md)

**English** — Windows 11 x64 preview. Choose Setup for a per-user installation or extract Portable and run TimeLens.exe. Unsigned. Try the synthetic demo first. Uninstall preserves history. Qt-6.10.3-sources.zip contains dependency sources only.
