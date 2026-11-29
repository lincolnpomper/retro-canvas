import Foundation

struct AppSettings: Codable, Equatable {
    var workspace: String
    var layout_projects: String
    var test_sessions: String
    var screenshots: String
    var console_host: String
    var retroarch: String
    var retroarch_cores: String

    static var defaults: AppSettings {
        let home = FileManager.default.homeDirectoryForCurrentUser
        let base = home.appendingPathComponent("Documents/Retro-Canvas")
        return AppSettings(workspace: base.path,
                           layout_projects: base.appendingPathComponent("layout-projects").path,
                           test_sessions: base.appendingPathComponent("testing").path,
                           screenshots: base.appendingPathComponent("screenshots").path,
                           console_host: "rgdsplus.local", retroarch: "/Applications/RetroArch.app/Contents/MacOS/RetroArch",
                           retroarch_cores: home.appendingPathComponent("Library/Application Support/RetroArch/cores").path)
    }
    static var fileURL: URL { FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Application Support/Retro Canvas/settings.json") }
    static func read(from url: URL = fileURL) throws -> AppSettings {
        guard FileManager.default.fileExists(atPath: url.path) else { return defaults }
        let object = try JSONSerialization.jsonObject(with: Data(contentsOf: url))
        guard let values = object as? [String: Any] else { throw SettingsError.invalid(L("message.settings_must_be_a_json_object")) }
        var result = defaults
        for key in ["workspace", "layout_projects", "test_sessions", "screenshots", "console_host", "retroarch", "retroarch_cores"] {
            guard let raw = values[key] else { continue }
            guard let value = raw as? String else { throw SettingsError.invalid(L("settings.invalid_key", ["key": key])) }
            switch key {
            case "workspace": result.workspace = value
            case "layout_projects": result.layout_projects = value
            case "test_sessions": result.test_sessions = value
            case "screenshots": result.screenshots = value
            case "console_host": result.console_host = value
            case "retroarch": result.retroarch = value
            case "retroarch_cores": result.retroarch_cores = value
            default: break
            }
        }
        try result.validate()
        return result
    }
    func validate() throws {
        let paths = [workspace, layout_projects, test_sessions, screenshots, retroarch, retroarch_cores]
        guard paths.allSatisfy({ $0.hasPrefix("/") && !$0.contains("\n") && !$0.contains("\r") && !$0.contains("\0") }) else { throw SettingsError.invalid(L("message.paths_must_be_absolute_and_cannot_contain_line_breaks")) }
        guard !console_host.hasPrefix("-"), console_host.range(of: "^[A-Za-z0-9_@.:-]+$", options: .regularExpression) != nil else { throw SettingsError.invalid(L("message.enter_a_valid_console_host")) }
    }
    func save(to url: URL = Self.fileURL) throws {
        try validate()
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        let encoder = JSONEncoder(); encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        try encoder.encode(self).write(to: url, options: .atomic)
    }
}

enum SettingsError: LocalizedError {
    case invalid(String)
    var errorDescription: String? { if case let .invalid(message) = self { return message }; return nil }
}
