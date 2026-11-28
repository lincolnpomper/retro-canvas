import Foundation

@main struct RuntimeChecksTests {
    static func main() throws {
        let fm = FileManager.default
        let tmp = fm.temporaryDirectory.appendingPathComponent("retro-requirements-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: tmp) }
        let workspace = tmp.appendingPathComponent("workspace")
        let resources = tmp.appendingPathComponent("resources")
        let cores = tmp.appendingPathComponent("cores")
        func file(_ root: URL, _ path: String, _ contents: String = "", executable: Bool = false) throws {
            let url = root.appendingPathComponent(path)
            try fm.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
            try contents.write(to: url, atomically: true, encoding: .utf8)
            if executable { try fm.setAttributes([.posixPermissions: 0o755], ofItemAtPath: url.path) }
        }
        let game = Game(id: "snes-super-metroid", layout: "snes/super-metroid/layout.json")
        try file(workspace, "profile/snes/super-metroid/layout.json", "{}")
        try file(workspace, "profile/shared/font.png")
        try file(workspace, "profile/snes/super-metroid/components.json", "{}")
        try file(workspace, "profile/snes/super-metroid/profile.json", #"{"id":"snes-super-metroid","interpreter":"super-metroid.lua"}"#)
        try file(workspace, "profile/snes/super-metroid/super-metroid.lua")
        try file(workspace, "workshop/sample-data/snes/snes-super-metroid.json", "{}")
        try file(workspace, "scripts/validate-layouts.sh")
        try file(workspace, "scripts/internal/validate_layouts.py")
        try file(workspace, "scripts/internal/screenshot-logical-size.swift")
        try file(resources, "bin/retro-canvas", executable: true)
        try file(resources, "Workspace/scripts/internal/settings.py")
        try file(resources, "Workspace/scripts/run-game-macos.sh")
        try file(resources, "Workspace/scripts/screenshot-retroarch-and-canvas-macos.sh")
        try file(resources, "Workspace/scripts/screenshot-rgdsplus.sh")
        try file(cores, "snes9x_libretro.dylib")
        try file(tmp, "RetroArch", executable: true)
        var settings = AppSettings.defaults
        settings.retroarch = tmp.appendingPathComponent("RetroArch").path
        settings.retroarch_cores = cores.path
        func evaluate(_ game: Game = game, python: Bool = true, swift: Bool = true, ssh: Bool = true) -> RuntimeChecks {
            RuntimeChecks.evaluate(game: game, workspace: workspace, settings: settings, resources: resources, python: python, swift: swift, ssh: ssh)
        }
        let ready = evaluate()
        precondition(ready.workshop.isEmpty && ready.live.isEmpty && ready.validation.isEmpty && ready.captureMac.isEmpty && ready.captureConsole.isEmpty)
        try fm.removeItem(at: cores.appendingPathComponent("snes9x_libretro.dylib"))
        let missingCore = evaluate()
        precondition(missingCore.live.contains { $0.id == "core" } && missingCore.workshop.isEmpty && missingCore.validation.isEmpty)
        try file(cores, "snes9x_libretro.dylib")
        settings.retroarch = tmp.appendingPathComponent("missing").path
        let missingRetroArch = evaluate()
        precondition(missingRetroArch.live.contains { $0.id == "retroarch" } && missingRetroArch.captureMac.contains { $0.id == "retroarch" })
        precondition(missingRetroArch.captureConsole.isEmpty && missingRetroArch.workshop.isEmpty)
        settings.retroarch = tmp.path // Directories must not count as executable applications.
        precondition(evaluate().live.contains { $0.id == "retroarch" })
        settings.retroarch = tmp.appendingPathComponent("RetroArch").path
        let missingPython = evaluate(python: false)
        precondition(missingPython.live.contains { $0.id == "python" } && missingPython.validation.contains { $0.id == "python" })
        precondition(missingPython.workshop.isEmpty && !missingPython.captureMac.isEmpty && !missingPython.captureConsole.isEmpty)
        let missingSwift = evaluate(swift: false)
        precondition(missingSwift.captureMac.contains { $0.id == "swift" } && missingSwift.captureConsole.isEmpty && missingSwift.live.isEmpty)
        let yoshi = Game(id: "snes-yoshis-island", layout: game.layout)
        precondition(evaluate(yoshi).live.contains { $0.id == "live-profile" })
        try fm.removeItem(at: workspace.appendingPathComponent("profile/snes/super-metroid/layout.json"))
        precondition(evaluate().workshop.contains { $0.id == "layout" } && evaluate().validation.contains { $0.id == "layout" })
        print("PASS: game-specific prerequisites, independent actions, missing paths, Python and simulated-only games")
    }
}
