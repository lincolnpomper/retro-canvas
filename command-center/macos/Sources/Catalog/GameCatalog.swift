import Foundation

struct CatalogWarning: Decodable, Hashable {
    let code: String
    let path: String
    var message: String { L("catalog.\(code)", ["path": path]) }
}

struct GameCatalog: Decodable {
    struct Entry: Decodable {
        let id: String
        let title: String
        let system: String
        let initials: String?
        let layout: String?
        let sample: String?
        let warnings: [CatalogWarning]
        let missing_files: [String]
        let workshopReady: Bool
        let liveAssetsReady: Bool
        enum CodingKeys: String, CodingKey {
            case id, title, system, initials, layout, sample, warnings, missing_files
            case workshopReady = "workshop_ready"
            case liveAssetsReady = "live_assets_ready"
        }
    }
    let version: Int
    let games: [Entry]

    static func load(
        workspace: URL, gameID: String? = nil,
        executable: URL? = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli")
    ) throws -> [Game] {
        guard let executable else { throw SettingsError.invalid(L("catalog.unavailable")) }
        let process = Process()
        process.executableURL = executable
        process.arguments =
            ["--workspace", workspace.path, "catalog", "--json"]
            + (gameID.map { ["--game", $0] } ?? [])
        let output = Pipe()
        process.standardOutput = output
        process.standardError = output
        try process.run()
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        guard process.terminationReason == .exit, process.terminationStatus == 0 else {
            let detail = String(decoding: data, as: UTF8.self).trimmingCharacters(
                in: .whitespacesAndNewlines)
            throw SettingsError.invalid(detail.isEmpty ? L("catalog.unavailable") : detail)
        }
        let catalog = try JSONDecoder().decode(Self.self, from: data)
        guard catalog.version == 1 else { throw SettingsError.invalid(L("catalog.unavailable")) }
        return catalog.games.map {
            Game(
                id: $0.id, layout: $0.layout ?? "", initials: $0.initials, title: $0.title,
                catalogSystem: $0.system,
                warnings: $0.warnings, missingFiles: $0.missing_files,
                workshopReady: $0.workshopReady, liveAssetsReady: $0.liveAssetsReady,
                sample: $0.sample)
        }
    }
}

struct Game: Identifiable, Hashable {
    let id: String
    let layout: String
    let initials: String
    private let title: String?
    private let catalogSystem: String?
    let warnings: [CatalogWarning]
    let missingFiles: [String]
    let workshopReady: Bool
    let liveAssetsReady: Bool
    let sample: String?
    init(
        id: String, layout: String, initials: String? = nil, title: String? = nil,
        catalogSystem: String? = nil,
        warnings: [CatalogWarning] = [], missingFiles: [String] = [], workshopReady: Bool = true,
        liveAssetsReady: Bool = true, sample: String? = nil
    ) {
        self.id = id
        self.layout = layout
        self.title = title
        self.catalogSystem = catalogSystem
        self.warnings = warnings
        self.missingFiles = missingFiles
        self.workshopReady = workshopReady
        self.liveAssetsReady = liveAssetsReady
        self.sample = sample
        let derived = id.split(separator: "-").dropFirst().prefix(2).compactMap(\.first).map(
            String.init
        ).joined().uppercased()
        self.initials = initials ?? (derived.isEmpty ? "RC" : derived)
    }
    var name: String {
        if let title { return title }
        return id.split(separator: "-").dropFirst().map { part in
            switch part.lowercased() {
            case "snes": return "SNES"
            case "gba": return "GBA"
            default: return part.capitalized
            }
        }.joined(separator: " ")
    }
    var system: String {
        catalogSystem
            ?? (id.hasPrefix("snes-")
                ? "SNES"
                : id.hasPrefix("gba-")
                    ? "GBA" : String(id.split(separator: "-").first ?? "GAME").uppercased())
    }
    var folder: String { (layout as NSString).deletingLastPathComponent }
}
