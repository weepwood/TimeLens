# TimeLens · 给下一位开发者和 AI 的交接单

> **最新复测 4/5。** 缩略图两次只解码 115、13 张，均未达到大于 200 的门槛。详见 [B1](cpp/BACKLOG.md)。请先保留失败用例并定位，可与授权模块分开推进。

**先确认分支。** [C++ 开发线](https://github.com/weepwood/TimeLens/tree/cpp/windows-m1) 的交接标签为 `cpp-m1.1-preview.1`，功能基线为 `970defc`。[main](https://github.com/weepwood/TimeLens/tree/main) 保留 Go/Wails M2 预览版，基线为 `d06be98`。里程碑按技术栈分开编号。目标平台为 Windows 11 x64，macOS 暂缓。

## 可以直接转发的任务

> 请从 https://github.com/weepwood/TimeLens 的 cpp/windows-m1 分支继续开发。若使用本次交接包，直接从包内根目录开始。先读 AI_HANDOFF.md、cpp/BACKLOG.md、cpp/PLAN.md 和 cpp/WINDOWS-M0B.md，复测现有基线。使用 C++20、Qt Quick/QML 和 Windows 原生 API，保留 Go 版及其数据。先做 M1.2 的授权、排除规则及隐私策略测试，再推进 M1.3 和 M1.4。第一批交付应包含可操作的授权界面、独立的策略判断代码、自动化测试和更新后的进度表。用合成窗口及临时数据验证，保持默认暂停。未完成授权、暂停撤销和提交前复核时不要开启真实屏幕采集。不要改动 macOS。按任务编号报告代码、测试结果、失败项和待真机验证的条件。

## 第一次接手

~~~powershell
git clone --branch cpp/windows-m1 https://github.com/weepwood/TimeLens.git
cd TimeLens
git status -sb
git log -1 --oneline
git switch -c work/m1-privacy
~~~

若远端已经推进，用最新代码核对任务表。仅需还原此次快照时，从标签 cpp-m1.1-preview.1 建分支。ZIP 不含 Git 历史，可跳过 Git 命令。

在 MSVC x64 Developer PowerShell 7 中，从仓库根目录执行。需要 Windows SDK 10.0.26100、Qt 6.10.3 MSVC x64 的 Quick、QML、Widgets、Ninja、CMake 3.25+ 和中英文 OCR 语言组件。按机器修改 Qt 路径，首次配置需要联网下载固定哈希的依赖。

~~~powershell
$qt = 'C:\Qt\6.10.3\msvc2022_64'
$env:Path = "$qt\bin;$env:Path"
cmake -S cpp -B build/qt -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt"
cmake --build build/qt --parallel 2
ctest --test-dir build/qt --output-on-failure
& ./build/qt/TimeLens.exe
~~~

运行全套测试需要解锁的交互桌面和 D3D11。无桌面时先跑 `ctest --test-dir build/qt -R "^vault$" -V`，其余自测标为未执行。当前 GitHub Actions 主要验证 Go 线。仅凭其绿色状态无法判断 Qt 是否通过。更多命令见 [构建和复测](cpp/README.md)。

## 现状与代码入口

| 入口 | 已经能做 | 尚缺 |
|---|---|---|
| [桌面控制台](cpp/desktop/desktop.cpp) 和 [QML](cpp/desktop/Home.qml) | 托盘、快捷键、暂停演练、断线手动重连 | 应用选择、隐私中心、历史、搜索和设置 |
| [子进程](cpp/desktop/worker.cpp) | 继承匿名管道，启动回复 1 PAUSED，接受 1 TEST、1 PAUSE、1 EXIT，断开退出 | 无采集、持久化或策略引擎。TEST 只返回 TESTING |
| [M0 探针](cpp/main.cpp) 和 [采集模块](cpp/capture.cpp) | 仅本进程可见窗口，WGC、D3D11、固定遮罩、完全重复检测和双语 OCR | 生产授权与目标验证，不能直接删除自有 PID 限制 |
| [临时库](cpp/vault.cpp) | DPAPI 密钥封装、SQLCipher、FTS5、加密回读及基准 | 密钥和库只在测试生命周期内，正式事务、恢复、迁移和删除待开发 |
| [时间轴基准](cpp/timeline.cpp)、[配对测试](cpp/benchmark.cpp) | 合成 PNG、窗口和临时数据，原始结果在 [bench/results](cpp/bench/results) | 真实历史的缓存和解密、跨屏及长期负载 |
| [Go 桌面](cmd/desktop/capture_windows.go)、[存储](internal/store)、[扩展](extensions) | 旧实现可参考授权、取消、去重和索引 | C++ 另建数据目录、密钥、应用身份和浏览器宿主，默认不导入旧库 |

**以实际代码为准。** [设计方案](cpp/PLAN.md) 描述目标。当前 IPC 只有继承管道和短文本协议。设计中的命名管道、请求 ID、策略版本、取消与写库均未交付。M0 的包身份验证只覆盖探针。Go 版说明、截图和发布包不代表 C++ 当前能力。

## 接下来按什么顺序做

1. 打开 [未完成任务和验收表](cpp/BACKLOG.md)，先做 P0 的 A1–A4。并行可做 B 组回归。M1 首轮只实现授权和防误采，录屏入口仍关闭。
2. M1 完成后，按 D1–D5 接入本地闭环，再做 E 组搜索和 F 组发布。旧路线的差异记录在 [Go 验收报告](docs/M2-results.md)。
3. 每次交付更新任务表状态、对应提交和证据。区分通过、失败、没条件运行。不要提交真实屏幕、OCR 正文、用户路径、密钥、数据库或诊断转储。

技术验证见 [M0a](cpp/RESULTS.md) 与 [M0b](cpp/WINDOWS-M0B.md)。本轮 30 对单窗口采集链路中位耗时为 Go 662.36 ms、C++ 133.13 ms。Go 每次重启助手，指纹算法也不同。结论不覆盖常驻 .NET、全应用资源占用或不同硬件。
