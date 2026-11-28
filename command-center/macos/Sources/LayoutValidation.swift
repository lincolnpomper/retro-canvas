import Foundation
import CoreServices

// FSEvents watches recursively, including atomic replacement of files by editors.
final class WorkspaceChanges {
    private var stream: FSEventStreamRef?
    private let relevant: [String]
    private let onChange: () -> Void
    init?(workspace: URL, gameFolder: String, onChange: @escaping () -> Void) {
        let root = workspace.resolvingSymlinksInPath().standardizedFileURL.path
        relevant = ["profile/\(gameFolder)", "profile/shared", "profile/index.json", "workshop/sample-data", "scripts/validate-layouts.sh", "scripts/internal/validate_layouts.py", "scripts/internal/settings.py"].map { root + "/" + $0 }
        self.onChange = onChange
        var context = FSEventStreamContext(version: 0, info: Unmanaged.passUnretained(self).toOpaque(), retain: nil, release: nil, copyDescription: nil)
        let callback: FSEventStreamCallback = { _, info, count, paths, flags, _ in
            guard let info else { return }
            let watcher = Unmanaged<WorkspaceChanges>.fromOpaque(info).takeUnretainedValue()
            let eventPaths = unsafeBitCast(paths, to: CFArray.self) as! [String]
            for i in 0..<count {
                let mustRescan = flags[i] & UInt32(kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagUserDropped | kFSEventStreamEventFlagKernelDropped | kFSEventStreamEventFlagRootChanged) != 0
                let path = URL(fileURLWithPath: eventPaths[i]).resolvingSymlinksInPath().standardizedFileURL.path
                if mustRescan || watcher.relevant.contains(where: { path == $0 || path.hasPrefix($0 + "/") || $0.hasPrefix(path + "/") }) {
                    watcher.onChange(); break
                }
            }
        }
        let options = FSEventStreamCreateFlags(kFSEventStreamCreateFlagUseCFTypes | kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagWatchRoot)
        guard let created = FSEventStreamCreate(nil, callback, &context, [root] as CFArray, FSEventStreamEventId(kFSEventStreamEventIdSinceNow), 0.2, options) else { return nil }
        stream = created
        FSEventStreamSetDispatchQueue(created, DispatchQueue.main)
        guard FSEventStreamStart(created) else { FSEventStreamInvalidate(created); FSEventStreamRelease(created); stream = nil; return nil }
    }
    deinit {
        if let stream { FSEventStreamStop(stream); FSEventStreamInvalidate(stream); FSEventStreamRelease(stream) }
    }
}

@MainActor final class LayoutValidation: ObservableObject {
    enum State { case waiting, validating, valid, issues, unavailable }
    @Published var state: State = .waiting
    @Published var details = ""
    @Published var checkedAt: Date?
    private var watcher: WorkspaceChanges?
    private var pending: DispatchWorkItem?
    private var process: Process?
    private var generation = UUID()
    private var workspace: URL?
    private var game: Game?
    private var monitoring = false

    func select(workspace: URL?, game: Game?) {
        pending?.cancel(); generation = UUID()
        if let process, process.isRunning { process.terminate() }
        process = nil; watcher = nil
        self.workspace = workspace; self.game = game; checkedAt = nil; details = ""
        guard let workspace, let game else { state = .waiting; return }
        watcher = WorkspaceChanges(workspace: workspace, gameFolder: game.folder) { [weak self] in
            self?.schedule()
        }
        monitoring = watcher != nil
        validateNow()
    }
    func schedule() {
        generation = UUID()
        if let process, process.isRunning { process.terminate() }
        process = nil
        state = .waiting; details = "Files changed. Validation will run shortly."
        pending?.cancel()
        let work = DispatchWorkItem { [weak self] in self?.validateNow() }
        pending = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 1, execute: work)
    }
    func validateNow() {
        pending?.cancel()
        guard let workspace, let game else { state = .waiting; return }
        generation = UUID(); let current = generation
        if let process, process.isRunning { process.terminate() }
        let task = Process(); self.process = task
        task.executableURL = URL(fileURLWithPath: "/bin/bash")
        task.arguments = ["scripts/validate-layouts.sh", "profile/\(game.layout)"]
        task.currentDirectoryURL = workspace
        var environment = ProcessInfo.processInfo.environment
        environment["PATH"] = "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:" + (environment["PATH"] ?? "")
        task.environment = environment
        let temporary = FileManager.default.temporaryDirectory.appendingPathComponent("rc-validation-\(UUID().uuidString)")
        guard FileManager.default.createFile(atPath: temporary.path, contents: nil), let output = try? FileHandle(forWritingTo: temporary) else {
            state = .unavailable; details = "Could not prepare validation output."; return
        }
        task.standardOutput = output; task.standardError = output
        state = .validating; details = "Validating layout…"
        task.terminationHandler = { [weak self] completed in
            try? output.close()
            let text = (try? String(contentsOf: temporary, encoding: .utf8)) ?? ""
            try? FileManager.default.removeItem(at: temporary)
            Task { @MainActor [weak self] in
                guard let self, self.generation == current else { return }
                self.process = nil; self.checkedAt = Date()
                self.details = text.isEmpty ? "Validation ended without a report." : text
                if !self.monitoring {
                    self.state = .unavailable
                    self.details = "Automatic monitoring is unavailable. Use Validate now to check again.\n\n" + self.details
                } else if completed.terminationReason != .exit || completed.terminationStatus > 2 {
                    self.state = .unavailable
                } else {
                    self.state = completed.terminationStatus == 0 ? .valid : .issues
                }
            }
        }
        do { try task.run() }
        catch { try? output.close(); try? FileManager.default.removeItem(at: temporary); process = nil; state = .unavailable; details = "Could not start validation: \(error.localizedDescription)" }
    }
}
