# Windows 开发与故障排查

[项目首页](../README.md) · [使用指南](M2-Windows.md) · [验收记录](M2-results.md)

## 构建桌面版

在 Windows 11 x64 上安装 Git、PowerShell 7、Go 1.26 或更高版本、.NET 9 SDK、Windows 11 SDK 和 WebView2。SQLCipher 需要 CGO 和 x64 C 编译器。推荐 MinGW-w64 GCC，也可以使用 Zig 0.13。Node.js 仅用于扩展测试，Python 仅用于打包和参考实验。

~~~powershell
git clone https://github.com/weepwood/TimeLens.git
Set-Location TimeLens
$env:CGO_ENABLED = '1'
$env:CC = 'gcc'
# 使用 Zig 时改用下一行
# $env:CC = 'zig cc -target x86_64-windows-gnu'
./scripts/windows.ps1
./build/TimeLensDesktop.exe
~~~

脚本会运行 Go 测试、构建桌面端、诊断程序和实验性浏览器宿主，发布 .NET 辅助程序，并执行临时加密库检查。首次构建需要下载 Go 和 NuGet 依赖。项目内的 HTML、CSS 和 JavaScript 在 Go 构建时嵌入，修改后要重新构建。

|产物|用途|
|---|---|
|`TimeLensDesktop.exe`|用户运行的主程序|
|`TimeLensProbe.exe` 与配套 DLL、JSON|主程序调用的截图与 OCR 辅助程序，保留在同一目录|
|`timelens.exe`|M0 诊断命令，不启动桌面时间轴|
|`browserhost.exe`|独立的浏览器桥接实验，不参与当前桌面记录|

## 选择测试范围

在项目根目录、沿用上面的编译器环境运行。

~~~powershell
go mod verify
go test -count=1 -tags sqlite_fts5 ./...
go vet -tags sqlite_fts5 ./...
node scripts/bridge.mjs
~~~

上面这组检查不要求交互桌面。测试使用临时库，Node 脚本用合成消息调用已构建的宿主。不要在含有真实历史的目录内替换数据库文件。

在可见桌面上安装中英文 OCR 语言组件后，可进一步验证：

~~~powershell
./scripts/windows.ps1 -Live
./build/TimeLensDesktop.exe --smoke
~~~

`-Live` 会短暂弹出合成窗口，并在当前用户的凭据管理器中创建、读取、移除随机测试项。`--smoke` 是桌面集成测试，使用隔离数据并自动退出。请检查输出中的 `UI smoke: PASS`。GUI 程序若在终端中没有输出，可用 Python 捕获标准输出。

~~~powershell
python -c "import subprocess as s; p=s.run(['build/TimeLensDesktop.exe','--smoke'],capture_output=True,timeout=45); print(p.stdout.decode()); assert p.returncode==0 and b'UI smoke: PASS' in p.stdout"
~~~

真实前台截图测试需要保持样例窗口可见，详见[交互式验证步骤](M2-Windows.md)。基础 CI 不启用桌面截图、系统凭据测试或浏览器注册。

## 打包

~~~powershell
python scripts/dist.py
Get-FileHash ./build/TimeLens-M2-Windows-x64.zip -Algorithm SHA256
~~~

Windows ZIP 包含桌面和原生依赖、使用说明、验收记录与依赖许可文件。源码 ZIP 在 Git 工作区按已跟踪文件清单选取。发布前从干净检出构建，核对压缩包内容，再在空文件夹解压并执行一次桌面集成测试。

`./scripts/windows.ps1 -Pack` 另外创建 M0 探针的 MSIX。该包只用于 Windows 包身份实验。开发模式注册、测试证书和清理步骤见[实验记录](archive/Windows.md)。常规开发无需运行注册脚本。

## 常见问题

|现象|排查顺序|
|---|---|
|出现 CGO、SQLCipher 或 FTS5 错误|确认 `go env CGO_ENABLED CC` 输出，检查编译器为 x64，再使用 `sqlite_fts5` 标签重建。不要改用明文 SQLite。|
|时间轴有时段但找不到截图|确认本次已单独授权，目标程序在前台且未空闲，检查托盘状态、系统语言包、辅助程序及同目录依赖。|
|选择截图时下拉框为空|先将受支持程序加入计时列表，保存后重新开始记录。浏览器不在支持列表。|
|截图没有新增|相似内容会去重。改变几行文字后保持窗口在前台，检查遮挡、敏感提示和剩余空间。|
|打开库失败|先退出程序并保留数据库及凭据。确认 Windows 用户与之前一致，不要删除旧凭据、覆盖库或在公开 Issue 上传原始文件。|
|搜索无结果|先去掉时段限制，勾选全部日期，使用画面上确实出现过的短词。当前还不解析自然语言。|

## 实验目录

`extensions/` 和 `cmd/browserhost/` 仅用于验证消息通信。浏览器测试会临时注册宿主，只能使用隔离测试配置。`native/mac/` 是独立探针，构建入口为 `bash scripts/mac.sh`，需要 macOS 14+ 和 Xcode 工具链。本阶段没有 Mac 桌面应用或真机验收结论。
