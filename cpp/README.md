# TimeLens · Windows C++ / Qt M2.1

[打包与发布](PUBLISH.md) · [M2 操作指南](M2.md) · [验证记录](M2.1.md) · [交接](../AI_HANDOFF.md) · [开发计划](PLAN.md) · [待办](BACKLOG.md)

默认暂停。先用「查看示例」浏览隔离的合成记录，或按指南为 TimeLensSample.exe 单独授权。主界面只通过父子管道控制记录进程，截图、遮罩、去重、OCR 和数据库写入均在记录进程完成。桌面异步只读访问加密库。

## 构建

需要 Windows x64、Visual Studio 的 MSVC x64 开发环境、Windows SDK、CMake 3.25+、Ninja、Qt 6.8+ MSVC x64 的 Quick、Widgets、SVG、QML 及 vcpkg。实测 Qt 6.10.3。真实截图测试需要可交互本地桌面、D3D11、英语和简体中文 OCR。首次构建联网获取依赖。

在 x64 Developer PowerShell 7 中进入 cpp，按本机安装位置调整变量。

~~~powershell
$qt = 'C:\Qt\6.10.3\msvc2022_64'
$vcpkg = "$env:VSINSTALLDIR\VC\vcpkg"
$env:Path = "$qt\bin;$env:Path"
$b = '../build/qt-m2'
cmake -S . -B $b -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt" "-DCMAKE_TOOLCHAIN_FILE=$vcpkg/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build $b --parallel 3
ctest --test-dir $b -LE interactive --output-on-failure
& "$b/TimeLens.exe" --demo
~~~

vcpkg.json 固定 OpenSSL 依赖基线。[SqlCipher.cmake](cmake/SqlCipher.cmake) 校验 [SQLCipher 4.22.0 源码](https://github.com/sqlcipher/sqlcipher/releases/tag/v4.22.0) 的 SHA-256，用上游 NMake 和 Jimsh 生成配套源码及头文件。已有 x64-windows 安装前缀时可用 -DTIMELENS_OPENSSL_ROOT=前缀 替代工具链参数。预下载同一归档后可加 -DTIMELENS_SQLCIPHER_ARCHIVE=完整文件路径。使用新构建目录，避免加载旧 DLL。

## 验证与部署

~~~powershell
ctest --test-dir $b -L interactive -V
& "$b/TimeLensSample.exe" --soak
& "$b/TimeLensSample.exe" --endurance
& "$b/binding_test.exe" --long
& "$b/binding_test.exe" --marathon --many
& "$b/TimeLensM0.exe" --resources
cmake --build $b --target history_scale
& "$b/history_scale.exe" --100k
./deploy.ps1 -Build $b -Destination ../build/portable-new
~~~

交互测试会显示自己的测试窗口，保持测试卡在前台，切换窗口会中止或导致断言失败。--endurance 启动 60 轮加速前台测试，保持测试卡在前台直至退出，覆盖 300 次保存、遮罩内变动、敏感画面和交替撤权。binding_test --long 轮换 4 个自有纯色小窗，执行 2,000 次原生单帧检查。--marathon --many 轮换 12 个窗口共 20,000 帧，会超出 8 个绑定的缓存容量，专门验证反复淘汰。探针将匿名统计写入标准错误。

在专用、持续解锁的测试桌面，可用 binding_test.exe --many --paced-minutes 480 做 8 小时复测，4320 对应 72 小时。仅抓取自有色块窗口，每 5 秒一帧，首帧及每分钟输出一次计数，末行是汇总。将标准错误重定向至独立文件，并检查退出码和末行 pass。采样间隔达到 10 秒会报中断，不能用部分日志宣称通过。不修改电源设置。此项不含 OCR 与数据库。

基准使用临时目录，要求至少 3 GiB 空闲。可用 --10k 快速检查。部署目标必须尚不存在。未设置 VCToolsRedistDir 时需目标机已安装 x64 VC++ 运行时。可用 --self-test 验证部署目录，用 --preview --history 输出自有合成窗口 preview.png。

在已具备开发者模式的测试环境可执行 ./package-recorder-test.ps1 -Build $b。脚本验证未签名包、临时注册独立的 TimeLens.RecorderCheck 并运行测试卡，最后仅注销本轮注册。不安装证书，不更改系统设置。包身份要求见 [Windows.Media.Ocr](https://learn.microsoft.com/en-us/uwp/api/windows.media.ocr)。详见 [依赖说明](THIRD_PARTY.md)。

[M0b 报告](WINDOWS-M0B.md) 和 [M1.2 演示](M1.2.md) 保留作历史记录。Go 代码和数据库独立，macOS 暂缓。
