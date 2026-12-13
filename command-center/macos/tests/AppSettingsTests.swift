import Foundation

@main struct AppSettingsTests {
    static func main() throws {
        let cli = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
        let directory = FileManager.default.temporaryDirectory.appendingPathComponent(
            "retro-settings-tests-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: directory) }
        let url = directory.appendingPathComponent("settings.json")
        let defaults = try AppSettings.read(from: url, executable: cli)
        let directDefaults = try AppSettings.defaults(executable: cli)
        precondition(defaults == directDefaults)
        precondition(defaults.consoles.isEmpty && defaults.console_host.isEmpty)
        precondition(
            defaults.workspace
                == FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent(
                    "Documents/Retro-Canvas"
                ).path)
        var settings = defaults
        settings.workspace = "/tmp/Workspace With Spaces e Acentos \u{00E9}"
        settings.screenshots = "/tmp/Captures With Spaces"
        settings.console_host = "user@console.local"
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        try Data(#"{"future_key":{"enabled":true}}"#.utf8).write(to: url)
        try settings.save(to: url, executable: cli)
        let restored = try AppSettings.read(from: url, executable: cli)
        precondition(restored == settings)
        let saved = try JSONSerialization.jsonObject(with: Data(contentsOf: url)) as? [String: Any]
        precondition((saved?["future_key"] as? [String: Bool])?["enabled"] == true)
        var invalid = settings
        invalid.console_host = "-bad"
        do {
            try invalid.save(to: url, executable: cli)
            fatalError("invalid host accepted")
        } catch SettingsError.invalid {}
        let retained = try AppSettings.read(from: url, executable: cli)
        precondition(retained == settings)
        for invalid in ["{bad", #"{"workspace":"relative"}"#] {
            let original = Data(invalid.utf8)
            try original.write(to: url)
            do {
                _ = try AppSettings.read(from: url, executable: cli)
                fatalError("invalid settings accepted")
            } catch SettingsError.invalid {}
            do {
                try settings.save(to: url, executable: cli)
                fatalError("invalid settings replaced")
            } catch SettingsError.invalid {}
            let unchanged = try Data(contentsOf: url)
            precondition(unchanged == original)
        }
        print("PASS: defaults, round trip, unknown fields and invalid settings preservation")
    }
}
