# TimeLens · Windows C++ / Qt

> [AI 接手指南](../AI_HANDOFF.md) · [未完成任务](BACKLOG.md) · [M1.2 操作指南与复测](M1.2.md) · 当前仅使用示例记录。

[Windows M0b 与 M1 验收报告](WINDOWS-M0B.md) · [开发方案](PLAN.md)

## M1 控制台

以下 M0 的构建命令同时生成 TimeLens.exe 和 TimeLens.Recorder.exe。将 Qt bin 加入 PATH 后运行前者。两个程序放在同一目录。子进程仅演练控制，未连接截图模块。可用 --self-test 执行暂停及崩溃重连回归。--preview 将当前自有 QML 窗口导出到程序旁的 preview.png 并退出。部署时对桌面程序运行 windeployqt --release --qmldir desktop，保留 VC++ 运行库并审核许可。

## M0b 复测

使用下方构建步骤之后，在 cpp 下执行。压力测试和对照会显示自有测试窗，期间请保持其可见。对照脚本仅激活它创建的窗口。Go 需要原项目的 Go 版本、CGO_ENABLED=1、兼容的 C 编译器与 .NET 9 Windows 桌面运行时及 SDK。构建脚本只复制源码到构建目录，不改原版。建议用独立的基准目录，避免混用调试过的 DLL。

~~~powershell
$b = '../build/qt-m0'
& "$b/TimeLensM0.exe" --stress
& "$b/TimeLensM0.exe" --scroll
& "$b/TimeLensM0.exe" --compat
./bench/cold.ps1 $b
./bench/build-go.ps1 $b
$results = ./bench/compare.ps1 $b
python bench/summary.py $results
~~~

## M0 基础探针

[项目开发方案](PLAN.md) · [本机验收记录](RESULTS.md)

独立 C++ 技术探针。无参数启动未打包程序会退出，目的是防止误启动。测试仅取自建的无边框窗口，不接受外部窗口句柄。运行时会短暂显示测试卡，请保持桌面解锁并让窗口正常显示。不会启动后台记录、写旧版数据、安装服务或发送截图。运行结束清除临时测试库。

## 从源码复测

需要 Windows 11 x64、可用 D3D11、MSVC x64 开发者命令行、Windows SDK 10.0.26100、CMake 3.25+、Ninja、Qt 6.10.3 MSVC 2022 x64（含 Quick、QML、Qt Quick Controls Basic、Widgets 和 SVG 插件），以及英语和简体中文 OCR 语言组件。Qt 安装目录按实际替换。首次配置要联网获取带 SHA256 校验的 SQLite 头文件和 SQLitePCLRaw.lib.e_sqlcipher 的原生 DLL，不使用 .NET 运行时。在 cpp 目录打开 Developer PowerShell 7。

~~~powershell
$qt = 'C:\Qt\6.10.3\msvc2022_64'
$env:Path = "$qt\bin;$env:Path"
cmake -S . -B ../build/qt-m0 -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt"
cmake --build ../build/qt-m0 --parallel 2
ctest --test-dir ../build/qt-m0 -V
~~~

仅测存储用 ctest -R vault。直接运行 TimeLensM0.exe --probe 输出单行 JSON，退出码 0 表示全部断言通过。可在独立 PowerShell 中设置 QT_SCALE_FACTOR 为 0.8、1.2、1.6 后复测。探针包含交互式窗口，不能在无桌面的 CI 上声称已通过。

## 包身份验证

在已开启开发者模式且安装 VC++ 运行库的本机执行下列命令。脚本用 windeployqt 放置依赖，MakeAppx 生成未签名包，临时注册解包目录并通过应用 ID 启动。已存在同名注册会拒绝运行。结束时仅注销本轮注册，不改开发者模式或证书。构建目录保留本轮 stage 和未签名包供排查，不适合分发。

~~~powershell
./package-test.ps1 -Build ../build/qt-m0
~~~

微软要求桌面应用使用 [Windows.Media.Ocr](https://learn.microsoft.com/en-us/uwp/api/windows.media.ocr) 时具备包身份。未打包结果只用于本机诊断。采集通过 [CreateForWindow](https://learn.microsoft.com/en-us/windows/win32/api/windows.graphics.capture.interop/nf-windows-graphics-capture-interop-igraphicscaptureiteminterop-createforwindow) 绑定测试窗口。加密库使用 [第三方 NuGet 原生组件](https://www.nuget.org/packages/SQLitePCLRaw.lib.e_sqlcipher/2.1.11)，仅用于可行性测试。发布前须独立审核版本、许可证和安全更新。
