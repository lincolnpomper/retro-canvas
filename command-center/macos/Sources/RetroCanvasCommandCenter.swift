import SwiftUI
import AppKit

private let retroAccent = Color(nsColor: NSColor(name: nil) { appearance in
    let dark = appearance.bestMatch(from: [.darkAqua, .aqua]) == .darkAqua
    return dark
        ? NSColor(red: 0.74, green: 0.68, blue: 0.93, alpha: 1)
        : NSColor(red: 0.34, green: 0.27, blue: 0.56, alpha: 1)
})

struct Game: Identifiable, Hashable {
    let id: String
    let layout: String
    let initials: String
    init(id: String, layout: String, initials: String? = nil) {
        self.id = id
        self.layout = layout
        let derived = id.split(separator: "-").dropFirst().prefix(2).compactMap(\.first).map(String.init).joined().uppercased()
        self.initials = initials ?? (derived.isEmpty ? "RC" : derived)
    }
    var name: String {
        id.split(separator: "-").dropFirst().map { part in
            switch part.lowercased() {
            case "snes": return "SNES"
            case "gba": return "GBA"
            default: return part.capitalized
            }
        }.joined(separator: " ")
    }
    var system: String { id.hasPrefix("snes-") ? "SNES" : id.hasPrefix("gba-") ? "GBA" : String(id.split(separator: "-").first ?? "GAME").uppercased() }
    var folder: String { (layout as NSString).deletingLastPathComponent }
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
        selected = filteredGames.first
    }
    @Published var output = ""
    @Published var status = "Choose your Retro Canvas project folder to begin."
    @Published var running = false
    @Published var gameRunning = false
    @Published var captureRunning = false
    @Published var workshopRunning = false
    @Published var workshopGameName: String?
    @Published var workshopAlreadyOpen = false
    @Published var gameSessionPath: String?
    var busy: Bool { running || captureRunning }
    var canCapture: Bool { !captureRunning && (!running || (gameRunning && gameSessionPath != nil)) }
    @Published var showOutput = false
    @Published var gameSheet = false
    @Published var deploySheet = false
    @Published var captureSheet = false
    @Published var settings = AppSettings.defaults
    @Published var editingSettings = AppSettings.defaults
    @Published var settingsSheet = false
    @Published var settingsError = ""
    @Published var checks = RuntimeChecks()
    @Published var rom: URL?
    @Published var romStatus = ""
    @Published var romValid = false
    @Published var romChecking = false
    private var romCheckID = UUID()
    @Published var save: URL?
    @Published var scale = 2
    @Published var remoteROM = ""
    @Published var buildBeforeDeploy = false
    private var active: Process?
    private var activeCapture: Process?
    private var activeWorkshop: Process?
    private var gameOutputBuffer = Data()
    func recheckRequirements() {
        guard let game = selected, let root, let resources = Bundle.main.resourceURL else { checks = RuntimeChecks(); return }
        checks = RuntimeChecks.evaluate(game: game, workspace: root, settings: settings, resources: resources,
                                        python: CommandAvailability.hasCommand("python3"),
                                        swift: CommandAvailability.hasCommand("swift"),
                                        ssh: CommandAvailability.hasCommand("ssh"))
    }
    var setupIssues: [RuntimeIssue] {
        var seen = Set<String>()
        return (checks.workshop + checks.live + checks.validation + checks.captureMac + checks.captureConsole)
            .filter { seen.insert($0.id).inserted }
    }
    private var shouldPrepareWorkspace = true
    init(initializeWorkspace: Bool = true) {
        shouldPrepareWorkspace = initializeWorkspace
        guard initializeWorkspace else { return }
        do { settings = try AppSettings.read() }
        catch { status = "Could not read settings: \(error.localizedDescription)"; output = status; showOutput = true; shouldPrepareWorkspace = false }
    }
    func prepareInitialWorkspace() {
        guard shouldPrepareWorkspace else { return }
        shouldPrepareWorkspace = false
        editingSettings = settings
        activateWorkspace()
    }
    private func workspaceManager() throws -> WorkspaceManager {
        guard let resources = Bundle.main.resourceURL else { throw SettingsError.invalid("Application resources are missing.") }
        let template = resources.appendingPathComponent("Workspace", isDirectory: true)
        let content = try String(contentsOf: resources.appendingPathComponent("WorkspaceContentID.txt"), encoding: .utf8).trimmingCharacters(in: .whitespacesAndNewlines)
        guard !content.isEmpty else { throw SettingsError.invalid("The workspace content identifier is missing.") }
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
                throw SettingsError.invalid("Close the open Workshop before changing the workspace.")
            }
            let url = URL(fileURLWithPath: editingSettings.workspace, isDirectory: true)
            let manager = try workspaceManager()
            switch try manager.state(at: url) {
            case .empty:
                try manager.install(at: url)
            case .unrecognized:
                let alert = NSAlert(); alert.alertStyle = .warning
                alert.messageText = "This folder already contains files"
                setWideMessage("\(url.path) is not a recognized Retro Canvas workspace. Using it will replace any matching game and tool folders. Existing items will be backed up in .retro-canvas-backups. Other files, including screenshots and test sessions, will remain.", on: alert)
                alert.addButton(withTitle: "Use This Folder"); alert.addButton(withTitle: "Choose Another…"); alert.addButton(withTitle: "Cancel")
                let response = alert.runModal()
                if response == .alertSecondButtonReturn { settingsSheet = false; chooseProject(); return }
                guard response == .alertFirstButtonReturn else { return }
                try manager.install(at: url)
            case .updateAvailable:
                let alert = NSAlert(); alert.alertStyle = .informational
                alert.messageText = "Workspace Update Available"
                setWideMessage("This version includes updated games or tools. Update \(url.path)? Game layouts and tools will be replaced by the bundled versions, and the previous files will be saved in .retro-canvas-backups. Screenshots and test sessions will remain.", on: alert)
                alert.addButton(withTitle: "Update Workspace"); alert.addButton(withTitle: "Later")
                if alert.runModal() == .alertFirstButtonReturn {
                    guard !workshopRunning && !busy && !gameRunning else { throw SettingsError.invalid("Close running tools before updating the workspace.") }
                    try manager.install(at: url)
                }
            case .current: break
            }
            _ = try JSONDecoder().decode(Index.self, from: Data(contentsOf: url.appendingPathComponent("profile/index.json")))
            try editingSettings.save(); settings = editingSettings; settingsSheet = false; load(url)
        } catch {
            settingsError = error.localizedDescription
            status = "Could not prepare workspace: \(error.localizedDescription)"
            output = status; showOutput = true
        }
    }
    func chooseProject() {
        let panel = NSOpenPanel(); panel.canChooseDirectories = true; panel.canChooseFiles = false
        panel.message = "Choose the Retro Canvas workspace folder."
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
            let data = try Data(contentsOf: url.appendingPathComponent("profile/index.json"))
            let index = try JSONDecoder().decode(Index.self, from: data)
            guard FileManager.default.fileExists(atPath: url.appendingPathComponent("scripts/workshop.sh").path) else { throw NSError(domain: "RetroCanvas", code: 1, userInfo: [NSLocalizedDescriptionKey: "This folder does not contain the Retro Canvas scripts."]) }
            let entries = index.profiles.map { id, layout in
                let path = url.appendingPathComponent("profile/\((layout as NSString).deletingLastPathComponent)/profile.json")
                let data = try? Data(contentsOf: path)
                let profile = data.flatMap { try? JSONDecoder().decode(DisplayProfile.self, from: $0) }
                return Game(id: id, layout: layout, initials: profile?.initials ?? index.initials?[id])
            }.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
            root = url; games = entries; selected = entries.first(where: { $0.id == selected?.id }) ?? entries.first
            applySystemFilter()
            recheckRequirements()
            status = "Project loaded · \(entries.count) games"
        } catch { status = "Could not open project: \(error.localizedDescription)"; showOutput = true; output = status }
    }
    struct Index: Decodable { let profiles: [String: String]; let initials: [String: String]? }
    struct DisplayProfile: Decodable { let initials: String? }
    func chooseFile(_ title: String, intoSave: Bool = false) {
        let panel = NSOpenPanel(); panel.message = title; panel.canChooseFiles = true; panel.canChooseDirectories = false
        if panel.runModal() == .OK { if intoSave { save = panel.url } else { rom = panel.url; verifyROM() } }
    }
    func verifyROM() {
        let checkID = UUID(); romCheckID = checkID; romValid = false
        guard let rom, let game = selected, let root else { romChecking = false; romStatus = ""; return }
        romChecking = true; romStatus = "Checking ROM hash…"
        Task {
            let result = await Task.detached(priority: .userInitiated) { () -> Result<Bool, Error> in
                Result { try ROMValidation.sha1(rom) == ROMValidation.expectedHash(workspace: root, game: game) }
            }.value
            guard romCheckID == checkID, self.rom == rom, selected == game else { return }
            romChecking = false
            switch result {
            case .success(true): romValid = true; romStatus = "ROM verified for \(game.name)."
            case .success(false): romStatus = "The SHA-1 does not match \(game.name) or its supported revision. Choose a compatible ROM."
            case .failure(let error): romStatus = "Could not verify ROM: \(error.localizedDescription)"
            }
        }
    }
    func reveal(_ path: String) {
        guard let root else { return }
        let url = root.appendingPathComponent(path)
        if FileManager.default.fileExists(atPath: url.path) { NSWorkspace.shared.activateFileViewerSelecting([url]) }
        else { status = "File not found: \(url.path)" }
    }
    func openFile(_ path: String) {
        guard let root else { return }
        let url = root.appendingPathComponent(path)
        if !NSWorkspace.shared.open(url) { status = "Could not open \(url.lastPathComponent)." }
    }
    enum TaskKind { case regular, game, capture, workshop }
    func run(_ title: String, _ executable: String = "/bin/bash", _ arguments: [String], kind: TaskKind = .regular) {
        guard let root else { return }
        if kind == .capture { guard canCapture else { return } }
        else if kind == .workshop { guard !workshopRunning && !busy else { return } }
        else { guard !busy else { return } }
        let process = Process(); process.executableURL = URL(fileURLWithPath: executable)
        var resolvedArguments = arguments
        let bundledScripts = ["scripts/workshop.sh", "scripts/run-game-macos.sh", "scripts/screenshot-retroarch-and-canvas-macos.sh", "scripts/screenshot-rgdsplus.sh", "scripts/internal/clean_runs.py"]
        if let first = arguments.first, bundledScripts.contains(first), let resources = Bundle.main.resourceURL { resolvedArguments[0] = resources.appendingPathComponent("Workspace/\(first)").path }
        process.arguments = resolvedArguments; process.currentDirectoryURL = root
        var env = ProcessInfo.processInfo.environment
        env["PATH"] = "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:" + (env["PATH"] ?? "")
        process.environment = env
        let pipe = Pipe(); process.standardOutput = pipe; process.standardError = pipe
        if busy || workshopRunning { output += "\n\(title)\n\n" } else { output = "\(title)\n\n" }
        status = "Running \(title)…"; showOutput = true
        if kind == .capture { captureRunning = true; activeCapture = process }
        else if kind == .workshop { workshopRunning = true; activeWorkshop = process }
        else { running = true; gameRunning = kind == .game; gameSessionPath = nil; gameOutputBuffer = Data(); active = process }
        pipe.fileHandleForReading.readabilityHandler = { [weak self] handle in
            let data = handle.availableData
            guard !data.isEmpty else { return }
            Task { @MainActor in
                guard let self else { return }
                self.output += String(decoding: data, as: UTF8.self)
                if kind == .game {
                    self.gameOutputBuffer.append(data)
                    while let end = self.gameOutputBuffer.firstIndex(of: 10) {
                        let line = String(decoding: self.gameOutputBuffer[..<end], as: UTF8.self)
                        self.gameOutputBuffer.removeSubrange(...end)
                        if line.hasPrefix("Isolated session: ") {
                            let path = String(line.dropFirst("Isolated session: ".count))
                            if path.hasPrefix("/") { self.gameSessionPath = path }
                        }
                    }
                }
            }
        }
        process.terminationHandler = { [weak self] process in
            pipe.fileHandleForReading.readabilityHandler = nil
            let rest = pipe.fileHandleForReading.readDataToEndOfFile()
            Task { @MainActor in
                guard let self else { return }
                if let text = String(data: rest, encoding: .utf8) { self.output += text }
                if kind == .capture { self.captureRunning = false; self.activeCapture = nil }
                else if kind == .workshop { self.workshopRunning = false; self.activeWorkshop = nil; self.workshopGameName = nil }
                else { self.running = false; self.gameRunning = false; self.gameSessionPath = nil; self.active = nil }
                self.status = process.terminationStatus == 0 ? "\(title) finished." : "\(title) failed (exit \(process.terminationStatus))."
                self.output += "\n\(self.status)\n"
            }
        }
        do { try process.run() } catch {
            pipe.fileHandleForReading.readabilityHandler = nil
            if kind == .capture { activeCapture = nil; captureRunning = false }
            else if kind == .workshop { activeWorkshop = nil; workshopRunning = false; workshopGameName = nil }
            else { active = nil; running = false; gameRunning = false; gameSessionPath = nil }
            status = "Could not start \(title): \(error.localizedDescription)"; output += status
        }
    }
    func workshopArguments(for game: Game) -> [String] {
        ["--workshop", game.id, "--scale", String(scale)]
    }
    func openWorkshop(for game: Game) {
        if workshopRunning { workshopAlreadyOpen = true; return }
        recheckRequirements()
        guard !busy, checks.workshop.isEmpty else { return }
        guard let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas").path,
              FileManager.default.isExecutableFile(atPath: executable) else {
            status = "The bundled Workshop executable is unavailable. Reinstall the app."
            output = status; showOutput = true; return
        }
        let args = workshopArguments(for: game)
        workshopGameName = game.name
        run("Workshop", executable, args, kind: .workshop)
    }
    func startGame() {
        guard let rom, romValid, let game = selected else { return }
        recheckRequirements()
        guard checks.live.isEmpty else { gameSheet = false; return }
        var args = ["scripts/run-game-macos.sh", rom.path, "--expected-profile", game.id, "--game-scale", String(scale)]
        if let save { args += ["--save", save.path] }
        gameSheet = false; run("Game session", "/bin/bash", args, kind: .game)
    }
    func captureMacArguments() -> [String] {
        var args = ["scripts/screenshot-retroarch-and-canvas-macos.sh"]
        if gameRunning, let gameSessionPath { args.append(gameSessionPath) }
        return args
    }
    func captureMac() {
        let args = captureMacArguments()
        captureSheet = false; run("Capture Mac screens", "/bin/bash", args, kind: .capture)
    }
    func deploy() {
        guard let selected, !settings.console_host.isEmpty, !remoteROM.isEmpty else { return }
        var args = ["scripts/deploy-console.py", "--host", settings.console_host, "--game", selected.id, "--rom", remoteROM]
        if buildBeforeDeploy { args.append("--build") }
        deploySheet = false; run("Deploy to console", "/usr/bin/python3", args)
    }
}

struct ContentView: View {
    @StateObject private var model = Center()
    @StateObject private var validation = LayoutValidation()
    @Environment(\.scenePhase) private var scenePhase
    var body: some View {
        NavigationSplitView {
            VStack(alignment: .leading, spacing: 10) {
                HStack { Text("GAMES").font(.caption.weight(.semibold)).foregroundStyle(.secondary); Spacer(); Button(action: { if let root = model.root { model.load(root) } }) { Image(systemName: "arrow.clockwise") }.help("Refresh games").disabled(model.root == nil) }
                List(model.filteredGames, selection: $model.selected) { game in
                    HStack(spacing: 10) {
                        GameBadge(initials: game.initials)
                        VStack(alignment: .leading, spacing: 3) { Text(game.name).fontWeight(.medium); Text(game.system).font(.caption).foregroundStyle(.secondary) }
                    }.padding(.vertical, 3).tag(game)
                }.listStyle(.sidebar).onChange(of: model.selected) { model.recheckRequirements(); validation.select(workspace: model.root, game: model.selected) }
                Divider()
                Picker("System", selection: $model.systemFilter) {
                    Text("All Systems").tag("All Systems")
                    Text("SNES").tag("SNES")
                    Text("GBA").tag("GBA")
                }.labelsHidden().onChange(of: model.systemFilter) { model.applySystemFilter() }
                Button(action: model.showSettings) { Label("Settings…", systemImage: "gearshape") }.buttonStyle(.plain).disabled(model.busy)
            }.padding(12).navigationSplitViewColumnWidth(min: 190, ideal: 225)
        } detail: {
            if let game = model.selected, model.root != nil { gameView(game) }
            else { VStack(spacing: 14) { Image(systemName: "gamecontroller").font(.largeTitle).foregroundStyle(.secondary); Text("Retro Canvas Command Center").font(.title2.bold()); Text(model.status).foregroundStyle(.secondary); Button("Choose Workspace…", action: model.chooseProject) }.frame(maxWidth: .infinity, maxHeight: .infinity) }
        }
        .frame(minWidth: 830, minHeight: 640)
        .sheet(isPresented: $model.gameSheet) { gameDialog }
        .sheet(isPresented: $model.deploySheet) { deployDialog }
        .sheet(isPresented: $model.captureSheet) { captureDialog }
        .sheet(isPresented: $model.settingsSheet) { settingsDialog }
        .onAppear { model.prepareInitialWorkspace(); validation.select(workspace: model.root, game: model.selected) }
        .onChange(of: model.root) { validation.select(workspace: model.root, game: model.selected) }
        .onChange(of: scenePhase) { if scenePhase == .active { model.recheckRequirements(); validation.validateNow() } }
        .alert("Workshop Already Open", isPresented: $model.workshopAlreadyOpen) { Button("OK", role: .cancel) {} } message: { Text("Close the current Workshop before opening another one.") }
    }
    func gameView(_ game: Game) -> some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 22) {
                HStack { Text("GAMES / \(game.name.uppercased())").font(.caption.weight(.semibold)).foregroundStyle(.secondary); Spacer(); Button("Change Workspace…", action: model.chooseProject).disabled(model.busy || model.workshopRunning) }
                HStack(alignment: .top) { VStack(alignment: .leading, spacing: 5) { Text(game.system).font(.caption.weight(.semibold)).foregroundStyle(.secondary); Text(game.name).font(.largeTitle.bold()); Text("Design, preview, and validate this game’s panel.").foregroundStyle(.secondary) }; Spacer(); Text(game.id == "snes-yoshis-island" ? "Simulation only" : "Preview available").font(.caption).padding(8).background(.quaternary, in: Capsule()) }
                if !model.setupIssues.isEmpty {
                    VStack(alignment: .leading, spacing: 8) {
                        Label("Some features need attention", systemImage: "exclamationmark.triangle.fill").font(.headline)
                        ForEach(model.setupIssues) { issue in Text("• \(issue.message)").font(.callout).fixedSize(horizontal: false, vertical: true) }
                        HStack { Button("Settings…", action: model.showSettings).disabled(model.busy); Button("Recheck") { model.recheckRequirements() } }
                    }.padding(14).frame(maxWidth: .infinity, alignment: .leading).background(Color.orange.opacity(0.12), in: RoundedRectangle(cornerRadius: 10))
                }
                HStack(spacing: 24) {
                    GameArtwork(gameID: game.id)
                        .frame(width: 160, height: 110)
                    VStack(alignment: .leading, spacing: 9) { Text("WORKSHOP").font(.caption.weight(.semibold)).foregroundStyle(.secondary); Text("Preview your layout").font(.title3.bold()); Text("Preview the panel with simulated data. Saved changes appear automatically.").foregroundStyle(.secondary); HStack { Button("Open Workshop") { model.openWorkshop(for: game) }.buttonStyle(.borderedProminent).disabled(!model.workshopRunning && (model.busy || !model.checks.workshop.isEmpty)); Text("No ROM required").font(.caption).foregroundStyle(.secondary); Spacer(); Picker("Scale", selection: $model.scale) { ForEach(1...6, id: \.self) { Text("\($0)×").tag($0) } }.frame(width: 115) } }
                }.padding(20).background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 12))
                if model.workshopRunning {
                    Label("Workshop open: \(model.workshopGameName ?? "Game")", systemImage: "macwindow").font(.caption).foregroundStyle(.secondary)
                }
                DisclosureGroup {
                    VStack(alignment: .leading, spacing: 10) {
                        if let date = validation.checkedAt { Text("Last checked: \(date.formatted(date: .omitted, time: .shortened))").font(.caption).foregroundStyle(.secondary) }
                        Text(validation.details.isEmpty ? "No validation report yet." : validation.details).font(.system(.caption, design: .monospaced)).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading)
                        Button("Validate now") { validation.validateNow() }
                    }.padding(.top, 8)
                } label: {
                    switch validation.state {
                    case .waiting: Label("Waiting to validate", systemImage: "clock")
                    case .validating: Label("Validating layout…", systemImage: "hourglass")
                    case .valid: Label("Layout valid", systemImage: "checkmark.circle.fill").foregroundStyle(.green)
                    case .issues: Label("Layout issues found", systemImage: "exclamationmark.triangle.fill").foregroundStyle(.orange)
                    case .unavailable: Label("Validation unavailable", systemImage: "exclamationmark.circle.fill").foregroundStyle(.orange)
                    }
                }
                Text("Game tools").font(.headline)
                LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 10) {
                    Menu { Button("Show game folder") { model.reveal("profile/\(game.folder)") }; Button("Open layout.json") { model.openFile("profile/\(game.layout)") }; Button("Open components.json") { model.openFile("profile/\(game.folder)/components.json") }; Button("Open sample data") { model.openFile("workshop/sample-data/\(game.system.lowercased())/\(game.id).json") } } label: { tile("Open files", "Layout, components, and images", "folder") }.menuStyle(.borderlessButton)
                    Button { model.rom = nil; model.romValid = false; model.romChecking = false; model.romStatus = ""; model.save = nil; model.gameSheet = true } label: { tile("Test with game", "Choose a ROM and optional save", "play.circle") }.buttonStyle(.plain).disabled(model.busy || !model.checks.live.isEmpty)
                    Button { model.captureSheet = true } label: { tile("Capture screens", "Capture a running session", "camera") }.buttonStyle(.plain).disabled(!model.canCapture || (!model.checks.captureMac.isEmpty && !model.checks.captureConsole.isEmpty))
                }
                DisclosureGroup("Developer tools") {
                    VStack(alignment: .leading, spacing: 10) {
                        HStack { Button("Build Mac") { model.run("Build Mac", "/bin/bash", ["scripts/build-macos.sh"]) }; Button("Build app only") { model.run("Build app", "/bin/bash", ["scripts/build-macos.sh", "--app-only"]) }; Button("Run tests") { model.run("Tests", "/usr/bin/env", ["ctest", "--test-dir", "build/native", "--output-on-failure"]) }; Button("Validate all layouts") { model.run("Validate all layouts", "/bin/bash", ["scripts/validate-layouts.sh"]) } }
                        HStack { Button("Build console") { model.run("Build console", "/bin/bash", ["scripts/build-rocknix-local.sh"]) }; Button("Deploy to console…") { model.deploySheet = true }; Button("List old sessions") { model.run("List sessions", "/usr/bin/python3", ["scripts/internal/clean_runs.py"]) } }
                    }.padding(.top, 10).disabled(model.busy)
                }
                Divider()
                HStack { if model.busy { ProgressView().controlSize(.small) }; Text(model.status).font(.caption).foregroundStyle(.secondary); Spacer(); Button(model.showOutput ? "Hide Output" : "Show Output") { model.showOutput.toggle() } }
                if model.showOutput { ScrollView { Text(model.output.isEmpty ? "No output yet." : model.output).font(.system(.caption, design: .monospaced)).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading) }.frame(minHeight: 100, maxHeight: 230).padding(10).background(.quaternary.opacity(0.5), in: RoundedRectangle(cornerRadius: 8)) }
            }.padding(28)
        }
    }
    func tile(_ title: String, _ subtitle: String, _ icon: String) -> some View {
        HStack(spacing: 12) { Image(systemName: icon).font(.title3).foregroundStyle(.tint).frame(width: 34, height: 34).background(.quaternary, in: RoundedRectangle(cornerRadius: 7)); VStack(alignment: .leading, spacing: 3) { Text(title).fontWeight(.semibold); Text(subtitle).font(.caption).foregroundStyle(.secondary) }; Spacer(); Image(systemName: "chevron.right").foregroundStyle(.secondary) }.padding(12).frame(maxWidth: .infinity, minHeight: 66, alignment: .leading).background(.quaternary.opacity(0.35), in: RoundedRectangle(cornerRadius: 8))
    }
    var gameDialog: some View {
        VStack(alignment: .leading, spacing: 15) { Text("Test with game").font(.title2.bold()); Text("Choose a ROM for the selected game. The original save is not modified.").foregroundStyle(.secondary); HStack { Button("Choose ROM…") { model.chooseFile("Choose a supported ROM") }; Text(model.rom?.lastPathComponent ?? "No ROM selected").lineLimit(1) }; if !model.romStatus.isEmpty { Label(model.romStatus, systemImage: model.romValid ? "checkmark.circle" : (model.romChecking ? "hourglass" : "exclamationmark.triangle.fill")).foregroundStyle(model.romValid ? Color.green : (model.romChecking ? Color.secondary : Color.orange)).fixedSize(horizontal: false, vertical: true) }; HStack { Button("Choose Save…") { model.chooseFile("Choose a save", intoSave: true) }; Text(model.save?.lastPathComponent ?? "Optional").lineLimit(1); if model.save != nil { Button("Clear") { model.save = nil } } }; Picker("Game scale", selection: $model.scale) { ForEach(1...6, id: \.self) { Text("\($0)×").tag($0) } }; HStack { Spacer(); Button("Cancel") { model.gameSheet = false }; Button("Start") { model.startGame() }.keyboardShortcut(.defaultAction).disabled(!model.romValid || model.romChecking) } }.padding(24).frame(width: 500)
    }
    var deployDialog: some View {
        VStack(alignment: .leading, spacing: 15) { Text("Deploy to console").font(.title2.bold()); Text("Deploys a separate test Port for the selected game.").foregroundStyle(.secondary); Text("Console: \(model.settings.console_host)"); TextField("ROM path on console", text: $model.remoteROM); Toggle("Build console executable first", isOn: $model.buildBeforeDeploy); HStack { Spacer(); Button("Cancel") { model.deploySheet = false }; Button("Deploy") { model.deploy() }.disabled(model.remoteROM.isEmpty) } }.padding(24).frame(width: 500)
    }
    var captureDialog: some View {
        VStack(alignment: .leading, spacing: 15) { Text("Capture screens").font(.title2.bold()); Text("Capture an existing Mac session or the connected console.").foregroundStyle(.secondary); Text("Console: \(model.settings.console_host)"); Text("Save to: \(model.settings.screenshots)").font(.caption).textSelection(.enabled); HStack { Button("Capture Mac") { model.captureMac() }.disabled(!model.checks.captureMac.isEmpty); Button("Capture Console") { model.captureSheet = false; model.run("Capture console screens", "/bin/bash", ["scripts/screenshot-rgdsplus.sh"], kind: .capture) }.disabled(!model.checks.captureConsole.isEmpty); Spacer(); Button("Cancel") { model.captureSheet = false } } }.padding(24).frame(width: 500)
    }
    func settingsRow(_ label: String, _ key: WritableKeyPath<AppSettings, String>, file: Bool = false) -> some View {
        HStack { Text(label).frame(width: 125, alignment: .leading); TextField(label, text: Binding(get: { model.editingSettings[keyPath: key] }, set: { model.editingSettings[keyPath: key] = $0 })).textFieldStyle(.roundedBorder); Button("Choose…") { model.pickSetting(key, file: file) } }
    }
    var settingsDialog: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Settings").font(.title2.bold())
            Text("These settings are shared with the command-line tools. Changing a folder does not move existing files.").foregroundStyle(.secondary)
            settingsRow("Workspace", \.workspace)
            settingsRow("Test sessions", \.test_sessions)
            settingsRow("Screenshots", \.screenshots)
            settingsRow("RetroArch", \.retroarch, file: true)
            settingsRow("RetroArch cores", \.retroarch_cores)
            HStack { Text("Console host").frame(width: 125, alignment: .leading); TextField("Console host", text: $model.editingSettings.console_host).textFieldStyle(.roundedBorder) }
            if !model.settingsError.isEmpty { Text(model.settingsError).foregroundStyle(.red).font(.caption) }
            HStack { Button("Restore Defaults") { model.editingSettings = .defaults }; Spacer(); Button("Cancel") { model.settingsSheet = false }; Button("Save") { model.saveSettings() }.keyboardShortcut(.defaultAction) }
        }.padding(24).frame(width: 720)
    }
}
final class AppDelegate: NSObject, NSApplicationDelegate {
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }
}

#if !COMMAND_CENTER_TESTING
@main struct RetroCanvasCommandCenterApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) private var appDelegate
    var body: some Scene { WindowGroup("Retro Canvas Command Center") { ContentView().tint(retroAccent) }.defaultSize(width: 1060, height: 760) }
}

#endif
