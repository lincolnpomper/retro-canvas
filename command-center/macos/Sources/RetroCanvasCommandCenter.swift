import AppKit
import SwiftUI

private let retroAccent = Color(
    nsColor: NSColor(name: nil) { appearance in
        let dark = appearance.bestMatch(from: [.darkAqua, .aqua]) == .darkAqua
        return dark
            ? NSColor(red: 0.74, green: 0.68, blue: 0.93, alpha: 1)
            : NSColor(red: 0.34, green: 0.27, blue: 0.56, alpha: 1)
    })

private final class ProcessOutputBuffer: @unchecked Sendable {
    private let lock = NSLock()
    private var data = Data()
    func append(_ value: Data) {
        lock.lock()
        data.append(value)
        lock.unlock()
    }
    func text() -> String {
        lock.lock()
        defer { lock.unlock() }
        return String(decoding: data, as: UTF8.self)
    }
}

@MainActor final class Center: ObservableObject {
    @Published var root: URL?
    @Published var games: [Game] = []
    @Published var selected: Game?
    @Published var systemFilter = "All Systems"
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
    var canCapture: Bool {
        !captureRunning && (!running || (gameRunning && gameSessionPath != nil))
    }
    var canCaptureMac: Bool {
        canCapture && gameRunning && gameSessionPath != nil && checks.captureMac.isEmpty
    }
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
    @Published var settingsTab = 0
    @Published var settingsError = ""
    @Published var integrationStatusRevision = 0
    @Published var integrationStatusHost = ""
    @Published var checks = RuntimeChecks()
    @Published var checkedGame: Game?
    @Published var catalogCheckError: String?
    @Published var catalogWarningsByGame: [String: [CatalogWarning]] = [:]
    @Published var rom: URL?
    @Published var romStatus = ""
    @Published var romValid = false
    @Published var romChecking = false
    var romCheckID = UUID()
    @Published var save: URL?
    @Published var scale = 2
    @Published var testScale = 2
    @Published var savedTestPreference: GameTestPreference?
    @Published var gameSettingsError = ""
    var testPreferences = GameTestPreferences()
    @Published var remoteROM = ""
    @Published var selectedConsoleHost = ""
    @Published var captureConsoleHost = ""
    @Published var remoteSave = ""
    @Published var deploySettingsError = ""
    var consoleDeployPreferences = ConsoleDeployPreferences()
    private var active: Process?
    private var activeCapture: Process?
    private var activeWorkshop: Process?
    private var gameOutputBuffer = Data()
    private func displayLine(_ line: String) -> String {
        guard let data = line.data(using: .utf8),
            let event = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any],
            event["version"] as? Int == 1,
            let type = event["event"] as? String
        else { return line }
        if type == "session_started", let path = event["path"] as? String, path.hasPrefix("/") {
            gameSessionPath = path
            return L("events.session_started", ["path": path])
        }
        if type == "capture_complete", let top = event["top"] as? String,
            let bottom = event["bottom"] as? String
        {
            return L("events.capture_complete", ["top": top, "bottom": bottom])
        }
        if type == "error", let detail = event["detail"] as? String {
            return L("events.error", ["detail": detail])
        }
        return line
    }
    private func appendGameOutput(_ data: Data, finish: Bool = false) {
        gameOutputBuffer.append(data)
        while let end = gameOutputBuffer.firstIndex(of: 10) {
            let line = String(decoding: gameOutputBuffer[..<end], as: UTF8.self)
            gameOutputBuffer.removeSubrange(...end)
            output += displayLine(line) + "\n"
        }
        if finish && !gameOutputBuffer.isEmpty {
            output += displayLine(String(decoding: gameOutputBuffer, as: UTF8.self))
            gameOutputBuffer.removeAll()
        }
    }
    var shouldPrepareWorkspace = true
    init(initializeWorkspace: Bool = true) {
        shouldPrepareWorkspace = initializeWorkspace
        guard initializeWorkspace else { return }
        do { settings = try AppSettings.read() } catch {
            status = L("errors.read_settings", ["error": error.localizedDescription])
            output = status
            showOutput = true
            shouldPrepareWorkspace = false
        }
    }
    func reveal(_ path: String) {
        guard let root else { return }
        let url = root.appendingPathComponent(path)
        if FileManager.default.fileExists(atPath: url.path) {
            NSWorkspace.shared.activateFileViewerSelecting([url])
        } else {
            status = L("errors.file_not_found", ["path": url.path])
        }
    }
    func openFile(_ path: String) {
        guard let root else { return }
        let url = root.appendingPathComponent(path)
        if !NSWorkspace.shared.open(url) {
            status = L("errors.open_file", ["name": url.lastPathComponent])
        }
    }
    enum TaskKind { case regular, game, capture, workshop }
    func run(
        _ title: String, _ executable: String = "/bin/bash", _ arguments: [String],
        kind: TaskKind = .regular, completion: ((Bool) -> Void)? = nil
    ) {
        guard let root else { return }
        if kind == .capture {
            guard canCapture else { return }
        } else if kind == .workshop {
            guard !workshopRunning && !busy else { return }
        } else {
            guard !busy else { return }
        }
        let process = Process()
        process.executableURL = URL(fileURLWithPath: executable)
        process.arguments = arguments
        process.currentDirectoryURL = root
        var env = ProcessInfo.processInfo.environment
        env["PATH"] =
            "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:" + (env["PATH"] ?? "")
        process.environment = env
        let pipe = Pipe()
        process.standardOutput = pipe
        process.standardError = pipe
        let processOutput = ProcessOutputBuffer()
        let screenshotsDirectory = settings.screenshots
        if busy || workshopRunning { output += "\n\(title)\n\n" } else { output = "\(title)\n\n" }
        status = L("status.running", ["title": title])
        showOutput = true
        if kind == .capture {
            captureRunning = true
            activeCapture = process
        } else if kind == .workshop {
            workshopRunning = true
            activeWorkshop = process
        } else {
            running = true
            gameRunning = kind == .game
            gameSessionPath = nil
            gameOutputBuffer = Data()
            active = process
        }
        pipe.fileHandleForReading.readabilityHandler = { [weak self] handle in
            let data = handle.availableData
            guard !data.isEmpty else { return }
            if kind == .capture { processOutput.append(data) }
            Task { @MainActor in
                guard let self else { return }
                if kind == .game {
                    self.appendGameOutput(data)
                } else if kind != .capture {
                    self.output += String(decoding: data, as: UTF8.self)
                }
            }
        }
        process.terminationHandler = { [weak self] process in
            pipe.fileHandleForReading.readabilityHandler = nil
            let rest = pipe.fileHandleForReading.readDataToEndOfFile()
            if kind == .capture { processOutput.append(rest) }
            let capturedOutput = processOutput.text()
            Task { @MainActor in
                guard let self else { return }
                if kind == .game {
                    self.appendGameOutput(rest, finish: true)
                } else if kind == .capture {
                    self.output += capturedOutput.components(separatedBy: "\n").map {
                        self.displayLine($0)
                    }.joined(separator: "\n")
                } else if let text = String(data: rest, encoding: .utf8) {
                    self.output += text
                }
                if kind == .capture {
                    self.captureRunning = false
                    self.activeCapture = nil
                    if process.terminationStatus == 0 {
                        self.captureResult = CaptureResult.fromOutput(
                            capturedOutput, directory: screenshotsDirectory)
                    }
                } else if kind == .workshop {
                    self.workshopRunning = false
                    self.activeWorkshop = nil
                    self.workshopGameName = nil
                } else {
                    self.running = false
                    self.gameRunning = false
                    self.gameSessionPath = nil
                    self.active = nil
                }
                self.status =
                    process.terminationStatus == 0
                    ? L("status.finished", ["title": title])
                    : L(
                        "status.failed",
                        ["title": title, "code": String(process.terminationStatus)])
                self.output += "\n\(self.status)\n"
                completion?(process.terminationStatus == 0)
            }
        }
        do { try process.run() } catch {
            pipe.fileHandleForReading.readabilityHandler = nil
            if kind == .capture {
                activeCapture = nil
                captureRunning = false
            } else if kind == .workshop {
                activeWorkshop = nil
                workshopRunning = false
                workshopGameName = nil
            } else {
                active = nil
                running = false
                gameRunning = false
                gameSessionPath = nil
            }
            status = L(
                "errors.start_process", ["title": title, "error": error.localizedDescription])
            output += status
            completion?(false)
        }
    }

}

private struct OpenSettingsKey: FocusedValueKey {
    typealias Value = () -> Void
}

extension FocusedValues {
    fileprivate var openCommandCenterSettings: (() -> Void)? {
        get { self[OpenSettingsKey.self] }
        set { self[OpenSettingsKey.self] = newValue }
    }
}

private struct CommandCenterSettingsCommands: Commands {
    @FocusedValue(\.openCommandCenterSettings) private var openSettings

    var body: some Commands {
        CommandGroup(replacing: .appInfo) {
            Button(L("about.title")) {
                let credits = NSMutableAttributedString(string: "\(L("about.credit"))\n")
                for (key, url) in [
                    ("about.project", "https://github.com/lincolnpomper/retro-canvas"),
                    (
                        "about.license",
                        "https://github.com/lincolnpomper/retro-canvas/blob/main/LICENSE.md"
                    ),
                ] {
                    credits.append(
                        NSAttributedString(
                            string: "\(L(key))\n", attributes: [.link: URL(string: url)!]))
                }
                NSApplication.shared.orderFrontStandardAboutPanel(options: [.credits: credits])
                NSApplication.shared.activate(ignoringOtherApps: true)
            }
        }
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
                HStack {
                    Text(L("ui.games")).font(.caption.weight(.semibold)).foregroundStyle(.secondary)
                    Spacer()
                    Button(action: { if let root = model.root { model.load(root) } }) {
                        Image(systemName: "arrow.clockwise")
                    }.help(L("ui.refresh_games")).disabled(model.root == nil)
                }
                GameCatalogList(model: model, editingProfile: workshop.editor?.profile)
                    // Closing the editor first lets it confirm discarding unsaved edits.
                    .disabled(workshop.editor != nil)
                    .help(workshop.editor != nil ? L("workshop.close_to_switch_games") : "")
                    .onChange(of: model.selected) {
                        if workshop.editor?.profile != model.selected?.id { workshop.editor = nil }
                        model.loadGameTestPreference()
                        model.recheckRequirements()
                        validation.select(workspace: model.root, game: model.selected)
                    }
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
                    GameDetailView(
                        model: model, validation: validation, workshop: workshop, game: game,
                        detailWidth: geometry.size.width,
                        showsWorkshopArtwork: geometry.size.width >= 640)
                }
                .ignoresSafeArea(.container, edges: .top)
            } else {
                VStack(spacing: 14) {
                    Image(systemName: "gamecontroller").font(.largeTitle).foregroundStyle(
                        .secondary)
                    Text(L("ui.retro_canvas_command_center")).font(.title2.bold())
                    Text(model.root == nil ? model.status : L("ui.select_game_help"))
                        .foregroundStyle(.secondary)
                    if model.root == nil {
                        Button(L("ui.choose_workspace"), action: model.chooseProject)
                    }
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }
        .frame(minWidth: 760, minHeight: 640)
        .focusedSceneValue(\.openCommandCenterSettings, settingsAction)
        .sheet(isPresented: $model.gameSheet) { GameSessionView(model: model) }
        .sheet(isPresented: $model.deploySheet) { DeployView(model: model) }
        .sheet(isPresented: $model.captureSheet) { CaptureView(model: model) }
        .sheet(item: $model.captureResult) { result in
            CaptureResultView(model: model, result: result)
        }
        .sheet(item: $model.sessionsGame) { game in SessionManagementView(model: model, game: game)
        }
        .sheet(item: $model.filesGame) { game in GameFilesView(model: model, game: game) }
        .sheet(isPresented: $model.settingsSheet) { SettingsView(model: model) }
        .onAppear {
            model.prepareInitialWorkspace()
            model.loadGameTestPreference()
            validation.select(workspace: model.root, game: model.selected)
        }
        .onChange(of: model.root) {
            model.loadGameTestPreference()
            validation.select(workspace: model.root, game: model.selected)
        }
        .onChange(of: validation.state) {
            if validation.state == .validating { model.recheckRequirements() }
        }
        .onChange(of: scenePhase) {
            if scenePhase == .active {
                model.recheckRequirements()
                validation.validateNow()
                if !model.gameSheet { model.loadGameTestPreference() }
            }
        }
        .alert(L("ui.workshop_already_open"), isPresented: $model.workshopAlreadyOpen) {
            Button(L("ui.ok"), role: .cancel) {}
        } message: {
            Text(L("ui.close_the_current_workshop_before_opening_another_one"))
        }
    }
    private var settingsAction: (() -> Void)? {
        guard !model.busy, !model.settingsSheet, workshop.editor == nil else { return nil }
        return { model.showSettings() }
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
