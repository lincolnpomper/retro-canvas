import Foundation

@main struct GameCatalogTests {
    @MainActor static func main() throws {
        let cli = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
        let workspace = FileManager.default.temporaryDirectory.appendingPathComponent(
            "rc-catalog-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: workspace) }
        func write(_ path: String, _ contents: String) throws {
            let file = workspace.appendingPathComponent(path)
            try FileManager.default.createDirectory(
                at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
            try Data(contents.utf8).write(to: file)
        }
        try write(
            "profile/index.json",
            #"{"version":1,"profiles":{"gba-example":"gba/example/layout.json"}}"#)
        try write(
            "profile/gba/example/profile.json", #"{"id":"gba-example","title":"Example Game"}"#)
        try write("profile/gba/example/layout.json", "{")
        try write("profile/gba/example/components.json", "{}")
        try write("profile/shared/font.png", "")

        let catalog = try GameCatalog.load(workspace: workspace, executable: cli)
        precondition(catalog.count == 1 && catalog[0].name == "Example Game")
        precondition(!catalog[0].workshopReady && catalog[0].liveAssetsReady)
        precondition(catalog[0].warnings.map(\.code) == ["sample_unavailable"])

        try write("workshop/sample-data/gba/gba-example.json", "{}")
        let refreshed = try GameCatalog.load(
            workspace: workspace, gameID: catalog[0].id, executable: cli)
        precondition(
            refreshed.count == 1 && refreshed[0].warnings.isEmpty && refreshed[0].workshopReady)
        precondition(refreshed[0].sample == "workshop/sample-data/gba/gba-example.json")
        try write("sample-data/gba/gba-example.json", "{}")
        let migrated = try GameCatalog.load(
            workspace: workspace, gameID: catalog[0].id, executable: cli)
        precondition(
            migrated[0].sample == "sample-data/gba/gba-example.json" && migrated[0].workshopReady)

        let game = refreshed[0]
        let other = Game(id: "gba-other", layout: "gba/other/layout.json")
        try write(
            "profile/index.json",
            #"{"version":1,"profiles":{"gba-example":"gba/example/layout.json","gba-other":"gba/other/layout.json"}}"#
        )
        let center = Center(initializeWorkspace: false)
        center.root = workspace
        center.games = [game, other]
        center.applySystemFilter()
        precondition(
            center.selected == nil, "Loading a game list must not automatically select a game")
        center.systemFilter = "GBA"
        center.applySystemFilter()
        precondition(
            center.selected == nil, "Filtering without a selection must keep the welcome screen")
        center.selected = game
        center.applySystemFilter()
        precondition(center.selected == game, "Filtering preserves a visible selection")
        center.systemFilter = "SNES"
        center.applySystemFilter()
        precondition(
            center.selected == nil, "Filtering out a selection must not select a different game")
        center.systemFilter = "All Systems"
        center.selected = game
        try FileManager.default.removeItem(
            at: workspace.appendingPathComponent("profile/gba/example/profile.json"))
        center.recheckRequirements(executable: cli)
        precondition(center.catalogWarnings(for: game).map(\.code) == ["missing_file"])
        center.selected = other
        center.recheckRequirements(executable: cli)
        precondition(
            center.checkedGame?.id == other.id && !center.catalogWarnings(for: game).isEmpty,
            "Switching games must not hide a previously detected warning")
        try write(
            "profile/gba/example/profile.json", #"{"id":"gba-example","title":"Example Game"}"#)
        center.selected = game
        center.recheckRequirements(executable: cli)
        center.selected = other
        center.recheckRequirements(executable: cli)
        precondition(
            center.catalogWarnings(for: game).isEmpty,
            "A successful recheck must clear the old warning")
        let oldSelection = Game(id: "gba-sample", layout: "", title: "Old")
        let updatedSelection = Game(id: "gba-sample", layout: "", title: "New")
        let additional = Game(id: "snes-another", layout: "", title: "Another")
        center.selected = oldSelection
        center.showCatalog([updatedSelection, additional], at: workspace)
        precondition(center.root == workspace && center.selected == updatedSelection)
        precondition(center.games.map(\.name) == ["Another", "New"])
        center.showCatalog([additional], at: workspace)
        precondition(center.selected == nil, "A removed selection must be cleared on refresh")
        print("PASS: catalog warnings persist across selection and clear after repair")
    }
}
