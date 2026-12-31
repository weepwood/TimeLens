# Windows 技术验证与 M1 试用说明

## 使用桌面版

打开 build/TimeLensDesktop.exe。首次启动不记录。点击「＋ 记事本」，保存并暂停，再点「开始记录」。把记事本留在前台至少 6 秒，回到时间轴查看时段。也可以手动输入多个英文进程名，用逗号分隔。更改列表会暂停记录。

- 每 2 秒检查前台，按可执行文件名精确匹配，忽略大小写。仅存名称和时间，不读窗口标题、网页、文档或屏幕。相同文件名不能区分安装路径、浏览器配置和隐身状态。不要添加敏感应用。
- 未授权、空闲超过 120 秒、桌面不可访问或进程查询失败时中断时段。样本间超过 5 秒开启新段。按首尾样本估时，只有一次样本时显示 0 秒。每次重启应用都需重新开启记录。
- 时间轴按本机时区显示，支持前后日期、应用名筛选、逐条删除、忘记最近 5 分钟及清空记录。跨午夜按日裁剪展示，单条删除会删整个原始时段。清空不移除应用列表或密钥。
- 记录中关闭窗口收起到托盘，左键重开，右键暂停或退出。已暂停时关闭即退出。绿色托盘图标表示采样已启用。
- Windows 凭据管理器保存 TimeLens-M1 的随机密钥，本地加密库位于 %LOCALAPPDATA%/TimeLens/activity.db。删除该凭据会导致数据无法读取。启动时移除结束于 14 天之前的时段。删除是应用层逻辑删除，库文件可能保留可复用空间。
- 桌面端为 Windows x64 开发预览，需要 WebView2。仅用 Wails 与本地 HTML/CSS/JS，没有 Node 运行时依赖。截图索引目前是单独的 M0 验证程序，桌面端不自动运行它。

## 开发验证

Go 1.26+、CGO、MinGW GCC 或 Zig、Windows SDK、.NET 9 SDK。使用仓库根目录 PowerShell 7。

~~~powershell
./scripts/windows.ps1 -Live -Pack
./scripts/package-test.ps1
go test -count=1 -tags sqlite_fts5 ./...
go vet -tags sqlite_fts5 ./...
node scripts/bridge.mjs
~~~

包测试只适用于已经启用开发者模式且没有注册 TimeLens.M0 的电脑。脚本用短期自签证书对测试副本签名，解包后按开发模式注册，启动后校验包身份和检索，注销测试应用。测试包会在自身 LocalState 暂存只含合成画面的 JSON，普通探针通过 stdout 传输。没有安装根证书。此流程不验证正式证书信任或商店分发。

前台测试需先构建探针。设置环境变量 TIMELENS_LIVE_TEST=1 后执行 go test -count=1 -tags sqlite_fts5 -run TestForegroundFixture ./cmd/desktop。测试期间让 TimeLens Activity Fixture 窗口保持前台至少 2 秒。

浏览器集成测试使用 Node、playwright-core 及独立测试浏览器。node scripts/browser-live.cjs 后传入 Chrome for Testing 或 Edge 的 exe 路径。临时注册单扩展 ID 的当前用户宿主，关闭时清理。真实切换空白标签，其余隐私状态使用模拟信号。不要用此流程采集私人标签。

参考实验脚本 scripts/compare.py 接受 aw-core、Windrecorder 两个源码目录及测试探针路径。需要 Python、OpenCV、NumPy 和 aw-core 所需的 Python 包。只加载上游的心跳合并与帧比较模块，不启动上游后台录制。
