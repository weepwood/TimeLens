import AppKit
import ScreenCaptureKit
import Vision

// Compile with -parse-as-library. No PID or window ID is accepted from callers.
@main
struct Probe {
    @MainActor static func main() async {
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 640, height: 240),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.title = "M0"
        window.backgroundColor = .white
        window.isReleasedWhenClosed = false
        for (i, line) in ["TIMELENS 7429", "个人电脑时光机"].enumerated() {
            let label = NSTextField(labelWithString: line)
            label.font = .systemFont(ofSize: 48)
            label.textColor = .black
            label.frame = NSRect(x: 24, y: 138 - i * 90, width: 592, height: 76)
            window.contentView?.addSubview(label)
        }
        window.center()
        window.orderFrontRegardless()
        window.display()
        do {
            try await Task.sleep(nanoseconds: 700_000_000)
            let content = try await SCShareableContent.excludingDesktopWindows(true, onScreenWindowsOnly: true)
            guard let target = content.windows.first(where: {
                Int($0.windowID) == window.windowNumber &&
                $0.owningApplication?.processID == ProcessInfo.processInfo.processIdentifier
            }) else { print("capture=unavailable"); exit(1) }
            let filter = SCContentFilter(desktopIndependentWindow: target)
            let config = SCStreamConfiguration()
            config.width = Int(target.frame.width * 2)
            config.height = Int(target.frame.height * 2)
            config.showsCursor = false
            let image = try await SCScreenshotManager.captureImage(contentFilter: filter, configuration: config)
            print("capture=ok")
            let request = VNRecognizeTextRequest()
            request.recognitionLevel = .accurate
            request.recognitionLanguages = ["zh-Hans", "en-US"]
            try VNImageRequestHandler(cgImage: image, options: [:]).perform([request])
            let text = (request.results ?? []).compactMap { $0.topCandidates(1).first?.string }
                .joined().replacingOccurrences(of: " ", with: "").uppercased()
            let en = text.contains("TIMELENS"), zh = text.contains("时光机")
            print(en ? "en-US=ok" : "en-US=miss")
            print(zh ? "zh-Hans-CN=ok" : "zh-Hans-CN=miss")
            window.close()
            exit(en && zh ? 0 : 2)
        } catch {
            print("probe=failed code=\((error as NSError).code)")
            exit(1)
        }
    }
}
