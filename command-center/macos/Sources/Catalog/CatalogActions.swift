import SwiftUI

@MainActor extension Center {
    var filteredGames: [Game] {
        systemFilter == "All Systems" ? games : games.filter { $0.system == systemFilter }
    }
    func applySystemFilter() {
        if let selected, filteredGames.contains(selected) { return }
        selected = nil
    }
    func catalogWarnings(for game: Game) -> [CatalogWarning] {
        catalogWarningsByGame[game.id] ?? game.warnings
    }

    func recheckRequirements(executable: URL? = SettingsBackend.executable) {
        checkedGame = nil
        catalogCheckError = nil
        checks = RuntimeChecks()
        guard let game = selected, !game.layout.isEmpty, let root,
            let resources = Bundle.main.resourceURL
        else { return }
        do {
            guard
                let current = try GameCatalog.load(
                    workspace: root, gameID: game.id, executable: executable
                ).first
            else {
                throw SettingsError.invalid(L("catalog.refresh_required"))
            }
            catalogWarningsByGame[game.id] = current.warnings
            guard current.layout == game.layout else {
                throw SettingsError.invalid(L("catalog.refresh_required"))
            }
            checkedGame = current
            checks = RuntimeChecks.evaluate(
                game: current, workspace: root, settings: settings, resources: resources,
                ssh: CommandAvailability.hasCommand("ssh"))
        } catch { catalogCheckError = error.localizedDescription }
    }
    var workshopReady: Bool { checkedGame?.workshopReady == true && checks.workshop.isEmpty }
    var liveReady: Bool { checkedGame?.liveAssetsReady == true && checks.live.isEmpty }
    func attention(for game: Game) -> GameAttention {
        GameAttention(
            game: game, warnings: catalogWarnings(for: game),
            missingFiles: checkedGame?.id == game.id
                ? checkedGame!.missingFiles : game.missingFiles, catalogError: catalogCheckError,
            checks: checks)
    }
    func load(_ url: URL) {
        do {
            showCatalog(try GameCatalog.load(workspace: url), at: url)
        } catch {
            status = L("errors.open_project", ["error": error.localizedDescription])
            showOutput = true
            output = status
        }
    }
    func showCatalog(_ entries: [Game], at url: URL) {
        catalogWarningsByGame.removeAll()
        root = url
        games = entries.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
        selected = games.first(where: { $0.id == selected?.id })
        applySystemFilter()
        recheckRequirements()
        status = L("status.project_loaded", ["count": String(entries.count)])
    }
}
