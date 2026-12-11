import CoreServices
import Foundation

// FSEvents watches recursively, including atomic replacement of files by editors.
final class WorkspaceChanges {
    private var stream: FSEventStreamRef?
    private let relevant: [String]
    private let onChange: () -> Void
    init?(workspace: URL, gameFolder: String, onChange: @escaping () -> Void) {
        let root = workspace.resolvingSymlinksInPath().standardizedFileURL.path
        relevant = [
            "profile/\(gameFolder)", "profile/shared", "profile/index.json", "sample-data",
            "workshop/sample-data",
        ].map { root + "/" + $0 }
        self.onChange = onChange
        var context = FSEventStreamContext(
            version: 0, info: Unmanaged.passUnretained(self).toOpaque(), retain: nil, release: nil,
            copyDescription: nil)
        let callback: FSEventStreamCallback = { _, info, count, paths, flags, _ in
            guard let info else { return }
            let watcher = Unmanaged<WorkspaceChanges>.fromOpaque(info).takeUnretainedValue()
            let eventPaths = unsafeBitCast(paths, to: CFArray.self) as! [String]
            for i in 0..<count {
                let mustRescan =
                    flags[i]
                    & UInt32(
                        kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagUserDropped
                            | kFSEventStreamEventFlagKernelDropped
                            | kFSEventStreamEventFlagRootChanged) != 0
                let path = URL(fileURLWithPath: eventPaths[i]).resolvingSymlinksInPath()
                    .standardizedFileURL.path
                if mustRescan
                    || watcher.relevant.contains(where: {
                        path == $0 || path.hasPrefix($0 + "/") || $0.hasPrefix(path + "/")
                    })
                {
                    watcher.onChange()
                    break
                }
            }
        }
        let options = FSEventStreamCreateFlags(
            kFSEventStreamCreateFlagUseCFTypes | kFSEventStreamCreateFlagFileEvents
                | kFSEventStreamCreateFlagWatchRoot)
        guard
            let created = FSEventStreamCreate(
                nil, callback, &context, [root] as CFArray,
                FSEventStreamEventId(kFSEventStreamEventIdSinceNow), 0.2, options)
        else { return nil }
        stream = created
        FSEventStreamSetDispatchQueue(created, DispatchQueue.main)
        guard FSEventStreamStart(created) else {
            FSEventStreamInvalidate(created)
            FSEventStreamRelease(created)
            stream = nil
            return nil
        }
    }
    deinit {
        if let stream {
            FSEventStreamStop(stream)
            FSEventStreamInvalidate(stream)
            FSEventStreamRelease(stream)
        }
    }
}

@MainActor final class LayoutValidation: ObservableObject {
    enum State { case waiting, validating, valid, issues, unavailable }
    @Published var state: State = .waiting
    @Published var details = ""
    private var watcher: WorkspaceChanges?
    private var pending: DispatchWorkItem?
    private var process: Process?
    private var generation = UUID()
    private var workspace: URL?
    private var game: Game?
    private var monitoring = false
    private let executable: URL?
    init(executable: URL? = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli"))
    {
        self.executable = executable
    }

    func select(workspace: URL?, game: Game?) {
        pending?.cancel()
        generation = UUID()
        if let process, process.isRunning { process.terminate() }
        process = nil
        watcher = nil
        self.workspace = workspace
        self.game = game
        details = ""
        guard let workspace, let game, !game.layout.isEmpty else {
            state = .waiting
            return
        }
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
        state = .waiting
        details = L("validation.files_changed")
        pending?.cancel()
        let work = DispatchWorkItem { [weak self] in self?.validateNow() }
        pending = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 1, execute: work)
    }
    private static func reportText(_ text: String) -> String {
        guard let data = text.data(using: .utf8),
            let json = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any]
        else {
            return text.isEmpty ? L("validation.no_report") : text
        }
        if let error = json["error"] as? String { return L("validation.error", ["error": error]) }
        guard let reports = json["layouts"] as? [[String: Any]], let report = reports.first else {
            return text
        }
        if let error = report["error"] as? String { return L("validation.error", ["error": error]) }
        let issues = report["issues"] as? [[String: Any]] ?? []
        let allowed = report["allowed_overlaps"] as? [[String: Any]] ?? []
        var lines =
            issues.isEmpty
            ? [L("validation.passed")]
            : [L("validation.issue_count", ["count": String(issues.count)])]
        for issue in issues {
            if issue["kind"] as? String == "invalid_layout", let path = issue["path"] as? String,
                let message = issue["message"] as? String
            {
                lines.append("\(path): \(message)")
            } else if let name = issue["component"] as? String {
                lines.append(L("validation.outside", ["name": name]))
            } else if let names = issue["components"] as? [String] {
                lines.append(L("validation.overlap", ["names": names.joined(separator: " + ")]))
            }
        }
        if !allowed.isEmpty {
            lines.append(L("validation.allowed", ["count": String(allowed.count)]))
        }
        return lines.joined(separator: "\n")
    }
    func validateNow() {
        pending?.cancel()
        guard let workspace, let game, !game.layout.isEmpty else {
            state = .waiting
            return
        }
        generation = UUID()
        let current = generation
        if let process, process.isRunning { process.terminate() }
        let task = Process()
        self.process = task
        guard let executable else {
            state = .unavailable
            details = L("validation.tool_missing")
            process = nil
            return
        }
        task.executableURL = executable
        task.arguments = ["--workspace", workspace.path, "validate", game.id, "--json"]
        task.currentDirectoryURL = workspace
        var environment = ProcessInfo.processInfo.environment
        environment["PATH"] =
            "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:"
            + (environment["PATH"] ?? "")
        task.environment = environment
        let temporary = FileManager.default.temporaryDirectory.appendingPathComponent(
            "rc-validation-\(UUID().uuidString)")
        guard FileManager.default.createFile(atPath: temporary.path, contents: nil),
            let output = try? FileHandle(forWritingTo: temporary)
        else {
            state = .unavailable
            details = L("validation.output_error")
            return
        }
        task.standardOutput = output
        task.standardError = output
        state = .validating
        details = L("validation.running")
        task.terminationHandler = { [weak self] completed in
            try? output.close()
            let text = (try? String(contentsOf: temporary, encoding: .utf8)) ?? ""
            try? FileManager.default.removeItem(at: temporary)
            Task { @MainActor [weak self] in
                guard let self, self.generation == current else { return }
                self.process = nil
                self.details = Self.reportText(text)
                if !self.monitoring {
                    self.state = .unavailable
                    self.details = L("validation.monitor_unavailable") + self.details
                } else if completed.terminationReason != .exit || completed.terminationStatus > 2 {
                    self.state = .unavailable
                } else {
                    self.state = completed.terminationStatus == 0 ? .valid : .issues
                }
            }
        }
        do { try task.run() } catch {
            try? output.close()
            try? FileManager.default.removeItem(at: temporary)
            process = nil
            state = .unavailable
            details = L("validation.start_error", ["error": error.localizedDescription])
        }
    }
}
