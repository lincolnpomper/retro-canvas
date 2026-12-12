import Foundation

@main struct GameTestPreferencesTests {
    @MainActor static func waitForCheck(_ center: Center) async throws {
        for _ in 0..<100 {
            if !center.romChecking { return }
            try await Task.sleep(nanoseconds: 20_000_000)
        }
        fatalError("ROM check timed out")
    }
    @MainActor static func main() async throws {
        let cli = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(
            "retro-game-settings-\(UUID().uuidString)")
        try FileManager.default.createDirectory(
            at: root.appendingPathComponent("profile/gba/demo"), withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: root) }
        let suite = "retro-recent-directories-\(UUID().uuidString)"
        let defaults = UserDefaults(suiteName: suite)!
        defer { defaults.removePersistentDomain(forName: suite) }
        let directories = RecentGameDirectories(defaults: defaults)
        let romDirectory = root.appendingPathComponent("roms/snes")
        let saveDirectory = root.appendingPathComponent("saves/snes")
        try FileManager.default.createDirectory(at: romDirectory, withIntermediateDirectories: true)
        try FileManager.default.createDirectory(
            at: saveDirectory, withIntermediateDirectories: true)
        precondition(
            directories.directory(for: .rom) == nil && directories.directory(for: .save) == nil)
        directories.remember(file: romDirectory.appendingPathComponent("game.sfc"), kind: .rom)
        directories.remember(file: saveDirectory.appendingPathComponent("game.srm"), kind: .save)
        let reopenedDirectories = RecentGameDirectories(defaults: UserDefaults(suiteName: suite)!)
        precondition(reopenedDirectories.directory(for: .rom)?.path == romDirectory.path)
        precondition(reopenedDirectories.directory(for: .save)?.path == saveDirectory.path)
        try FileManager.default.removeItem(at: romDirectory)
        precondition(
            reopenedDirectories.directory(for: .rom)?.path
                == romDirectory.deletingLastPathComponent().path)
        try FileManager.default.removeItem(at: romDirectory.deletingLastPathComponent())
        precondition(reopenedDirectories.directory(for: .rom)?.path == root.path)
        precondition(reopenedDirectories.directory(for: .save)?.path == saveDirectory.path)
        let rom = root.appendingPathComponent("ROM test.gba")
        let save = root.appendingPathComponent("test save.srm")
        try Data("abc".utf8).write(to: rom)
        try Data("save".utf8).write(to: save)
        try #"{"id":"gba-demo","sha1":"a9993e364706816aba3e25717850c26c9cd0d89d"}"#.write(
            to: root.appendingPathComponent("profile/gba/demo/profile.json"), atomically: true,
            encoding: .utf8)
        try Data(
            #"{"version":1,"default":"gba/demo/layout.json","profiles":{"gba-demo":"gba/demo/layout.json"}}"#
                .utf8
        )
        .write(to: root.appendingPathComponent("profile/index.json"))
        try Data("{}".utf8).write(to: root.appendingPathComponent("profile/gba/demo/layout.json"))
        let store = GameTestPreferences(
            url: root.appendingPathComponent("settings/game-test-settings.json"), executable: cli)
        let center = Center(initializeWorkspace: false)
        center.root = root
        center.testPreferences = store
        let game = Game(id: "gba-demo", layout: "gba/demo/layout.json")
        let deployStore = ConsoleDeployPreferences(
            url: root.appendingPathComponent("settings/console-deploy-settings.json"))
        let mario = ConsoleDeployPreference(rom: "/roms/mario.sfc", save: "/saves/mario.srm")
        let emblem = ConsoleDeployPreference(rom: "/roms/emblem.gba", save: "")
        try deployStore.save(mario, host: "console-a", game: "snes-mario")
        try deployStore.save(emblem, host: "console-a", game: game.id)
        try deployStore.save(emblem, host: "console-b", game: "snes-mario")
        let deployCenter = Center(initializeWorkspace: false)
        deployCenter.consoleDeployPreferences = deployStore
        deployCenter.settings.consoles = [
            ConsoleDevice(name: "A", host: "console-a", model: "rg-ds-plus"),
            ConsoleDevice(name: "B", host: "console-b", model: "rg-ds"),
        ]
        deployCenter.settings.console_host = "console-a"
        deployCenter.selected = game
        deployCenter.openDeploySheet()
        precondition(deployCenter.remoteROM == emblem.rom && deployCenter.remoteSave.isEmpty)
        deployCenter.selected = Game(id: "snes-mario", layout: "snes/mario/layout.json")
        deployCenter.openDeploySheet()
        precondition(deployCenter.remoteROM == mario.rom && deployCenter.remoteSave == mario.save)
        deployCenter.settings.console_host = "console-b"
        deployCenter.openDeploySheet()
        precondition(deployCenter.remoteROM == emblem.rom && deployCenter.remoteSave.isEmpty)
        deployCenter.selected = Game(id: "snes-new", layout: "snes/new/layout.json")
        deployCenter.openDeploySheet()
        precondition(deployCenter.remoteROM.isEmpty && deployCenter.remoteSave.isEmpty)
        try Data("invalid".utf8).write(to: deployStore.url)
        deployCenter.openDeploySheet()
        precondition(!deployCenter.deploySettingsError.isEmpty && deployCenter.remoteROM.isEmpty)
        do {
            try deployStore.save(mario, host: "console-a", game: game.id)
            preconditionFailure("invalid deploy settings overwritten")
        } catch {}
        let invalidDeploySettings = try String(contentsOf: deployStore.url, encoding: .utf8)
        precondition(invalidDeploySettings == "invalid")
        center.selected = game
        center.rom = rom
        center.save = save
        center.testScale = 4
        center.gameSheet = true
        let arguments = [
            "--workspace", root.path, "game", "mac", rom.path, "--expected", game.id,
            "--game-scale", "4", "--events-json",
        ]
        precondition(
            center.gameSessionArguments(game: game, rom: rom, workspace: root) == arguments + [
                "--save", save.path,
            ], "Game session arguments changed")
        center.save = nil
        precondition(
            center.gameSessionArguments(game: game, rom: rom, workspace: root) == arguments,
            "Game session without save has incorrect arguments")
        center.save = save
        center.confirmGameSettings()
        try await waitForCheck(center)
        let stored = try store.all()[game.id]
        precondition(
            !center.gameSheet && !center.running
                && stored == GameTestPreference(rom: rom.path, save: save.path, scale: 4),
            "OK must save without starting a game")
        let reopened = Center(initializeWorkspace: false)
        reopened.root = root
        reopened.testPreferences = store
        reopened.selected = game
        reopened.loadGameTestPreference()
        precondition(
            reopened.savedTestPreference == stored && reopened.rom == rom && reopened.save == save
                && reopened.testScale == 4, "settings were not restored")
        reopened.selected = Game(id: "snes-other", layout: "snes/other/layout.json")
        reopened.loadGameTestPreference()
        precondition(
            reopened.savedTestPreference == nil && reopened.rom == nil,
            "settings leaked between games")
        reopened.selected = game
        reopened.loadGameTestPreference()
        try FileManager.default.removeItem(at: save)
        reopened.playGame()
        try await waitForCheck(reopened)
        precondition(
            reopened.gameSheet && !reopened.running && reopened.gameSettingsError.contains("save"),
            "missing save was silently ignored")
        try Data("save".utf8).write(to: save)
        reopened.gameSheet = false
        reopened.loadGameTestPreference()
        try Data("changed".utf8).write(to: rom)
        reopened.playGame()
        try await waitForCheck(reopened)
        precondition(
            reopened.gameSheet && !reopened.romValid && !reopened.running
                && reopened.romStatus.contains("SHA-1"), "changed ROM was not rejected")
        try FileManager.default.removeItem(at: rom)
        reopened.loadGameTestPreference()
        precondition(
            reopened.savedTestPreference == nil && reopened.rom == nil,
            "missing ROM must restore the initial state")
        try store.save(GameTestPreference(rom: rom.path, save: nil, scale: 2), for: "snes-other")
        let entries = try store.all()
        precondition(
            entries[game.id] == stored && entries["snes-other"]?.scale == 2,
            "updating a game must preserve other entries")
        for invalid in ["invalid json", #"{"Invalid ID":{"rom":"/test.gba","scale":2}}"#] {
            try Data(invalid.utf8).write(to: store.url)
            do {
                _ = try store.all()
                preconditionFailure("invalid settings were read")
            } catch {}
            do {
                try store.save(GameTestPreference(rom: rom.path, save: nil, scale: 2), for: game.id)
                preconditionFailure("invalid settings were overwritten")
            } catch {}
            let contents = try String(contentsOf: store.url, encoding: .utf8)
            precondition(contents == invalid, "invalid settings changed unexpectedly")
        }
        try FileManager.default.removeItem(at: store.url)
        let empty = try store.all()
        precondition(empty.isEmpty, "deleted settings must restore initial state")
        print(
            "PASS: game settings persistence, OK without play, per-game isolation and ROM revalidation"
        )
    }
}
