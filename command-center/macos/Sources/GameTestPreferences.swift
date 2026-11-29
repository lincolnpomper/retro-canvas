import Foundation

struct GameTestPreference: Codable, Equatable {
    var rom: String
    var save: String?
    var scale: Int
    var isValid: Bool {
        rom.hasPrefix("/") && !rom.contains("\n") && !rom.contains("\r") && !rom.contains("\0") &&
        (save == nil || (save!.hasPrefix("/") && !save!.contains("\n") && !save!.contains("\r") && !save!.contains("\0"))) && (1...6).contains(scale)
    }
}
struct GameTestPreferences {
    static var defaultURL: URL { FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Application Support/Retro Canvas/game-test-settings.json") }
    let url: URL
    init(url: URL = Self.defaultURL) { self.url = url }
    func all() throws -> [String: GameTestPreference] {
        guard FileManager.default.fileExists(atPath: url.path) else { return [:] }
        let result = try JSONDecoder().decode([String: GameTestPreference].self, from: Data(contentsOf: url))
        guard result.values.allSatisfy(\.isValid) else { throw SettingsError.invalid(L("message.invalid_saved_game_test_settings")) }
        return result
    }
    func save(_ value: GameTestPreference, for game: String) throws {
        guard value.isValid, game.range(of: "^[a-z0-9]+(-[a-z0-9]+)*$", options: .regularExpression) != nil else { throw SettingsError.invalid(L("message.invalid_game_test_settings")) }
        var values = try all(); values[game] = value
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        let encoder = JSONEncoder(); encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        try encoder.encode(values).write(to: url, options: .atomic)
    }
}
