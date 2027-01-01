# TimeLens

**Windows 11 x64** · [Download installer](https://github.com/weepwood/TimeLens/releases/download/cpp-m2.1-preview.1/TimeLens-Windows-x64-Setup.exe) · [Portable ZIP](https://github.com/weepwood/TimeLens/releases/download/cpp-m2.1-preview.1/TimeLens-Windows-x64-Portable.zip) · [Release notes and SHA-256](https://github.com/weepwood/TimeLens/releases/tag/cpp-m2.1-preview.1) · [Build](.github/workflows/qt-windows.yml)

Per-user install. Uninstall keeps local history. Unsigned preview, verify checksums before running.

**Windows C++ / Qt M2.1 preview** · [Build](cpp/README.md) · [Usage](cpp/M2.md) · [Validation](cpp/M2.1.md)

Starts paused and denies every app by default. Choose activity only or opt in to masked window snapshots with local OCR. Try the isolated demo first. The timeline supports keyword, date, hour and app filters, zoom, cross-page replay and deletion. Use only non-sensitive test material. Browser support and macOS are deferred.

![Synthetic Qt timeline](cpp/docs/day.png)

[简体中文](README.md) · [Packaging](cpp/PUBLISH.md) · [Security](SECURITY.md) · [Third-party components](cpp/THIRD_PARTY.md)

## Try it

1. Install the Windows English and Simplified Chinese OCR components for real captures. The preview installer is not an MSIX package. OCR support may vary.
2. Open **TimeLens Qt** from Start, or extract the portable archive and run **TimeLens.exe**. Choose **查看示例** to explore synthetic data.
3. Search for **山野**, select an hour and press Space for playback. Close from the tray before upgrading. The Go version has separate data and dependencies.

<details>
<summary>Go / Wails · Windows M2</summary>

The following guide and downloads refer to the separate Go implementation.

[简体中文](README.md) · [Windows preview](https://github.com/weepwood/TimeLens/releases/tag/v0.2.0-preview.1) · [Privacy and security](SECURITY.md)

TimeLens is a local Windows timeline for finding things you saw earlier. It tracks foreground intervals for apps you choose. With separate permission, it can save window snapshots and index their text using Windows OCR.

![TimeLens timeline with synthetic activity](docs/images/timeline.png)

## Try it with a sample document

1. Use Windows 11 x64 with WebView2, [.NET 9 Desktop Runtime x64](https://dotnet.microsoft.com/download/dotnet/9.0) and the English and Simplified Chinese Windows OCR components. The interface is in Chinese.
2. Download the unsigned Windows x64 preview ZIP from [Releases](https://github.com/weepwood/TimeLens/releases/tag/v0.2.0-preview.1). Verify the checksum, extract all files together and open **TimeLensDesktop.exe**.
3. Close sensitive Notepad documents. Click **编辑应用**, add Notepad, save, then click **开始记录**. This starts app timing only.
4. Use **选择截图应用** to allow snapshots for Notepad. Type a unique phrase in a disposable document, leave it in the foreground for about ten seconds, then change a line and wait again.
5. Return to TimeLens, pause and press **Ctrl+F**. Search for words from the document. Open a match and use the arrow keys to review adjacent results.

## Privacy and limitations

Permission applies to foreground windows sharing the chosen executable name. A window capture can include areas covered by other windows. The rectangular mask is relative to the window. Text filters can miss secrets. Keep sensitive applications out of the capture list.

Each launch starts paused. Pausing revokes snapshot permission. Closing the window during recording can leave the app running in the tray. History is stored in a local SQLCipher database with a key in Windows Credential Manager. Retention is 14 days. Deletion removes results from the app but cannot guarantee physical erasure or remove external backups.

This preview supports keyword search and keyframe playback. Browser capture, semantic search and a macOS desktop app are not available. The macOS code is an experimental probe.

## Build on Windows

Install Go 1.26 or newer, MinGW-w64 GCC, PowerShell 7, the .NET 9 SDK and the Windows 11 SDK. Run in the project root.

~~~powershell
$env:CC = 'gcc'
./scripts/windows.ps1
./build/TimeLensDesktop.exe
~~~

See the [development guide](docs/development.md), [architecture](docs/architecture.md) and [test notes](docs/M2-results.md) in Chinese. The screenshots use synthetic records.

The repository is publicly readable. No open-source license has been selected for the original project code. Third-party components retain their own licenses.

</details>
