import Foundation

@main struct AppSettingsTests {
    static func main() throws {
        let directory = FileManager.default.temporaryDirectory.appendingPathComponent("retro-settings-tests-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: directory) }
        let url = directory.appendingPathComponent("settings.json")
        let defaults = try AppSettings.read(from: url)
        precondition(defaults == AppSettings.defaults)
        precondition(defaults.workspace == FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Documents/Retro-Canvas").path)
        var settings = defaults
        settings.workspace = "/tmp/Workspace With Spaces"
        settings.screenshots = "/tmp/Captures With Spaces"
        settings.console_host = "user@console.local"
        try settings.save(to: url)
        let restored = try AppSettings.read(from: url)
        precondition(restored == settings)
        var invalid = settings; invalid.console_host = "-bad"
        do { try invalid.save(to: url); fatalError("invalid host accepted") } catch SettingsError.invalid { }
        let retained = try AppSettings.read(from: url)
        precondition(retained == settings)
        try Data("{bad".utf8).write(to: url)
        do { _ = try AppSettings.read(from: url); fatalError("invalid JSON accepted") } catch { }
        print("PASS: default settings, roundtrip, invalid host and invalid JSON")
    }
}
