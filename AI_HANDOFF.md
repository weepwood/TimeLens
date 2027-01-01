# TimeLens · Windows C++ / Qt M2.1 交接

当前开发线为 cpp/windows-m2-local。Go 代码和库独立保留，macOS 暂缓。请先读 [试用](cpp/M2.md)、[构建](cpp/README.md)、[测试证据](cpp/M2.1.md) 和 [待办](cpp/BACKLOG.md)。在本机 Windows 桌面运行 CTest。只使用测试卡和临时库，禁止把个人画面、授权文件、数据库及密钥写进仓库或日志。

## 当前实现

- desktop/Home.qml 管理导航、确认、隐私遮挡和托盘状态。Privacy.qml、MaskPreview.qml 与 rules.cpp 负责授权。启动确认绑定当前策略文件摘要，确认时和后台启动时再次校验。进入隐私中心、关闭窗口和删除都会请求暂停。
- core/channel.cpp 和 desktop/worker.cpp 使用父子标准管道、版本化消息、限长、请求序号、心跳和独立的可撤回事件。后台单写。重连必须保持暂停。不要将沙箱或测试卡的特殊路径用于普通用户窗口。
- recorder/monitor.cpp、session.cpp、timing.h 与 core/win_session.cpp 处理焦点、会话、空闲和采样时序。capture.cpp 的 M0 入口只能抓自己，生产入口为带授权票据的 grab。每次最多一项在途任务。遮罩在 core/frame.cpp 中先于指纹、OCR 和 PNG。
- core/history.cpp 用独立 SQLCipher 库，v1 到 v2 在同一事务重建 FTS。desktop/library.cpp 异步读取，查询取消、媒体访问代次和正文请求分别控制。Timeline.qml、PhotoView.qml、ReadingPane.qml 是回放入口。
- 运行 --demo 或 --self-test 不会开启真实记录。TimeLensSample.exe --verify 使用自己的 HWND、PID 和临时目录，覆盖生产控件到后台和回放。--soak 运行 30 张，结果输出到标准错误。

## 接下来优先做

1. 读 [M2.1 结果](cpp/M2.1.md)，用 TimeLensM0.exe --resources、TimeLensSample.exe --endurance 和 binding_test.exe --marathon --many 在其他驱动上复测。保留 2048 句柄的停止保护。每个进程只测一次 WGC 能力，至多保留 8 个不含像素的绑定。每次采样仍创建独立会话，暂停清空绑定，禁止复用上一目标的画面。
2. 补实际锁屏、休眠、远程切换、多屏混合 DPI、应用升级、低空间和缺语言包验证。当前消息注入仅覆盖本进程的隐藏消息窗口。记录首次失败和环境，避免对真实用户应用运行自动化。
3. 补长时间高频采样资源曲线、拖动空白率和滚动去重误差。验证大库过期清理与 WAL 临时空间，按小时浏览已接入，可继续完善自定义时间段删除。
4. 正式分发前做干净虚机、签名、许可与更新回滚核查。预览版由 [GitHub Actions](.github/workflows/qt-windows.yml) 发布，详见 [流程](cpp/PUBLISH.md)。浏览器、语义检索、旧数据导入和 macOS 另行安排。
