import Foundation

struct ConsoleDevice: Codable, Equatable {
    var name: String
    var host: String
    var model: String
}

struct AppSettings: Codable, Equatable {
    var workspace: String
    var test_sessions: String
    var screenshots: String
    var console_host: String
    var consoles: [ConsoleDevice]
    var retroarch: String
    var retroarch_cores: String

    static var defaults: AppSettings {
        let home = FileManager.default.homeDirectoryForCurrentUser
        let base = home.appendingPathComponent("Documents/Retro-Canvas")
        return AppSettings(
            workspace: base.path,
            test_sessions: base.appendingPathComponent("testing").path,
            screenshots: base.appendingPathComponent("screenshots").path,
            console_host: "rgdsplus.local",
            consoles: [
                ConsoleDevice(name: "RG DS Plus", host: "rgdsplus.local", model: "rg-ds-plus")
            ],
            retroarch: "/Applications/RetroArch.app/Contents/MacOS/RetroArch",
            retroarch_cores: home.appendingPathComponent(
                "Library/Application Support/RetroArch/cores"
            ).path)
    }
    static var fileURL: URL {
        FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent(
            "Library/Application Support/Retro Canvas/settings.json")
    }
    static func read(from url: URL = fileURL, executable: URL? = SettingsBackend.executable) throws
        -> AppSettings
    {
        let data = try SettingsBackend.run(
            executable,
            [
                "settings-file", "read", url.path,
                FileManager.default.homeDirectoryForCurrentUser.path,
            ])
        return try JSONDecoder().decode(Self.self, from: data)
    }
    func validate() throws {
        _ = try merged(at: Self.fileURL, executable: SettingsBackend.executable)
    }

    private func merged(at url: URL, executable: URL?) throws -> Data {
        let changes = String(decoding: try JSONEncoder().encode(self), as: UTF8.self)
        let data = try SettingsBackend.run(
            executable, ["settings-file", "merge", url.path, changes])
        guard try JSONDecoder().decode(Self.self, from: data) == self else {
            throw SettingsError.invalid(L("settings.invalid_report"))
        }
        return data
    }
    func save(to url: URL = Self.fileURL, executable: URL? = SettingsBackend.executable) throws {
        let data = try merged(at: url, executable: executable)
        try FileManager.default.createDirectory(
            at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try data.write(to: url, options: .atomic)
    }
}

enum SettingsBackend {
    static var executable: URL? {
        Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli")
    }

    static func run(_ executable: URL?, _ arguments: [String]) throws -> Data {
        guard let executable else { throw CocoaError(.fileNoSuchFile) }
        let process = Process()
        process.executableURL = executable
        process.arguments = arguments
        let output = Pipe()
        process.standardOutput = output
        process.standardError = output
        try process.run()
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        guard process.terminationReason == .exit, process.terminationStatus == 0 else {
            let detail = String(decoding: data, as: UTF8.self).trimmingCharacters(
                in: .whitespacesAndNewlines)
            throw SettingsError.invalid(detail.isEmpty ? L("settings.invalid_report") : detail)
        }
        return data
    }
}

enum SettingsError: LocalizedError {
    case invalid(String)
    var errorDescription: String? {
        if case .invalid(let message) = self { return message }
        return nil
    }
}
