import Foundation

struct RecentGameDirectories {
    enum Kind: String { case rom, save }
    var defaults: UserDefaults = .standard

    private func key(_ kind: Kind) -> String { "recentGameDirectory.\(kind.rawValue)" }

    func remember(file: URL, kind: Kind) {
        defaults.set(file.deletingLastPathComponent().standardizedFileURL.path, forKey: key(kind))
    }

    func directory(for kind: Kind) -> URL? {
        guard let path = defaults.string(forKey: key(kind)), path.hasPrefix("/") else { return nil }
        var candidate = URL(fileURLWithPath: path, isDirectory: true).standardizedFileURL
        while true {
            var isDirectory: ObjCBool = false
            if FileManager.default.fileExists(atPath: candidate.path, isDirectory: &isDirectory),
                isDirectory.boolValue
            {
                return candidate
            }
            let parent = candidate.deletingLastPathComponent()
            guard parent.path != candidate.path else { return nil }
            candidate = parent
        }
    }
}

struct GameTestPreference: Codable, Equatable {
    var rom: String
    var save: String?
    var scale: Int
}
struct GameTestPreferences {
    static var defaultURL: URL {
        FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent(
            "Library/Application Support/Retro Canvas/game-test-settings.json")
    }
    let url: URL
    let executable: URL?
    init(
        url: URL = Self.defaultURL,
        executable: URL? = SettingsBackend.executable
    ) {
        self.url = url
        self.executable = executable
    }
    func all() throws -> [String: GameTestPreference] {
        try JSONDecoder().decode([String: GameTestPreference].self, from: run(["read", url.path]))
    }
    func save(_ value: GameTestPreference, for game: String) throws {
        let data = try run(
            ["merge", url.path, game, value.rom, String(value.scale)]
                + (value.save.map { [$0] } ?? []))
        let result = try JSONDecoder().decode([String: GameTestPreference].self, from: data)
        guard result[game] == value else {
            throw SettingsError.invalid(L("message.invalid_game_test_settings"))
        }
        try FileManager.default.createDirectory(
            at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try data.write(to: url, options: .atomic)
    }

    private func run(_ arguments: [String]) throws -> Data {
        try SettingsBackend.run(executable, ["preferences"] + arguments)
    }
}
