import Foundation

struct RuntimeIssue: Identifiable, Equatable {
    let id: String
    let message: String
}

struct RuntimeChecks: Equatable {
    var workshop: [RuntimeIssue] = []
    var live: [RuntimeIssue] = []
    var validation: [RuntimeIssue] = []
    var captureMac: [RuntimeIssue] = []
    var captureConsole: [RuntimeIssue] = []

    // The game launcher currently recognizes these profiles by ROM hash.
    private static let supportedGames: Set<String> = [
        "gba-metroid-fusion", "gba-metroid-zero-mission", "gba-fire-emblem-sacred-stones",
        "snes-super-metroid", "snes-super-mario-world"
    ]

    static func evaluate(game: Game, workspace: URL, settings: AppSettings,
                         resources: URL, python: Bool, swift: Bool, ssh: Bool,
                         fileManager: FileManager = .default) -> RuntimeChecks {
        var checks = RuntimeChecks()
        func exists(_ url: URL) -> Bool { fileManager.fileExists(atPath: url.path) }
        func regularFile(_ url: URL) -> Bool { (try? url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true }
        func executable(_ url: URL) -> Bool { regularFile(url) && fileManager.isExecutableFile(atPath: url.path) }
        func issue(_ id: String, _ message: String) -> RuntimeIssue { RuntimeIssue(id: id, message: message) }
        let gameFolder = workspace.appendingPathComponent("profile/\(game.folder)")
        let layout = workspace.appendingPathComponent("profile/\(game.layout)")
        let sample = workspace.appendingPathComponent("workshop/sample-data/\(game.system.lowercased())/\(game.id).json")
        let binary = resources.appendingPathComponent("bin/retro-canvas")
        if !executable(binary) { checks.workshop.append(issue("workshop-binary", "Workshop is missing from the app. Reinstall the app.")) }
        if !exists(layout) { checks.workshop.append(issue("layout", "The game's layout is missing from the workspace.")) }
        if !exists(gameFolder.appendingPathComponent("components.json")) { checks.workshop.append(issue("catalog", "The game's component catalog is missing.")) }
        if !regularFile(workspace.appendingPathComponent("profile/shared/font.png")) { checks.workshop.append(issue("font", "The shared panel font is missing from the workspace.")) }
        if !exists(sample) { checks.workshop.append(issue("sample", "The game's Workshop sample data is missing.")) }

        if !python {
            let missing = issue("python", "Python 3 is required for validation, game testing, and capture.")
            checks.validation.append(missing); checks.live.append(missing)
            checks.captureMac.append(missing); checks.captureConsole.append(missing)
        }
        if !exists(workspace.appendingPathComponent("scripts/validate-layouts.sh")) || !exists(workspace.appendingPathComponent("scripts/internal/validate_layouts.py")) {
            checks.validation.append(issue("validator", "The layout validation scripts are missing from the workspace."))
        }
        let validator = workspace.appendingPathComponent("scripts/validate-layouts.sh")
        if let script = try? String(contentsOf: validator, encoding: .utf8), script.contains("internal/settings.py"), !exists(workspace.appendingPathComponent("scripts/internal/settings.py")) {
            checks.validation.append(issue("workspace-settings-helper", "The workspace's settings helper is missing; update the workspace scripts."))
        }
        if !exists(layout) { checks.validation.append(issue("layout", "The game's layout is missing from the workspace.")) }
        if !exists(layout) { checks.live.append(issue("layout", "The game's layout is missing from the workspace.")) }
        if !exists(gameFolder.appendingPathComponent("components.json")) { checks.live.append(issue("catalog", "The game's component catalog is missing.")) }
        if !regularFile(workspace.appendingPathComponent("profile/shared/font.png")) { checks.live.append(issue("font", "The shared panel font is missing from the workspace.")) }
        if !supportedGames.contains(game.id) {
            checks.live.append(issue("live-profile", "Live testing is not available for this game yet."))
        } else {
            let profile = gameFolder.appendingPathComponent("profile.json")
            let object = (try? Data(contentsOf: profile)).flatMap { try? JSONSerialization.jsonObject(with: $0) } as? [String: Any]
            let interpreter = object?["interpreter"] as? String
            if object?["id"] as? String != game.id || interpreter == nil || interpreter != URL(fileURLWithPath: interpreter ?? "").lastPathComponent || !exists(gameFolder.appendingPathComponent(interpreter ?? "")) {
                checks.live.append(issue("profile", "The game's live profile or interpreter is missing or invalid."))
            }
            let core = game.system == "SNES" ? "snes9x" : "mgba"
            if !regularFile(URL(fileURLWithPath: settings.retroarch_cores).appendingPathComponent("\(core)_libretro.dylib")) {
                checks.live.append(issue("core", "The \(core) RetroArch core is missing. Install it or choose the cores folder in Settings."))
            }
        }
        if !executable(URL(fileURLWithPath: settings.retroarch)) {
            let missing = issue("retroarch", "RetroArch was not found. Install it or choose its executable in Settings.")
            checks.live.append(missing); checks.captureMac.append(missing)
        }
        if !executable(binary) { checks.live.append(issue("live-binary", "Retro Canvas is missing from the app. Reinstall the app.")); checks.captureMac.append(issue("capture-binary", "Retro Canvas is missing from the app. Reinstall the app.")) }
        if !exists(resources.appendingPathComponent("Workspace/scripts/run-game-macos.sh")) { checks.live.append(issue("launcher", "The game launcher is missing from the app. Reinstall the app.")) }
        if !exists(resources.appendingPathComponent("Workspace/scripts/internal/settings.py")) {
            let missing = issue("settings-helper", "The app's settings helper is missing. Reinstall the app.")
            checks.live.append(missing); checks.captureMac.append(missing); checks.captureConsole.append(missing)
        }
        if !swift { checks.captureMac.append(issue("swift", "Mac capture requires the Swift command-line tools.")) }
        if !exists(workspace.appendingPathComponent("scripts/internal/screenshot-logical-size.swift")) { checks.captureMac.append(issue("capture-helper", "The Mac capture helper is missing from the workspace.")) }
        if !exists(resources.appendingPathComponent("Workspace/scripts/screenshot-retroarch-and-canvas-macos.sh")) { checks.captureMac.append(issue("capture-mac-script", "The Mac capture script is missing from the app. Reinstall the app.")) }
        if !ssh { checks.captureConsole.append(issue("ssh", "Console capture requires the SSH command.")) }
        if !exists(resources.appendingPathComponent("Workspace/scripts/screenshot-rgdsplus.sh")) { checks.captureConsole.append(issue("capture-console-script", "The console capture script is missing from the app. Reinstall the app.")) }
        return checks
    }
}

enum CommandAvailability {
    // The system's python3 and swift are developer-tool shims: don't invoke them
    // when no toolchain is selected, because macOS may offer to install one.
    static func hasCommand(_ name: String) -> Bool {
        let fm = FileManager.default
        let inherited = ProcessInfo.processInfo.environment["PATH"] ?? ""
        let path = "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:" + inherited
        for dir in path.split(separator: ":") {
            let candidate = URL(fileURLWithPath: String(dir)).appendingPathComponent(name).path
            guard fm.isExecutableFile(atPath: candidate) else { continue }
            if candidate == "/usr/bin/python3" || candidate == "/usr/bin/swift" {
                let process = Process(); process.executableURL = URL(fileURLWithPath: "/usr/bin/xcode-select")
                process.arguments = ["-p"]; process.standardError = FileHandle.nullDevice
                let output = Pipe(); process.standardOutput = output
                do {
                    try process.run(); process.waitUntilExit()
                    guard process.terminationStatus == 0,
                          let directory = String(data: output.fileHandleForReading.readDataToEndOfFile(), encoding: .utf8)?.trimmingCharacters(in: .whitespacesAndNewlines),
                          fm.isExecutableFile(atPath: URL(fileURLWithPath: directory).appendingPathComponent("usr/bin/\(name)").path) else { continue }
                } catch { continue }
            }
            return true
        }
        return false
    }
}
