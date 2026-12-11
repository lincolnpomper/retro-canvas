import AppKit

struct CaptureResult: Identifiable {
    let id = UUID()
    let top: URL
    let bottom: URL

    static func fromOutput(_ output: String, directory: String) -> CaptureResult? {
        let folder = URL(fileURLWithPath: directory, isDirectory: true).standardizedFileURL
        var top: URL?
        var bottom: URL?
        for line in output.components(separatedBy: .newlines) {
            guard let data = line.data(using: .utf8),
                let object = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any],
                object["version"] as? Int == 1, object["event"] as? String == "capture_complete",
                let topPath = object["top"] as? String,
                let bottomPath = object["bottom"] as? String,
                topPath.hasPrefix("/"), bottomPath.hasPrefix("/")
            else { continue }
            let topURL = URL(fileURLWithPath: topPath).standardizedFileURL
            let bottomURL = URL(fileURLWithPath: bottomPath).standardizedFileURL
            guard topURL.deletingLastPathComponent() == folder,
                bottomURL.deletingLastPathComponent() == folder,
                topURL.lastPathComponent.hasPrefix("screenshot-"),
                bottomURL.lastPathComponent.hasPrefix("screenshot-"),
                topURL.lastPathComponent.hasSuffix("-top.png"),
                bottomURL.lastPathComponent.hasSuffix("-bottom.png")
            else { continue }
            top = topURL
            bottom = bottomURL
        }
        guard let top, let bottom,
            top.lastPathComponent.dropLast("-top.png".count)
                == bottom.lastPathComponent.dropLast("-bottom.png".count),
            NSImage(contentsOf: top) != nil, NSImage(contentsOf: bottom) != nil
        else { return nil }
        return CaptureResult(top: top, bottom: bottom)
    }
}

extension Center {
    func captureMacArguments() -> [String] {
        var args = ["--workspace", root?.path ?? "", "capture", "mac", "--json"]
        if gameRunning, let gameSessionPath { args += ["--session", gameSessionPath] }
        return args
    }
    func captureMac() {
        guard canCaptureMac else { return }
        guard
            let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli")
                .path
        else { return }
        let args = captureMacArguments()
        captureSheet = false
        run(L("message.capture_mac_screens"), executable, args, kind: .capture)
    }
}
