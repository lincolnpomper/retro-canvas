import SwiftUI
import AppKit

private let retroAccent = Color(nsColor: NSColor(name: nil) { appearance in
    let dark = appearance.bestMatch(from: [.darkAqua, .aqua]) == .darkAqua
    return dark
        ? NSColor(red: 0.74, green: 0.68, blue: 0.93, alpha: 1)
        : NSColor(red: 0.34, green: 0.27, blue: 0.56, alpha: 1)
})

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
            case workshopReady = "workshop_ready", liveAssetsReady = "live_assets_ready"
        }
    }
    let version: Int
    let games: [Entry]

    static func load(workspace: URL, gameID: String? = nil,
                     executable: URL? = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli")) throws -> [Game] {
        guard let executable else { throw SettingsError.invalid(L("catalog.unavailable")) }
        let process = Process()
        process.executableURL = executable
        process.arguments = ["--workspace", workspace.path, "catalog", "--json"] + (gameID.map { ["--game", $0] } ?? [])
        let output = Pipe()
        process.standardOutput = output
        process.standardError = output
        try process.run()
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        guard process.terminationReason == .exit, process.terminationStatus == 0 else {
            let detail = String(decoding: data, as: UTF8.self).trimmingCharacters(in: .whitespacesAndNewlines)
            throw SettingsError.invalid(detail.isEmpty ? L("catalog.unavailable") : detail)
        }
        let catalog = try JSONDecoder().decode(Self.self, from: data)
        guard catalog.version == 1 else { throw SettingsError.invalid(L("catalog.unavailable")) }
        return catalog.games.map {
            Game(id: $0.id, layout: $0.layout ?? "", initials: $0.initials, title: $0.title, catalogSystem: $0.system,
                 warnings: $0.warnings, missingFiles: $0.missing_files, workshopReady: $0.workshopReady, liveAssetsReady: $0.liveAssetsReady, sample: $0.sample)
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
    init(id: String, layout: String, initials: String? = nil, title: String? = nil, catalogSystem: String? = nil,
         warnings: [CatalogWarning] = [], missingFiles: [String] = [], workshopReady: Bool = true, liveAssetsReady: Bool = true, sample: String? = nil) {
        self.id = id
        self.layout = layout
        self.title = title
        self.catalogSystem = catalogSystem
        self.warnings = warnings
        self.missingFiles = missingFiles
        self.workshopReady = workshopReady
        self.liveAssetsReady = liveAssetsReady
        self.sample = sample
        let derived = id.split(separator: "-").dropFirst().prefix(2).compactMap(\.first).map(String.init).joined().uppercased()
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
    var system: String { catalogSystem ?? (id.hasPrefix("snes-") ? "SNES" : id.hasPrefix("gba-") ? "GBA" : String(id.split(separator: "-").first ?? "GAME").uppercased()) }
    var folder: String { (layout as NSString).deletingLastPathComponent }
}

struct CaptureResult: Identifiable {
    let id = UUID()
    let top: URL
    let bottom: URL

    static func fromOutput(_ output: String, directory: String) -> CaptureResult? {
        let folder = URL(fileURLWithPath: directory, isDirectory: true).standardizedFileURL
        var top: URL?, bottom: URL?
        for line in output.components(separatedBy: .newlines) {
            guard let data = line.data(using: .utf8), let object = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any],
                  object["version"] as? Int == 1, object["event"] as? String == "capture_complete",
                  let topPath = object["top"] as? String, let bottomPath = object["bottom"] as? String,
                  topPath.hasPrefix("/"), bottomPath.hasPrefix("/") else { continue }
            let topURL = URL(fileURLWithPath: topPath).standardizedFileURL
            let bottomURL = URL(fileURLWithPath: bottomPath).standardizedFileURL
            guard topURL.deletingLastPathComponent() == folder, bottomURL.deletingLastPathComponent() == folder,
                  topURL.lastPathComponent.hasPrefix("screenshot-"), bottomURL.lastPathComponent.hasPrefix("screenshot-"),
                  topURL.lastPathComponent.hasSuffix("-top.png"), bottomURL.lastPathComponent.hasSuffix("-bottom.png") else { continue }
            top = topURL; bottom = bottomURL
        }
        guard let top, let bottom,
              top.lastPathComponent.dropLast("-top.png".count) == bottom.lastPathComponent.dropLast("-bottom.png".count),
              NSImage(contentsOf: top) != nil, NSImage(contentsOf: bottom) != nil else { return nil }
        return CaptureResult(top: top, bottom: bottom)
    }
}

private final class ProcessOutputBuffer: @unchecked Sendable {
    private let lock = NSLock()
    private var data = Data()
    func append(_ value: Data) { lock.lock(); data.append(value); lock.unlock() }
    func text() -> String { lock.lock(); defer { lock.unlock() }; return String(decoding: data, as: UTF8.self) }
}

@MainActor final class Center: ObservableObject {
    @Published var root: URL?
    @Published var games: [Game] = []
    @Published var selected: Game?
    @Published var systemFilter = "All Systems"
    var filteredGames: [Game] {
        systemFilter == "All Systems" ? games : games.filter { $0.system == systemFilter }
    }
    func applySystemFilter() {
        if let selected, filteredGames.contains(selected) { return }
        selected = nil
    }
    @Published var output = ""
    @Published var status = L("message.choose_your_retro_canvas_project_folder_to_begin")
    @Published var running = false
    @Published var gameRunning = false
    @Published var captureRunning = false
    @Published var workshopRunning = false
    @Published var workshopGameName: String?
    @Published var workshopAlreadyOpen = false
    @Published var gameSessionPath: String?
    var busy: Bool { running || captureRunning }
    var canCapture: Bool { !captureRunning && (!running || (gameRunning && gameSessionPath != nil)) }
    var canCaptureMac: Bool { canCapture && gameRunning && gameSessionPath != nil && checks.captureMac.isEmpty }
    @Published var showOutput = false
    @Published var gameSheet = false
    @Published var deploySheet = false
    @Published var captureSheet = false
    @Published var captureResult: CaptureResult?
    @Published var sessionsGame: Game?
    @Published var filesGame: Game?
    @Published var settings = AppSettings.defaults
    @Published var editingSettings = AppSettings.defaults
    @Published var settingsSheet = false
    @Published var settingsError = ""
    @Published var checks = RuntimeChecks()
    @Published private(set) var checkedGame: Game?
    @Published private(set) var catalogCheckError: String?
    @Published private var catalogWarningsByGame: [String: [CatalogWarning]] = [:]
    @Published var rom: URL?
    @Published var romStatus = ""
    @Published var romValid = false
    @Published var romChecking = false
    private var romCheckID = UUID()
    @Published var save: URL?
    @Published var scale = 2
    @Published var testScale = 2
    @Published var savedTestPreference: GameTestPreference?
    @Published var gameSettingsError = ""
    var testPreferences = GameTestPreferences()
    @Published var remoteROM = ""
    @Published var remoteSave = ""
    private var active: Process?
    private var activeCapture: Process?
    private var activeWorkshop: Process?
    private var gameOutputBuffer = Data()
    private func displayLine(_ line: String) -> String {
        guard let data = line.data(using: .utf8), let event = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any], event["version"] as? Int == 1,
              let type = event["event"] as? String else { return line }
        if type == "session_started", let path = event["path"] as? String, path.hasPrefix("/") {
            gameSessionPath = path; return L("events.session_started", ["path": path])
        }
        if type == "capture_complete", let top = event["top"] as? String, let bottom = event["bottom"] as? String {
            return L("events.capture_complete", ["top": top, "bottom": bottom])
        }
        if type == "error", let detail = event["detail"] as? String { return L("events.error", ["detail": detail]) }
        return line
    }
    private func appendGameOutput(_ data: Data, finish: Bool = false) {
        gameOutputBuffer.append(data)
        while let end = gameOutputBuffer.firstIndex(of: 10) {
            let line = String(decoding: gameOutputBuffer[..<end], as: UTF8.self)
            gameOutputBuffer.removeSubrange(...end); output += displayLine(line) + "\n"
        }
        if finish && !gameOutputBuffer.isEmpty { output += displayLine(String(decoding: gameOutputBuffer, as: UTF8.self)); gameOutputBuffer.removeAll() }
    }
    func catalogWarnings(for game: Game) -> [CatalogWarning] {
        catalogWarningsByGame[game.id] ?? game.warnings
    }

    func recheckRequirements(executable: URL? = SettingsBackend.executable) {
        checkedGame = nil; catalogCheckError = nil; checks = RuntimeChecks()
        guard let game = selected, !game.layout.isEmpty, let root, let resources = Bundle.main.resourceURL else { return }
        do {
            guard let current = try GameCatalog.load(workspace: root, gameID: game.id, executable: executable).first else {
                throw SettingsError.invalid(L("catalog.refresh_required"))
            }
            catalogWarningsByGame[game.id] = current.warnings
            guard current.layout == game.layout else { throw SettingsError.invalid(L("catalog.refresh_required")) }
            checkedGame = current
            checks = RuntimeChecks.evaluate(game: current, workspace: root, settings: settings, resources: resources,
                                            ssh: CommandAvailability.hasCommand("ssh"))
        } catch { catalogCheckError = error.localizedDescription }
    }
    var workshopReady: Bool { checkedGame?.workshopReady == true && checks.workshop.isEmpty }
    var liveReady: Bool { checkedGame?.liveAssetsReady == true && checks.live.isEmpty }
    func attention(for game: Game) -> GameAttention {
        GameAttention(game: game, warnings: catalogWarnings(for: game), missingFiles: checkedGame?.id == game.id ? checkedGame!.missingFiles : game.missingFiles, catalogError: catalogCheckError, checks: checks)
    }
    private var shouldPrepareWorkspace = true
    init(initializeWorkspace: Bool = true) {
        shouldPrepareWorkspace = initializeWorkspace
        guard initializeWorkspace else { return }
        do { settings = try AppSettings.read() }
        catch { status = L("errors.read_settings", ["error": error.localizedDescription]); output = status; showOutput = true; shouldPrepareWorkspace = false }
    }
    func prepareInitialWorkspace() {
        guard shouldPrepareWorkspace else { return }
        shouldPrepareWorkspace = false
        editingSettings = settings
        activateWorkspace()
    }
    private func workspaceManager() throws -> WorkspaceManager {
        guard let resources = Bundle.main.resourceURL else { throw SettingsError.invalid(L("error.app_resources_missing")) }
        let template = resources.appendingPathComponent("workspace-template.zip")
        let content = try String(contentsOf: resources.appendingPathComponent("WorkspaceContentID.txt"), encoding: .utf8).trimmingCharacters(in: .whitespacesAndNewlines)
        guard !content.isEmpty else { throw SettingsError.invalid(L("error.workspace_identifier_missing")) }
        return WorkspaceManager(template: template, content: content)
    }
    private func setWideMessage(_ text: String, on alert: NSAlert) {
        let width: CGFloat = 460
        let font = NSFont.systemFont(ofSize: NSFont.systemFontSize)
        let height = ceil((text as NSString).boundingRect(
            with: NSSize(width: width, height: .greatestFiniteMagnitude),
            options: [.usesLineFragmentOrigin, .usesFontLeading],
            attributes: [.font: font]
        ).height)
        let label = NSTextField(wrappingLabelWithString: text)
        label.font = font
        label.frame = NSRect(x: 0, y: 0, width: width, height: height + 4)
        alert.accessoryView = label
    }
    private func activateWorkspace() {
        do {
            try editingSettings.validate()
            if workshopRunning && editingSettings.workspace != settings.workspace {
                throw SettingsError.invalid(L("error.close_workshop"))
            }
            let url = URL(fileURLWithPath: editingSettings.workspace, isDirectory: true)
            let manager = try workspaceManager()
            switch try manager.state(at: url) {
            case .empty:
                try manager.install(at: url)
            case .unrecognized:
                let alert = NSAlert(); alert.alertStyle = .warning
                alert.messageText = L("message.this_folder_already_contains_files")
                setWideMessage(L("workspace.unrecognized", ["path": url.path]), on: alert)
                alert.addButton(withTitle: L("message.use_this_folder")); alert.addButton(withTitle: L("message.choose_another")); alert.addButton(withTitle: L("ui.cancel"))
                let response = alert.runModal()
                if response == .alertSecondButtonReturn { settingsSheet = false; chooseProject(); return }
                guard response == .alertFirstButtonReturn else { return }
                try manager.install(at: url)
            case .updateAvailable:
                if !manager.updateDismissed(at: url) {
                    if confirmWorkspaceUpdate(url) {
                        guard !workshopRunning && !busy && !gameRunning else { throw SettingsError.invalid(L("error.close_running_tools")) }
                        try manager.install(at: url)
                    } else { try manager.dismissUpdate(at: url) }
                }
            case .current: break
            }
            let entries = try GameCatalog.load(workspace: url)
            try editingSettings.save(); settings = editingSettings; settingsSheet = false; showCatalog(entries, at: url)
        } catch {
            settingsError = error.localizedDescription
            status = L("errors.prepare_workspace", ["error": error.localizedDescription])
            output = status; showOutput = true
        }
    }
    private func confirmWorkspaceUpdate(_ url: URL) -> Bool {
        let alert = NSAlert(); alert.alertStyle = .informational
        alert.messageText = L("message.workspace_update_available")
        setWideMessage(L("workspace.update_prompt", ["path": url.path]), on: alert)
        alert.addButton(withTitle: L("message.update_workspace")); alert.addButton(withTitle: L("message.later"))
        return alert.runModal() == .alertFirstButtonReturn
    }
    func updateWorkspace() {
        do {
            guard let root else { throw SettingsError.invalid(L("workspace.no_active")) }
            guard !workshopRunning && !busy && !gameRunning else { throw SettingsError.invalid(L("error.close_running_tools")) }
            let manager = try workspaceManager()
            guard case .updateAvailable = try manager.state(at: root) else {
                let alert = NSAlert(); alert.messageText = L("workspace.no_update"); alert.runModal(); return
            }
            guard confirmWorkspaceUpdate(root) else { try manager.dismissUpdate(at: root); return }
            try manager.install(at: root)
            showCatalog(try GameCatalog.load(workspace: root), at: root)
            settingsError = ""
            let alert = NSAlert(); alert.messageText = L("workspace.update_complete"); alert.runModal()
        } catch { settingsError = error.localizedDescription; status = error.localizedDescription; output = status; showOutput = true }
    }
    func chooseProject() {
        let panel = NSOpenPanel(); panel.canChooseDirectories = true; panel.canChooseFiles = false
        panel.message = L("ui.choose_workspace_folder")
        if panel.runModal() == .OK, let url = panel.url {
            editingSettings = settings; editingSettings.workspace = url.path; saveSettings()
        }
    }
    func showSettings() { editingSettings = settings; settingsError = ""; settingsSheet = true }
    func pickSetting(_ key: WritableKeyPath<AppSettings, String>, file: Bool = false) {
        let panel = NSOpenPanel(); panel.canChooseDirectories = !file; panel.canChooseFiles = file
        if panel.runModal() == .OK, let url = panel.url {
            let executable = file && url.pathExtension.lowercased() == "app" ? Bundle(url: url)?.executableURL : nil
            editingSettings[keyPath: key] = (executable ?? url).path
        }
    }
    func saveSettings() {
        activateWorkspace()
    }
    func load(_ url: URL) {
        do {
            showCatalog(try GameCatalog.load(workspace: url), at: url)
        } catch { status = L("errors.open_project", ["error": error.localizedDescription]); showOutput = true; output = status }
    }
    private func showCatalog(_ entries: [Game], at url: URL) {
        catalogWarningsByGame.removeAll()
        root = url
        games = entries.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
        selected = games.first(where: { $0.id == selected?.id })
        applySystemFilter()
        recheckRequirements()
        status = L("status.project_loaded", ["count": String(entries.count)])
    }
    func chooseFile(_ title: String, intoSave: Bool = false) {
        let panel = NSOpenPanel(); panel.message = title; panel.canChooseFiles = true; panel.canChooseDirectories = false
        let directories = RecentGameDirectories()
        let kind: RecentGameDirectories.Kind = intoSave ? .save : .rom
        panel.directoryURL = directories.directory(for: kind)
        if panel.runModal() == .OK, let url = panel.url {
            directories.remember(file: url, kind: kind)
            gameSettingsError = ""; if intoSave { save = url } else { rom = url; verifyROM() }
        }
    }
    private func regularFile(_ url: URL) -> Bool {
        (try? url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true && FileManager.default.isReadableFile(atPath: url.path)
    }
    func loadGameTestPreference() {
        romCheckID = UUID(); romChecking = false; romValid = false; romStatus = ""; gameSettingsError = ""
        rom = nil; save = nil; testScale = 2; savedTestPreference = nil
        guard let game = selected else { return }
        do {
            guard let preference = try testPreferences.all()[game.id], regularFile(URL(fileURLWithPath: preference.rom)) else { return }
            savedTestPreference = preference; rom = URL(fileURLWithPath: preference.rom)
            save = preference.save.map { URL(fileURLWithPath: $0) }; testScale = preference.scale
        } catch { gameSettingsError = L("errors.read_game_settings", ["error": error.localizedDescription]) }
    }
    func openGameSettings() {
        loadGameTestPreference()
        gameSheet = true
        if rom != nil { verifyROM() }
    }
    func verifyROM(thenSave: Bool = false, thenPlay: Bool = false) {
        let checkID = UUID(); romCheckID = checkID; romValid = false
        guard let rom, let game = selected, let root else { romChecking = false; romStatus = ""; return }
        let executable = testPreferences.executable
        romChecking = true; romStatus = L("message.checking_rom_hash")
        Task {
            let result = await Task.detached(priority: .userInitiated) { () -> Result<Bool, Error> in
                Result { try ROMValidation.matches(rom, workspace: root, gameID: game.id, cli: executable) }
            }.value
            guard romCheckID == checkID, self.rom == rom, selected == game else { return }
            romChecking = false
            switch result {
            case .success(true):
                romValid = true; romStatus = L("rom.verified", ["game": game.name])
                if thenSave && gameSheet { self.saveGameSettings(game: game, rom: rom) }
                if thenPlay { self.launchVerifiedGame(game: game, rom: rom) }
            case .success(false):
                romStatus = L("rom.mismatch", ["game": game.name])
                if thenPlay { gameSheet = true }
            case .failure(let error):
                romStatus = L("rom.verify_error", ["error": error.localizedDescription])
                if thenPlay { gameSheet = true }
            }
        }
    }
    func reveal(_ path: String) {
        guard let root else { return }
        let url = root.appendingPathComponent(path)
        if FileManager.default.fileExists(atPath: url.path) { NSWorkspace.shared.activateFileViewerSelecting([url]) }
        else { status = L("errors.file_not_found", ["path": url.path]) }
    }
    func openFile(_ path: String) {
        guard let root else { return }
        let url = root.appendingPathComponent(path)
        if !NSWorkspace.shared.open(url) { status = L("errors.open_file", ["name": url.lastPathComponent]) }
    }
    enum TaskKind { case regular, game, capture, workshop }
    func run(_ title: String, _ executable: String = "/bin/bash", _ arguments: [String], kind: TaskKind = .regular) {
        guard let root else { return }
        if kind == .capture { guard canCapture else { return } }
        else if kind == .workshop { guard !workshopRunning && !busy else { return } }
        else { guard !busy else { return } }
        let process = Process(); process.executableURL = URL(fileURLWithPath: executable)
        var resolvedArguments = arguments
        let bundledScripts = ["scripts/workshop.sh", "scripts/run-game-macos.sh", "scripts/screenshot-retroarch-and-canvas-macos.sh", "scripts/screenshot-rgdsplus.sh"]
        if let first = arguments.first, bundledScripts.contains(first), let resources = Bundle.main.resourceURL { resolvedArguments[0] = resources.appendingPathComponent("Scripts/\(URL(fileURLWithPath: first).lastPathComponent)").path }
        process.arguments = resolvedArguments; process.currentDirectoryURL = root
        var env = ProcessInfo.processInfo.environment
        env["PATH"] = "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:" + (env["PATH"] ?? "")
        process.environment = env
        let pipe = Pipe(); process.standardOutput = pipe; process.standardError = pipe
        let processOutput = ProcessOutputBuffer()
        let screenshotsDirectory = settings.screenshots
        if busy || workshopRunning { output += "\n\(title)\n\n" } else { output = "\(title)\n\n" }
        status = L("status.running", ["title": title]); showOutput = true
        if kind == .capture { captureRunning = true; activeCapture = process }
        else if kind == .workshop { workshopRunning = true; activeWorkshop = process }
        else { running = true; gameRunning = kind == .game; gameSessionPath = nil; gameOutputBuffer = Data(); active = process }
        pipe.fileHandleForReading.readabilityHandler = { [weak self] handle in
            let data = handle.availableData
            guard !data.isEmpty else { return }
            if kind == .capture { processOutput.append(data) }
            Task { @MainActor in
                guard let self else { return }
                if kind == .game {
                    self.appendGameOutput(data)
                } else if kind != .capture { self.output += String(decoding: data, as: UTF8.self) }
            }
        }
        process.terminationHandler = { [weak self] process in
            pipe.fileHandleForReading.readabilityHandler = nil
            let rest = pipe.fileHandleForReading.readDataToEndOfFile()
            if kind == .capture { processOutput.append(rest) }
            let capturedOutput = processOutput.text()
            Task { @MainActor in
                guard let self else { return }
                if kind == .game { self.appendGameOutput(rest, finish: true) }
                else if kind == .capture { self.output += capturedOutput.components(separatedBy: "\n").map { self.displayLine($0) }.joined(separator: "\n") }
                else if let text = String(data: rest, encoding: .utf8) { self.output += text }
                if kind == .capture {
                    self.captureRunning = false; self.activeCapture = nil
                    if process.terminationStatus == 0 { self.captureResult = CaptureResult.fromOutput(capturedOutput, directory: screenshotsDirectory) }
                }
                else if kind == .workshop { self.workshopRunning = false; self.activeWorkshop = nil; self.workshopGameName = nil }
                else { self.running = false; self.gameRunning = false; self.gameSessionPath = nil; self.active = nil }
                self.status = process.terminationStatus == 0 ? L("status.finished", ["title": title]) : L("status.failed", ["title": title, "code": String(process.terminationStatus)])
                self.output += "\n\(self.status)\n"
            }
        }
        do { try process.run() } catch {
            pipe.fileHandleForReading.readabilityHandler = nil
            if kind == .capture { activeCapture = nil; captureRunning = false }
            else if kind == .workshop { activeWorkshop = nil; workshopRunning = false; workshopGameName = nil }
            else { active = nil; running = false; gameRunning = false; gameSessionPath = nil }
            status = L("errors.start_process", ["title": title, "error": error.localizedDescription]); output += status
        }
    }
    func workshopArguments(for game: Game) -> [String] {
        ["--workspace", root?.path ?? "", "workshop", game.id, "--scale", String(scale)]
    }
    func openWorkshop(for game: Game) {
        if workshopRunning { workshopAlreadyOpen = true; return }
        recheckRequirements()
        guard !busy, workshopReady else { return }
        guard let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli").path,
              FileManager.default.isExecutableFile(atPath: executable) else {
            status = L("message.the_bundled_workshop_executable_is_unavailable_reinstall_the")
            output = status; showOutput = true; return
        }
        let args = workshopArguments(for: game)
        workshopGameName = game.name
        run(L("message.workshop"), executable, args, kind: .workshop)
    }
    func confirmGameSettings() { gameSettingsError = ""; verifyROM(thenSave: true) }
    private func saveGameSettings(game: Game, rom: URL) {
        if let save, !regularFile(save) { gameSettingsError = L("message.the_selected_save_is_missing_or_unreadable_choose_another_sa"); return }
        let preference = GameTestPreference(rom: rom.path, save: save?.path, scale: testScale)
        do { try testPreferences.save(preference, for: game.id); savedTestPreference = preference; gameSheet = false }
        catch { gameSettingsError = L("errors.save_game_settings", ["error": error.localizedDescription]) }
    }
    func playGame() {
        loadGameTestPreference()
        guard let rom, regularFile(rom), savedTestPreference != nil else { gameSheet = true; return }
        if let save, !regularFile(save) { gameSettingsError = L("message.the_saved_test_save_is_missing_or_unreadable_choose_another_"); gameSheet = true; verifyROM(); return }
        verifyROM(thenPlay: true)
    }
    private func launchVerifiedGame(game: Game, rom: URL) {
        recheckRequirements()
        guard liveReady, !busy, selected == game else { return }
        if let save, !regularFile(save) { gameSettingsError = L("message.the_selected_save_is_missing_or_unreadable_choose_another_sa"); gameSheet = true; return }
        guard let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli").path, let root else { return }
        var args = ["--workspace", root.path, "game", "mac", rom.path, "--expected", game.id, "--game-scale", String(testScale), "--events-json"]
        if let save { args += ["--save", save.path] }
        gameSheet = false; run(L("message.game_session"), executable, args, kind: .game)
    }
    func captureMacArguments() -> [String] {
        var args = ["--workspace", root?.path ?? "", "capture", "mac", "--json"]
        if gameRunning, let gameSessionPath { args += ["--session", gameSessionPath] }
        return args
    }
    func captureMac() {
        guard canCaptureMac else { return }
        guard let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli").path else { return }
        let args = captureMacArguments()
        captureSheet = false; run(L("message.capture_mac_screens"), executable, args, kind: .capture)
    }
    /// Development builds made with `build.sh --skip-console` omit the Linux console executables.
    var consoleBinariesBundled: Bool {
        guard let console = Bundle.main.resourceURL?.appendingPathComponent("console") else { return false }
        return ["retro-canvas", "retro-canvas-console-launcher", "retro-canvas-console-installer"].allSatisfy {
            FileManager.default.isExecutableFile(atPath: console.appendingPathComponent($0).path)
        }
    }
    func deploy() {
        guard consoleBinariesBundled, let selected, let root, let resources = Bundle.main.resourceURL, !settings.console_host.isEmpty, !remoteROM.isEmpty else { return }
        let executable = resources.appendingPathComponent("bin/retro-canvas-cli").path
        let console = resources.appendingPathComponent("console")
        var args = ["--workspace", root.path, "console-deploy", "--host", settings.console_host, "--game", selected.id, "--rom", remoteROM,
                    "--renderer", console.appendingPathComponent("retro-canvas").path,
                    "--launcher", console.appendingPathComponent("retro-canvas-console-launcher").path,
                    "--installer", console.appendingPathComponent("retro-canvas-console-installer").path]
        if !remoteSave.isEmpty { args += ["--save", remoteSave] }
        deploySheet = false; run(L("ui.deploy_to_console_2"), executable, args)
    }
}

private struct OpenSettingsKey: FocusedValueKey {
    typealias Value = () -> Void
}

private extension FocusedValues {
    var openCommandCenterSettings: (() -> Void)? {
        get { self[OpenSettingsKey.self] }
        set { self[OpenSettingsKey.self] = newValue }
    }
}

private struct CommandCenterSettingsCommands: Commands {
    @FocusedValue(\.openCommandCenterSettings) private var openSettings

    var body: some Commands {
        CommandGroup(replacing: .appSettings) {
            Button(L("ui.settings")) { openSettings?() }
                .keyboardShortcut(",", modifiers: .command)
                .disabled(openSettings == nil)
        }
    }
}

struct ContentView: View {
    @StateObject private var model = Center()
    @StateObject private var validation = LayoutValidation()
    /// Inline Workshop editor for the selected game; nil shows the Workshop card.
    @StateObject private var workshop = WorkshopEditorHost()
    @Environment(\.scenePhase) private var scenePhase
    var body: some View {
        NavigationSplitView {
            VStack(alignment: .leading, spacing: 10) {
                HStack { Text(L("ui.games")).font(.caption.weight(.semibold)).foregroundStyle(.secondary); Spacer(); Button(action: { if let root = model.root { model.load(root) } }) { Image(systemName: "arrow.clockwise") }.help(L("ui.refresh_games")).disabled(model.root == nil) }
                gameList
                    // Closing the editor first lets it confirm discarding unsaved edits.
                    .disabled(workshop.editor != nil)
                    .help(workshop.editor != nil ? L("workshop.close_to_switch_games") : "")
                    .onChange(of: model.selected) { if workshop.editor?.profile != model.selected?.id { workshop.editor = nil }; model.loadGameTestPreference(); model.recheckRequirements(); validation.select(workspace: model.root, game: model.selected) }
                Divider()
                Picker(L("ui.system"), selection: $model.systemFilter) {
                    Text(L("ui.all_systems")).tag("All Systems")
                    Text(L("ui.snes")).tag("SNES")
                    Text(L("ui.gba")).tag("GBA")
                }.labelsHidden().onChange(of: model.systemFilter) { model.applySystemFilter() }
                Button(action: model.showSettings) {
                    Label(L("ui.settings"), systemImage: "gearshape")
                }.disabled(model.busy)
            }
            .disabled(workshop.editor != nil)
            .padding(12)
            .navigationSplitViewColumnWidth(min: 190, ideal: 225)
        } detail: {
            if let game = model.selected, model.root != nil {
                GeometryReader { geometry in
                    gameView(game, detailWidth: geometry.size.width, showsWorkshopArtwork: geometry.size.width >= 640)
                }
                .ignoresSafeArea(.container, edges: .top)
            }
            else {
                VStack(spacing: 14) {
                    Image(systemName: "gamecontroller").font(.largeTitle).foregroundStyle(.secondary)
                    Text(L("ui.retro_canvas_command_center")).font(.title2.bold())
                    Text(model.root == nil ? model.status : L("ui.select_game_help")).foregroundStyle(.secondary)
                    if model.root == nil {
                        Button(L("ui.choose_workspace"), action: model.chooseProject)
                    }
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }
        .frame(minWidth: 760, minHeight: 640)
        .focusedSceneValue(\.openCommandCenterSettings, settingsAction)
        .sheet(isPresented: $model.gameSheet) { gameDialog }
        .sheet(isPresented: $model.deploySheet) { deployDialog }
        .sheet(isPresented: $model.captureSheet) { captureDialog }
        .sheet(item: $model.captureResult) { result in captureResultDialog(result) }
        .sheet(item: $model.sessionsGame) { game in SessionManagementView(model: model, game: game) }
        .sheet(item: $model.filesGame) { game in openFilesDialog(game) }
        .sheet(isPresented: $model.settingsSheet) { settingsDialog }
        .onAppear { model.prepareInitialWorkspace(); model.loadGameTestPreference(); validation.select(workspace: model.root, game: model.selected) }
        .onChange(of: model.root) { model.loadGameTestPreference(); validation.select(workspace: model.root, game: model.selected) }
        .onChange(of: validation.state) { if validation.state == .validating { model.recheckRequirements() } }
        .onChange(of: scenePhase) { if scenePhase == .active { model.recheckRequirements(); validation.validateNow(); if !model.gameSheet { model.loadGameTestPreference() } } }
        .alert(L("ui.workshop_already_open"), isPresented: $model.workshopAlreadyOpen) { Button(L("ui.ok"), role: .cancel) {} } message: { Text(L("ui.close_the_current_workshop_before_opening_another_one")) }
    }
    private var settingsAction: (() -> Void)? {
        guard !model.busy, !model.settingsSheet, workshop.editor == nil else { return nil }
        return { model.showSettings() }
    }

    private var gameList: some View {
        let gamesBySystem = Dictionary(grouping: model.filteredGames, by: \.system)
        return List(selection: $model.selected) {
            if model.systemFilter == "All Systems" {
                ForEach(gamesBySystem.keys.sorted(), id: \.self) { system in
                    Section {
                        ForEach(gamesBySystem[system, default: []], content: gameRow)
                    } header: {
                        Text(verbatim: system)
                    }
                }
            } else {
                ForEach(model.filteredGames, content: gameRow)
            }
        }.listStyle(.sidebar)
    }

    private func gameRow(_ game: Game) -> some View {
        let warnings = model.catalogWarnings(for: game)
        let editing = workshop.editor?.profile == game.id
        let locked = workshop.editor != nil && !editing
        return HStack(spacing: 10) {
            GameBadge(initials: game.initials)
            Text(verbatim: game.name)
                .fontWeight(.medium)
                .lineLimit(2)
                .truncationMode(.tail)
                .fixedSize(horizontal: false, vertical: true)
            if !warnings.isEmpty {
                Image(systemName: "exclamationmark.triangle.fill")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(.black)
                    .frame(width: 20, height: 20)
                    .background(Color(red: 1, green: 0.76, blue: 0.23), in: Circle())
                    .accessibilityHidden(true)
            }
            if editing {
                Spacer(minLength: 0)
                Image(systemName: "pencil")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(Color(nsColor: .labelColor))
                    .help(L("workshop.editing"))
                    .accessibilityHidden(true)
            }
        }
        .padding(.vertical, 3)
        .frame(maxWidth: .infinity, alignment: .leading)
        .opacity(locked ? 0.4 : 1)
        .animation(.easeInOut(duration: 0.2), value: locked)
        .help(locked ? L("workshop.close_to_switch_games") : game.name)
        .accessibilityElement(children: .combine)
        .accessibilityLabel(Text(verbatim: game.name))
        .accessibilityValue(Text(editing ? L("workshop.editing") : ""))
        .accessibilityHint(Text(warnings.isEmpty ? "" : L("catalog.warning_title")))
        .tag(game)
    }

    func gameView(_ game: Game, detailWidth: CGFloat, showsWorkshopArtwork: Bool) -> some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 22) {
                // Temporarily hidden to reproduce the Workshop layout issue without the attention card.
                // attentionCard(game)
                if !game.layout.isEmpty && model.catalogCheckError == nil {
                if let editor = workshop.editor, editor.profile == game.id {
                    WorkshopEditorView(model: editor, availableWidth: max(0, detailWidth - 56), onClose: { workshop.editor = nil }) {
                        workshopValidationStatus
                    }
                        .transition(.move(edge: .trailing).combined(with: .opacity))
                } else {
                    workshopCard(game, showsArtwork: showsWorkshopArtwork)
                }
                if model.workshopRunning {
                    Label(L("ui.workshop_open", ["game": model.workshopGameName ?? L("ui.game")]), systemImage: "macwindow").font(.caption).foregroundStyle(.secondary)
                }
                if model.checks.live.contains(where: { $0.id == "outdated-profile" }) {
                    HStack {
                        Text(L("workspace.profile_incompatible")).foregroundStyle(.secondary)
                        Spacer()
                        Button(L("message.update_workspace")) { model.updateWorkspace() }
                            .disabled(model.busy || model.workshopRunning || model.gameRunning)
                    }.padding(12).background(.quaternary.opacity(0.35), in: RoundedRectangle(cornerRadius: 8))
                }
                Text(L("ui.game_tools")).font(.headline)
                LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 10) {
                    Button { model.filesGame = game } label: { tile(L("ui.open_files"), L("ui.layout_components_and_images"), "folder") }.buttonStyle(.plain)
                    HStack(spacing: 8) {
                        Button { if model.savedTestPreference == nil { model.openGameSettings() } else { model.playGame() } } label: {
                            HStack(spacing: 12) {
                                Image(systemName: "play.circle").font(.title3).foregroundStyle(.tint).frame(width: 34, height: 34).background(.quaternary, in: RoundedRectangle(cornerRadius: 7))
                                VStack(alignment: .leading, spacing: 3) {
                                    Text(L("ui.test_with_game")).fontWeight(.semibold)
                                    Text(model.romChecking ? L("ui.checking_rom") : (model.savedTestPreference.map { L("ui.saved_rom_scale", ["name": URL(fileURLWithPath: $0.rom).lastPathComponent, "scale": String($0.scale)]) } ?? L("ui.choose_rom_save")))
                                        .font(.caption).foregroundStyle(.secondary).lineLimit(1)
                                }
                                Spacer(minLength: 0)
                            }.contentShape(Rectangle())
                        }.buttonStyle(.plain).disabled(model.busy || !model.liveReady || model.romChecking)
                        if model.savedTestPreference != nil {
                            Button(L("ui.settings")) { model.openGameSettings() }.buttonStyle(.borderless).disabled(model.busy || model.romChecking)
                        } else { Image(systemName: "chevron.right").foregroundStyle(.secondary) }
                    }.padding(12).frame(maxWidth: .infinity, minHeight: 66).background(.quaternary.opacity(0.35), in: RoundedRectangle(cornerRadius: 8))
                    Button { model.captureSheet = true } label: { tile(L("ui.capture_screens"), L("ui.capture_a_running_session"), "camera") }.buttonStyle(.plain).disabled(!model.canCapture || (!model.checks.captureMac.isEmpty && !model.checks.captureConsole.isEmpty))
                    Button { model.sessionsGame = game } label: { tile(L("ui.manage_test_sessions"), L("ui.review_saved_test_sessions"), "clock.arrow.circlepath") }.buttonStyle(.plain)
                }
                DisclosureGroup(L("ui.developer_tools")) {
                    VStack(alignment: .leading, spacing: 10) {
                        HStack { Button(L("ui.build_mac")) { model.run(L("ui.build_mac"), "/bin/bash", ["scripts/build-macos.sh"]) }; Button(L("ui.build_app_only")) { model.run(L("message.build_app"), "/bin/bash", ["scripts/build-macos.sh", "--app-only"]) }; Button(L("ui.run_tests")) { model.run(L("message.tests"), "/usr/bin/env", ["ctest", "--test-dir", "build/native", "--output-on-failure"]) }; Button(L("ui.validate_all_layouts")) { if let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli").path, let root = model.root { model.run(L("ui.validate_all_layouts"), executable, ["--workspace", root.path, "validate"]) } } }
                        HStack { Button(L("ui.build_console")) { model.run(L("ui.build_console"), "/bin/bash", ["scripts/build-rocknix-local.sh"]) }; Button(L("ui.deploy_to_console")) { model.deploySheet = true }; Button(L("ui.list_old_sessions")) { if let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli").path { model.run(L("message.list_sessions"), executable, ["sessions", "list"]) } } }
                    }.padding(.top, 10).disabled(model.busy)
                }
                }
                Divider()
                HStack { if model.busy { ProgressView().controlSize(.small) }; Text(model.status).font(.caption).foregroundStyle(.secondary); Spacer(); Button(model.showOutput ? L("ui.hide_output") : L("ui.show_output")) { model.showOutput.toggle() } }
                if model.showOutput { ScrollView { Text(model.output.isEmpty ? L("ui.no_output_yet") : model.output).font(.system(.caption, design: .monospaced)).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading) }.frame(minHeight: 100, maxHeight: 230).padding(10).background(.quaternary.opacity(0.5), in: RoundedRectangle(cornerRadius: 8)) }
            }.padding(28)
        }
        .safeAreaInset(edge: .top, spacing: 0) {
            VStack(alignment: .leading, spacing: 5) {
                HStack(alignment: .firstTextBaseline, spacing: 12) {
                    Text(game.name).font(.title2.bold()).lineLimit(1)
                        .help(game.name).accessibilityAddTraits(.isHeader)
                    Text(game.system).font(.caption.weight(.semibold)).foregroundStyle(.secondary)
                        .fixedSize()
                    if workshop.editor?.profile != game.id && model.checks.workshopOnly {
                        Text(L("ui.workshop_only")).font(.caption).foregroundStyle(.white).padding(8)
                            .background(Color(red: 0.38, green: 0.37, blue: 0.31), in: Capsule())
                    }
                    Spacer(minLength: 0)
                    if let editor = workshop.editor, editor.profile == game.id {
                        WorkshopEditorToolbar(model: editor, onOpenWindow: { model.openWorkshop(for: game) }, onClose: { workshop.editor = nil })
                            .fixedSize()
                    }
                }
                if workshop.editor?.profile != game.id {
                    Text(L("ui.design_preview_and_validate_this_games_panel")).foregroundStyle(.secondary)
                }
            }
            .padding(.horizontal, 28)
            .padding(.vertical, 12)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(.bar)
            .overlay(alignment: .bottom) { Divider() }
        }
    }

    @ViewBuilder private func attentionCard(_ game: Game) -> some View {
        let attention = model.attention(for: game)
        if !attention.items.isEmpty {
            VStack(alignment: .leading, spacing: 8) {
                Label(L("ui.some_features_need_attention"), systemImage: "exclamationmark.triangle.fill")
                    .font(.headline)
                    .accessibilityAddTraits(.isHeader)
                ForEach(attention.items, id: \.self) { item in
                    VStack(alignment: .leading, spacing: 3) {
                        Text(item.message)
                        if let detail = item.detail { Text(detail).foregroundStyle(.secondary) }
                    }.font(.callout).fixedSize(horizontal: false, vertical: true)
                }
                HStack {
                    if attention.showsSettings {
                        Button(L("ui.settings"), action: model.showSettings).disabled(model.busy)
                    }
                    if let root = model.root {
                        if game.layout.isEmpty {
                            Button(L("ui.refresh_games")) { model.load(root) }
                        } else {
                            Button(L("ui.recheck")) { model.recheckRequirements() }
                        }
                    }
                }
            }.padding(14).frame(maxWidth: .infinity, alignment: .leading)
                .background(Color.orange.opacity(0.12), in: RoundedRectangle(cornerRadius: 10))
        }
    }

    private func openInlineWorkshop(_ game: Game) {
        guard let root = model.root else { return }
        let editor = WorkshopEditorModel(gameName: game.name, workspace: root, profile: game.id,
                                         layoutFile: root.appendingPathComponent("profile/\(game.layout)"))
        withAnimation(.easeInOut(duration: 0.2)) { workshop.editor = editor }
    }

    private func workshopCard(_ game: Game, showsArtwork: Bool) -> some View {
        HStack(spacing: 24) {
            if showsArtwork {
                GameArtwork(gameID: game.id)
                    .frame(width: 160, height: 110)
            }
            VStack(alignment: .leading, spacing: 9) {
                Text(L("ui.workshop")).font(.caption.weight(.semibold)).foregroundStyle(.secondary)
                Text(L("workshop.card_title")).font(.title3.bold())
                Text(L("workshop.card_description")).foregroundStyle(.secondary)
                HStack {
                    Button(L("workshop.edit_layout")) { openInlineWorkshop(game) }
                        .buttonStyle(.borderedProminent)
                        .disabled(model.root == nil || model.busy || !model.workshopReady)
                        .fixedSize()
                    Button(L("workshop.run_sample_data")) { model.openWorkshop(for: game) }
                        .help(L("workshop.run_sample_data_help"))
                        .disabled(!model.workshopRunning && (model.busy || !model.workshopReady))
                        .fixedSize()
                    Spacer(minLength: 0)
                    Picker(L("ui.scale"), selection: $model.scale) {
                        ForEach(1...6, id: \.self) { Text("\($0)×").tag($0) }
                    }.frame(width: 115)
                }
                workshopValidationStatus
            }
        }
        .padding(20)
        .background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 12))
    }

    @ViewBuilder private var workshopValidationStatus: some View {
        switch validation.state {
        case .issues:
            workshopValidationWarning(L("ui.layout_issues_found"), symbol: "exclamationmark.triangle.fill")
        case .unavailable:
            workshopValidationWarning(L("ui.validation_unavailable"), symbol: "exclamationmark.circle.fill")
        case .waiting, .validating, .valid:
            EmptyView()
        }
    }

    private func workshopValidationWarning(_ title: String, symbol: String) -> some View {
        DisclosureGroup {
            Text(validation.details.isEmpty ? L("validation.no_report_yet") : validation.details)
                .font(.system(.caption, design: .monospaced))
                .textSelection(.enabled)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(.top, 8)
        } label: {
            Label {
                Text(title)
            } icon: {
                Image(systemName: symbol).foregroundStyle(.orange)
            }.font(.caption.weight(.medium))
        }
    }

    func tile(_ title: String, _ subtitle: String, _ icon: String) -> some View {
        HStack(spacing: 12) { Image(systemName: icon).font(.title3).foregroundStyle(.tint).frame(width: 34, height: 34).background(.quaternary, in: RoundedRectangle(cornerRadius: 7)); VStack(alignment: .leading, spacing: 3) { Text(title).fontWeight(.semibold); Text(subtitle).font(.caption).foregroundStyle(.secondary) }; Spacer(); Image(systemName: "chevron.right").foregroundStyle(.secondary) }.padding(12).frame(maxWidth: .infinity, minHeight: 66, alignment: .leading).background(.quaternary.opacity(0.35), in: RoundedRectangle(cornerRadius: 8))
    }
    func openFilesDialog(_ game: Game) -> some View {
        VStack(alignment: .leading, spacing: 14) {
            Text(L("ui.open_files")).font(.title2.bold())
            Text(game.name).font(.headline)
            Text(L("ui.open_files_in_your_preferred_editor_or_show_the_game_folder_")).foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)
            VStack(spacing: 8) {
                Button { model.reveal("profile/\(game.folder)") } label: { fileAction(L("ui.game_folder"), L("ui.layouts_images_and_other_game_files"), "folder") }
                Button { model.openFile("profile/\(game.layout)") } label: { fileAction(L("ui.layout"), L("ui.open_layout_json"), "rectangle.on.rectangle") }
                Button { model.openFile("profile/\(game.folder)/components.json") } label: { fileAction(L("ui.components"), L("ui.open_components_json"), "square.stack.3d.up") }
                let sample = model.checkedGame?.id == game.id ? model.checkedGame?.sample : game.sample
                Button { if let sample { model.openFile(sample) } } label: { fileAction(L("ui.sample_data"), L("ui.open_workshop_sample_data"), "doc.text") }.disabled(sample == nil)
            }.buttonStyle(.plain)
            HStack { Spacer(); Button(L("ui.done")) { model.filesGame = nil }.keyboardShortcut(.defaultAction) }
        }.padding(24).frame(width: 530)
    }
    func fileAction(_ title: String, _ subtitle: String, _ icon: String) -> some View {
        HStack(spacing: 12) {
            Image(systemName: icon).foregroundStyle(.tint).frame(width: 26)
            VStack(alignment: .leading, spacing: 2) { Text(title).fontWeight(.medium); Text(subtitle).font(.caption).foregroundStyle(.secondary) }
            Spacer(); Image(systemName: "arrow.up.right").foregroundStyle(.secondary)
        }.padding(10).frame(maxWidth: .infinity, alignment: .leading).contentShape(Rectangle()).background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 7))
    }
    var gameDialog: some View {
        VStack(alignment: .leading, spacing: 15) { Text(L("ui.test_with_game")).font(.title2.bold()); Text(L("ui.choose_a_rom_for_the_selected_game_the_original_save_is_not_")).foregroundStyle(.secondary); HStack { Button(L("ui.choose_rom")) { model.chooseFile(L("ui.choose_a_supported_rom")) }; Text(model.rom?.lastPathComponent ?? L("message.no_rom_selected")).lineLimit(1) }; if !model.romStatus.isEmpty { Label(model.romStatus, systemImage: model.romValid ? "checkmark.circle" : (model.romChecking ? "hourglass" : "exclamationmark.triangle.fill")).foregroundStyle(model.romValid ? Color.green : (model.romChecking ? Color.secondary : Color.orange)).fixedSize(horizontal: false, vertical: true) }; HStack { Button(L("ui.choose_save")) { model.chooseFile(L("ui.choose_a_save"), intoSave: true) }; Text(model.save?.lastPathComponent ?? L("message.optional")).lineLimit(1); if model.save != nil { Button(L("ui.clear")) { model.save = nil; model.gameSettingsError = "" } } }; if !model.gameSettingsError.isEmpty { Label(model.gameSettingsError, systemImage: "exclamationmark.triangle.fill").foregroundStyle(.orange).fixedSize(horizontal: false, vertical: true) }; Picker(L("ui.game_scale"), selection: $model.testScale) { ForEach(1...6, id: \.self) { Text("\($0)×").tag($0) } }; HStack { Spacer(); Button(L("ui.cancel")) { model.gameSheet = false }; Button(L("ui.ok")) { model.confirmGameSettings() }.keyboardShortcut(.defaultAction).disabled(!model.romValid || model.romChecking) } }.padding(24).frame(width: 500)
    }
    var deployDialog: some View {
        VStack(alignment: .leading, spacing: 15) { Text(L("ui.deploy_to_console_2")).font(.title2.bold()); Text(L("ui.deploys_a_separate_test_port_for_the_selected_game_the_rom_m")).foregroundStyle(.secondary); if !model.consoleBinariesBundled { Label(L("ui.deploy_console_binaries_missing"), systemImage: "exclamationmark.triangle").foregroundStyle(.orange) }; Text(L("ui.console_host", ["host": model.settings.console_host])); TextField(L("ui.rom_path_on_console"), text: $model.remoteROM); TextField(L("ui.save_path_on_console_optional"), text: $model.remoteSave); HStack { Spacer(); Button(L("ui.cancel")) { model.deploySheet = false }; Button(L("ui.deploy")) { model.deploy() }.disabled(model.remoteROM.isEmpty || !model.consoleBinariesBundled) } }.padding(24).frame(width: 500)
    }
    var captureDialog: some View {
        VStack(alignment: .leading, spacing: 15) {
            Text(L("ui.capture_screens")).font(.title2.bold())
            Text(L("ui.capture_a_game_test_on_this_mac_or_both_screens_of_the_conne")).foregroundStyle(.secondary)
            if !model.gameRunning || model.gameSessionPath == nil {
                Label(L("ui.no_game_test_started_by_command_center_is_active_use_test_wi"), systemImage: "info.circle")
                    .foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            } else if !model.checks.captureMac.isEmpty {
                Label(model.checks.captureMac[0].message, systemImage: "exclamationmark.triangle").foregroundStyle(.orange).fixedSize(horizontal: false, vertical: true)
            }
            Text(L("ui.console_host", ["host": model.settings.console_host]))
            Text(L("ui.save_to", ["path": model.settings.screenshots])).font(.caption).textSelection(.enabled)
            HStack {
                Button(L("ui.capture_mac")) { model.captureMac() }.disabled(!model.canCaptureMac)
                Button(L("ui.capture_console")) { model.captureSheet = false; if let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli").path, let root = model.root { model.run(L("message.capture_console_screens"), executable, ["--workspace", root.path, "capture", "console", "--json"], kind: .capture) } }.disabled(!model.canCapture || !model.checks.captureConsole.isEmpty)
                Spacer(); Button(L("ui.cancel")) { model.captureSheet = false }
            }
        }.padding(24).frame(width: 540)
    }
    func captureResultDialog(_ result: CaptureResult) -> some View {
        VStack(alignment: .leading, spacing: 16) {
            Text(L("ui.screens_captured")).font(.title2.bold())
            Text(L("ui.saved_to", ["path": result.top.deletingLastPathComponent().path])).foregroundStyle(.secondary).textSelection(.enabled)
            HStack(alignment: .top, spacing: 16) {
                captureThumbnail(L("ui.top_screen"), result.top)
                captureThumbnail(L("ui.bottom_screen"), result.bottom)
            }
            HStack {
                Button(L("ui.show_in_finder")) { NSWorkspace.shared.activateFileViewerSelecting([result.top, result.bottom]) }
                Spacer()
                Button(L("ui.close")) { model.captureResult = nil }.keyboardShortcut(.defaultAction)
            }
        }.padding(24).frame(width: 720)
    }
    func captureThumbnail(_ title: String, _ url: URL) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(title).font(.headline)
            if let image = NSImage(contentsOf: url) {
                Image(nsImage: image).resizable().interpolation(.none).aspectRatio(contentMode: .fit)
                    .frame(maxWidth: .infinity, maxHeight: 250).background(.black, in: RoundedRectangle(cornerRadius: 6))
            }
            Button(L("ui.open_image")) { NSWorkspace.shared.open(url) }.buttonStyle(.link)
        }.frame(maxWidth: .infinity, alignment: .leading)
    }
    func settingsRow(_ label: String, _ key: WritableKeyPath<AppSettings, String>, file: Bool = false) -> some View {
        HStack { Text(label).frame(width: 125, alignment: .leading); TextField(label, text: Binding(get: { model.editingSettings[keyPath: key] }, set: { model.editingSettings[keyPath: key] = $0 })).textFieldStyle(.roundedBorder); Button(L("ui.choose")) { model.pickSetting(key, file: file) } }
    }
    var settingsDialog: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(L("ui.settings_2")).font(.title2.bold())
            Text(L("ui.these_settings_are_shared_with_the_command_line_tools_changi")).foregroundStyle(.secondary)
            settingsRow(L("ui.workspace"), \.workspace)
            settingsRow(L("ui.test_sessions"), \.test_sessions)
            settingsRow(L("ui.screenshots"), \.screenshots)
            settingsRow(L("ui.retroarch"), \.retroarch, file: true)
            settingsRow(L("ui.retroarch_cores"), \.retroarch_cores)
            HStack { Text(L("ui.console_host")).frame(width: 125, alignment: .leading); TextField(L("ui.console_host"), text: $model.editingSettings.console_host).textFieldStyle(.roundedBorder) }
            HStack { Button(L("ui.restore_defaults")) { model.editingSettings = .defaults }; Spacer() }
            Divider().padding(.top, 4)
            Text(L("workspace.advanced")).font(.headline)
            Text(L("workspace.advanced_description")).foregroundStyle(.secondary)
            HStack { Button(L("message.update_workspace")) { model.updateWorkspace() }; Spacer() }
            if !model.settingsError.isEmpty { Text(model.settingsError).foregroundStyle(.red).font(.caption) }
            HStack { Spacer(); Button(L("ui.cancel")) { model.settingsSheet = false }; Button(L("ui.save")) { model.saveSettings() }.keyboardShortcut(.defaultAction) }
        }.padding(24).frame(width: 720)
    }
}

@MainActor final class SessionListState: ObservableObject {
    @Published var sessions: [SavedSession] = []
    @Published var selected: Set<String> = []
    @Published var errorMessage = ""
    @Published var confirmDeletion = false
    func refresh(_ manager: SessionManagement) {
        do { sessions = try manager.list(); selected = []; errorMessage = "" }
        catch { sessions = []; selected = []; errorMessage = error.localizedDescription }
    }
    func deleteSelected(_ manager: SessionManagement) {
        do { try manager.trash(sessions.filter { selected.contains($0.id) }); refresh(manager) }
        catch { let message = error.localizedDescription; refresh(manager); errorMessage = message }
    }
}

struct SessionManagementView: View {
    @ObservedObject var model: Center
    let game: Game
    @Environment(\.dismiss) private var dismiss
    @StateObject private var state = SessionListState()

    private var manager: SessionManagement {
        SessionManagement(root: URL(fileURLWithPath: model.settings.test_sessions, isDirectory: true), gameID: game.id,
                          activePath: model.gameRunning ? model.gameSessionPath : nil,
                          gameStarting: model.gameRunning && model.gameSessionPath == nil,
                          cli: Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli"))
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text(L("ui.manage_test_sessions")).font(.title2.bold())
            Text(game.name).font(.headline)
            Text(L("ui.saved_test_sessions_for_this_game_moving_a_session_to_trash_"))
                .foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            if !state.errorMessage.isEmpty {
                Label(state.errorMessage, systemImage: "exclamationmark.triangle.fill").foregroundStyle(.orange).fixedSize(horizontal: false, vertical: true)
            }
            if state.sessions.isEmpty {
                ContentUnavailableView(L("ui.no_test_sessions"), systemImage: "clock", description: Text(L("ui.run_a_game_test_to_create_a_session")))
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                List(state.sessions) { session in
                    HStack(spacing: 12) {
                        Toggle(L("ui.select_session"), isOn: Binding(get: { state.selected.contains(session.id) }, set: { checked in
                            if checked { state.selected.insert(session.id) } else { state.selected.remove(session.id) }
                        })).labelsHidden().disabled(session.isActive)
                        VStack(alignment: .leading, spacing: 3) {
                            Text(session.date.map { $0.formatted(date: .abbreviated, time: .shortened) } ?? session.url.lastPathComponent).fontWeight(.medium)
                            Text(session.isActive ? L("sessions.running") : (session.hasSave ? L("sessions.save_available") : L("sessions.no_save")))
                                .font(.caption).foregroundStyle(.secondary)
                        }
                        Spacer()
                        Button(L("ui.show_in_finder")) { NSWorkspace.shared.activateFileViewerSelecting([session.url]) }.buttonStyle(.link)
                    }.padding(.vertical, 4)
                }
            }
            HStack {
                Button(L("ui.refresh")) { state.refresh(manager) }
                Button(L("ui.move_to_trash")) { state.confirmDeletion = true }.disabled(state.selected.isEmpty)
                Spacer()
                Button(L("ui.done")) { dismiss() }.keyboardShortcut(.defaultAction)
            }
        }
        .padding(24).frame(width: 650, height: 510)
        .onAppear { state.refresh(manager) }
        .onChange(of: model.gameRunning) { state.refresh(manager) }
        .onChange(of: model.gameSessionPath) { state.refresh(manager) }
        .confirmationDialog(L("ui.move_selected_sessions_to_trash"), isPresented: $state.confirmDeletion, titleVisibility: .visible) {
            Button(L("sessions.move_count", ["count": String(state.selected.count)]), role: .destructive) { state.deleteSelected(manager) }
            Button(L("ui.cancel"), role: .cancel) {}
        } message: { Text(L("ui.their_copied_roms_saves_captures_and_logs_will_move_to_trash")) }
    }
}
final class AppDelegate: NSObject, NSApplicationDelegate {
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }
}

#if !COMMAND_CENTER_TESTING
@main struct RetroCanvasCommandCenterApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) private var appDelegate
    var body: some Scene {
        WindowGroup("Retro Canvas Command Center") { ContentView().tint(retroAccent) }
            .windowStyle(.hiddenTitleBar)
            .defaultSize(width: 1060, height: 760)
            .commands { CommandCenterSettingsCommands() }
    }
}

#endif
