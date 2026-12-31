# TimeLens · Windows Qt M0

[项目开发方案](PLAN.md) · [本机验收记录](RESULTS.md)

独立 C++ 技术探针。无参数启动未打包程序会退出，目的是防止误启动。测试仅取自建的无边框窗口，不接受外部窗口句柄。运行时会短暂显示测试卡，请保持桌面解锁并让窗口正常显示。不会启动后台记录、写旧版数据、安装服务或发送截图。运行结束清除临时测试库。

## 从源码复测

需要 Windows 11 x64、可用 D3D11、MSVC x64 开发者命令行、Windows SDK 10.0.26100、CMake 3.25+、Ninja、Qt 6.10.3 MSVC 2022 x64（含 Quick 和 QML），以及英语和简体中文 OCR 语言组件。Qt 安装目录按实际替换。首次配置要联网获取带 SHA256 校验的 SQLite 头文件和 SQLitePCLRaw.lib.e_sqlcipher 的原生 DLL，不使用 .NET 运行时。在 cpp 目录打开 Developer PowerShell 7。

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
