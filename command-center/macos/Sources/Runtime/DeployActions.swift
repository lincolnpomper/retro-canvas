import Foundation

struct ConsoleDeployPreference: Codable, Equatable {
    var rom: String
    var save: String
}

struct ConsoleDeployPreferences {
    static var defaultURL: URL {
        FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent(
            "Library/Application Support/Retro Canvas/console-deploy-settings.json")
    }
    var url: URL = Self.defaultURL

    private func all() throws -> [String: [String: ConsoleDeployPreference]] {
        guard FileManager.default.fileExists(atPath: url.path) else { return [:] }
        return try JSONDecoder().decode(
            [String: [String: ConsoleDeployPreference]].self, from: Data(contentsOf: url))
    }

    func preference(host: String, game: String) throws -> ConsoleDeployPreference? {
        try all()[host]?[game]
    }

    func save(_ value: ConsoleDeployPreference, host: String, game: String) throws {
        var entries = try all()
        entries[host, default: [:]][game] = value
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        let data = try encoder.encode(entries)
        try FileManager.default.createDirectory(
            at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try data.write(to: url, options: .atomic)
    }
}

extension Center {
    func openDeploySheet() {
        guard let selected else { return }
        selectedConsoleHost =
            settings.consoles.contains(where: { $0.host == settings.console_host })
            ? settings.console_host : (settings.consoles.first?.host ?? "")
        loadConsoleDeployPreference(game: selected.id)
        deploySheet = true
    }
    func loadConsoleDeployPreference(game: String) {
        remoteROM = ""
        remoteSave = ""
        deploySettingsError = ""
        do {
            if let saved = try consoleDeployPreferences.preference(
                host: selectedConsoleHost, game: game)
            {
                remoteROM = saved.rom
                remoteSave = saved.save
            }
        } catch { deploySettingsError = error.localizedDescription }
    }
    /// Development builds made with `build.sh --skip-console` omit the Linux console executables.
    var consoleBinariesBundled: Bool {
        guard let console = Bundle.main.resourceURL?.appendingPathComponent("console") else {
            return false
        }
        return ["retro-canvas", "retro-canvas-console-launcher", "retro-canvas-console-installer"]
            .allSatisfy {
                FileManager.default.isExecutableFile(
                    atPath: console.appendingPathComponent($0).path)
            }
    }
    func deploy() {
        guard consoleBinariesBundled, let selected, let root,
            let resources = Bundle.main.resourceURL,
            let device = settings.consoles.first(where: { $0.host == selectedConsoleHost }),
            !remoteROM.isEmpty
        else { return }
        do {
            try consoleDeployPreferences.save(
                ConsoleDeployPreference(rom: remoteROM, save: remoteSave),
                host: device.host, game: selected.id)
        } catch {
            deploySettingsError = error.localizedDescription
            return
        }
        let executable = resources.appendingPathComponent("bin/retro-canvas-cli").path
        let console = resources.appendingPathComponent("console")
        var args = [
            "--workspace", root.path, "console-deploy", "--host", device.host, "--device",
            device.model,
            "--game", selected.id, "--rom", remoteROM,
            "--renderer", console.appendingPathComponent("retro-canvas").path,
            "--launcher", console.appendingPathComponent("retro-canvas-console-launcher").path,
            "--installer", console.appendingPathComponent("retro-canvas-console-installer").path,
        ]
        if !remoteSave.isEmpty { args += ["--save", remoteSave] }
        deploySheet = false
        run(L("ui.deploy_to_console_2"), executable, args)
    }
}
