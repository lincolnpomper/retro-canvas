import Foundation

@main struct RuntimeChecksTests {
    static func main() throws {
        let fm = FileManager.default
        let tmp = fm.temporaryDirectory.appendingPathComponent(
            "retro-requirements-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: tmp) }
        let workspace = tmp.appendingPathComponent("workspace")
        let resources = tmp.appendingPathComponent("resources")
        let cores = tmp.appendingPathComponent("cores")
        func file(_ root: URL, _ path: String, _ contents: String = "", executable: Bool = false)
            throws
        {
            let url = root.appendingPathComponent(path)
            try fm.createDirectory(
                at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
            try contents.write(to: url, atomically: true, encoding: .utf8)
            if executable {
                try fm.setAttributes([.posixPermissions: 0o755], ofItemAtPath: url.path)
            }
        }
        let game = Game(id: "snes-super-metroid", layout: "snes/super-metroid/layout.json")
        try file(workspace, "profile/snes/super-metroid/layout.json", "{}")
        try file(workspace, "profile/shared/font.png")
        try file(workspace, "profile/snes/super-metroid/components.json", "{}")
        try file(
            workspace, "profile/snes/super-metroid/profile.json",
            #"{"id":"snes-super-metroid","interpreter":"interpreter.lua","capabilities":{"macos":{"game_test":true}}}"#
        )
        try file(workspace, "profile/snes/super-metroid/interpreter.lua")
        try file(workspace, "workshop/sample-data/snes/snes-super-metroid.json", "{}")
        try file(resources, "bin/retro-canvas", executable: true)
        try file(resources, "bin/retro-canvas-cli", executable: true)
        try file(resources, "bin/screenshot-logical-size", executable: true)
        precondition(!DevelopmentCheckout.containsBuildTools(at: workspace))
        try file(workspace, "CMakeLists.txt")
        try file(workspace, "scripts/build-macos.sh")
        try file(workspace, "scripts/build-rocknix-local.sh")
        precondition(
            !DevelopmentCheckout.containsBuildTools(at: workspace),
            "Old workspace files are not a checkout")
        try file(workspace, ".git")
        precondition(
            DevelopmentCheckout.containsBuildTools(at: workspace),
            "Checkout build tools were not recognized")
        try file(cores, "snes9x_libretro.dylib")
        try file(tmp, "RetroArch", executable: true)
        var settings = AppSettings.defaults
        settings.retroarch = tmp.appendingPathComponent("RetroArch").path
        settings.retroarch_cores = cores.path
        func evaluate(_ game: Game = game, ssh: Bool = true) -> RuntimeChecks {
            RuntimeChecks.evaluate(
                game: game, workspace: workspace, settings: settings, resources: resources, ssh: ssh
            )
        }
        let ready = evaluate()
        precondition(
            ready.workshop.isEmpty && ready.live.isEmpty && ready.validation.isEmpty
                && ready.captureMac.isEmpty && ready.captureConsole.isEmpty)
        precondition(!ready.workshopOnly)
        func attention(
            _ checks: RuntimeChecks, warnings: [CatalogWarning] = [], error: String? = nil
        ) -> GameAttention {
            GameAttention(
                game: game, warnings: warnings,
                missingFiles: warnings.filter { $0.code == "missing_file" }.map(\.path),
                catalogError: error, checks: checks)
        }
        precondition(attention(ready).items.isEmpty)
        let profilePath = "profile/snes/super-metroid/profile.json"
        let profile = workspace.appendingPathComponent(profilePath)
        let profileData = try Data(contentsOf: profile)
        try fm.removeItem(at: profile)
        let profileWarning = CatalogWarning(code: "missing_file", path: profilePath)
        let missingProfile = attention(evaluate(), warnings: [profileWarning])
        precondition(
            missingProfile.items == [
                .init(message: "Missing file(s):\n\(profilePath)"),
                .init(message: "Live testing is not available for this game."),
            ] && !missingProfile.showsSettings)
        try profileData.write(to: profile)
        let catalogError = L("catalog.refresh_required")
        precondition(
            attention(RuntimeChecks(), error: catalogError).items == [.init(message: catalogError)])
        try fm.removeItem(at: cores.appendingPathComponent("snes9x_libretro.dylib"))
        let missingCore = evaluate()
        precondition(
            missingCore.live.contains { $0.id == "core" } && missingCore.workshop.isEmpty
                && missingCore.validation.isEmpty)
        precondition(
            !missingCore.workshopOnly, "A missing core does not make the game Workshop-only")
        try file(cores, "snes9x_libretro.dylib")
        settings.retroarch = tmp.appendingPathComponent("missing").path
        let missingRetroArch = evaluate()
        precondition(
            missingRetroArch.live.contains { $0.id == "retroarch" }
                && missingRetroArch.captureMac.contains { $0.id == "retroarch" })
        precondition(missingRetroArch.captureConsole.isEmpty && missingRetroArch.workshop.isEmpty)
        let retroArchAttention = attention(missingRetroArch)
        precondition(retroArchAttention.showsSettings && retroArchAttention.items.count == 1)
        settings.retroarch = tmp.path  // Directories must not count as executable applications.
        precondition(evaluate().live.contains { $0.id == "retroarch" })
        settings.retroarch = tmp.appendingPathComponent("RetroArch").path
        let missingSSH = evaluate(ssh: false)
        precondition(
            missingSSH.captureConsole.contains { $0.id == "ssh" } && missingSSH.workshop.isEmpty
                && missingSSH.live.isEmpty)
        try fm.removeItem(at: resources.appendingPathComponent("bin/screenshot-logical-size"))
        precondition(evaluate().captureMac.contains { $0.id == "capture-helper" })
        try file(resources, "bin/screenshot-logical-size", executable: true)
        let yoshi = Game(id: "snes-yoshis-island", layout: "snes/yoshis-island/layout.json")
        try file(
            workspace, "profile/snes/yoshis-island/profile.json",
            #"{"id":"snes-yoshis-island","capabilities":{"macos":{"game_test":false}}}"#)
        precondition(evaluate(yoshi).live.contains { $0.id == "live-profile" })
        precondition(evaluate(yoshi).workshopOnly)
        let newGame = Game(id: "snes-new-game", layout: "snes/new-game/layout.json")
        try file(
            workspace, "profile/snes/new-game/profile.json",
            #"{"id":"snes-new-game","interpreter":"new.lua","capabilities":{"macos":{"game_test":true}}}"#
        )
        try file(workspace, "profile/snes/new-game/new.lua")
        precondition(
            !evaluate(newGame).workshopOnly,
            "Game capabilities must not require a hard-coded game ID")
        let oldGame = Game(id: "snes-old", layout: "snes/old/layout.json")
        try file(
            workspace, "profile/snes/old/profile.json",
            #"{"id":"snes-old","sha1":"abc","interpreter":"old.lua"}"#)
        try file(
            resources, "Workspace/profile/snes/old/profile.json",
            #"{"id":"snes-old","sha1":"abc","interpreter":"old.lua","capabilities":{"macos":{"game_test":true}}}"#
        )
        precondition(
            evaluate(oldGame).workshopOnly
                && evaluate(oldGame).live.contains { $0.id == "outdated-profile" },
            "Older profiles must be updated explicitly")
        try file(
            workspace, "profile/snes/old/profile.json",
            #"{"id":"snes-old","sha1":"different","interpreter":"old.lua"}"#)
        precondition(
            evaluate(oldGame).workshopOnly, "Different identities must not inherit capabilities")
        try file(
            workspace, "profile/snes/old/profile.json",
            #"{"id":"snes-old","sha1":"abc","interpreter":"old.lua","capabilities":{"macos":{"game_test":false}}}"#
        )
        precondition(
            evaluate(oldGame).workshopOnly, "Explicit false must override bundled capability")
        let layoutPath = "profile/snes/super-metroid/layout.json"
        try fm.removeItem(at: workspace.appendingPathComponent(layoutPath))
        let missingLayout = evaluate()
        precondition(
            missingLayout.workshop.contains { $0.id == "layout" }
                && missingLayout.validation.contains { $0.id == "layout" })
        let layoutWarning = CatalogWarning(code: "missing_file", path: layoutPath)
        precondition(
            attention(missingLayout, warnings: [layoutWarning]).items.contains(
                .init(message: "Missing file(s):\n\(layoutPath)")))
        let both = attention(missingLayout, warnings: [layoutWarning, profileWarning])
        precondition(
            both.items.filter { $0.message.hasPrefix("Missing file(s):") } == [
                .init(message: "Missing file(s):\n\(layoutPath)\n\(profilePath)")
            ])
        precondition(
            !attention(missingLayout, warnings: [layoutWarning]).items.contains { item in
                missingLayout.workshop.contains { $0.id == "layout" && $0.message == item.message }
            })
        print(
            "PASS: game-specific prerequisites, independent actions, missing paths, SSH and simulated-only games"
        )
    }
}
