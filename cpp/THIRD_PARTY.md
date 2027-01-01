# TimeLens Windows 预览版依赖

随附的 Qt 运行库是动态链接的，按原文件名及插件目录布置。保留替换兼容 Qt 库及为调试此类修改而逆向工程的权利。Qt 版权归 The Qt Company Ltd. 及各贡献者。见 licenses 中的 GNU LGPL v3 和 GPL v3。对应本次构建使用的官方 Qt 6.10.3 源码见 [Qt 源码归档](https://download.qt.io/archive/qt/6.10/6.10.3/submodules/)，包括 qtbase、qtdeclarative、qtsvg、qtshadertools。可用同版本 MSVC x64 动态版替换目录中的对应 DLL 与插件，重新运行桌面自测。

- SQLCipher 4.22.0 由源码构建，见 SQLCipher-LICENSE.md、SQLite-LICENSE.md 和 [固定版本源码](https://github.com/sqlcipher/sqlcipher/tree/v4.22.0)。
- OpenSSL 3.5.10 来自 vcpkg，见 OpenSSL-LICENSE.txt。
- Windows SDK、Windows OCR、Visual C++ 运行时由 Microsoft 提供。本地运行需要 Windows x64 和兼容的 VC++ 运行时。

GitHub 预览版随附 Qt-6.10.3-sources.zip，包含上述模块及 qttools 未修改源码和各自的第三方声明。校验清单见 [qt-sources.sha256](qt-sources.sha256)。二进制使用 [Qt 官方 MSVC 2022 x64 动态包](qt-windows.json)，构建和替换后验证步骤见 [构建指南](README.md)。应用本身未另行指定开源许可证。
