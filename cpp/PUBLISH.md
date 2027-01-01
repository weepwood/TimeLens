# Windows x64 打包与发布

[Qt Windows x64 工作流](../.github/workflows/qt-windows.yml) 使用 GitHub 托管的 windows-2025 运行器。Go 版保留单独的 [Windows CI](../.github/workflows/ci.yml)。当前 Qt 实现依赖 MSVC、WinRT、WGC 和 DPAPI，不能直接在 macOS 或 Linux 编译。

## 测试构建

修改 cpp 或工作流时，推送至 main、cpp/** 或提交 PR 会运行构建。也可以在 Actions → Qt Windows x64 → Run workflow 手动选择分支。普通构建从 Artifacts 下载 TimeLens-Qt-Windows-x64，保留 14 天。手动运行不会创建 Release。

1. windows-ci.ps1 从官方仓库下载 Qt MSVC 2022 x64，按 qt-windows.json 核对 SHA-256，并拉取 vcpkg.json 指定的提交。SQLCipher 使用 cmake/SqlCipher.cmake 固定的源码归档和校验值。
2. 编译 Release，运行非交互 CTest，再用 deploy.ps1 收集运行库。托管环境不验证真实前台、OCR 和锁屏，请另按 [本机验收说明](README.md) 复测。
3. 用 windows.iss 生成当前用户安装程序。测试机安装至临时目录，缩减 PATH，运行合成数据跨页自测，然后卸载并检查主程序已移除。ZIP 使用同一部署目录。
4. 另行下载并核验对应 Qt 源码。只有发布任务使用 contents: write，其他任务只读。使用 GitHub 自动提供的 GITHUB_TOKEN，无需保存个人令牌。

## 创建开发预览

先更新 RELEASE.md、更新日志和中英文首页的下载标签。确认 main 已通过构建并指向要发布的提交。以下以首次 M2.1 预览为例，后续递增末位，不复用旧标签。

~~~powershell
git fetch origin main --tags
git tag -a cpp-m2.1-preview.1 origin/main -m "TimeLens Qt M2.1 preview 1"
git push origin refs/tags/cpp-m2.1-preview.1
~~~

标签格式为 cpp-m数字.数字-preview.数字。标签推送会重新构建，通过后核验两个 Windows 文件并附上 Qt 源码，创建 GitHub Pre-release。查看 Actions 日志和 Releases 附件，下载后用 Get-FileHash 与 SHA256SUMS.txt 比较。任务因网络中断失败可对同一提交重试。若需修改源码，使用新标签。

## 安装与数据

安装包未签名。应用装到当前用户的 Programs 目录，不创建自启动任务。升级前先从托盘退出。卸载与切换至便携包均保留 %LOCALAPPDATA%\TimeLens\LocalHistory-v2。回滚前先核对数据库兼容性，避免用旧程序写入新库。
