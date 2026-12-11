import Foundation

final class FailingMoveFileManager: FileManager {
    private var moves = 0
    private let failAt: Int

    init(failAt: Int) {
        self.failAt = failAt
        super.init()
    }

    override func moveItem(at srcURL: URL, to dstURL: URL) throws {
        moves += 1
        if moves == failAt { throw CocoaError(.fileWriteUnknown) }
        try super.moveItem(at: srcURL, to: dstURL)
    }
}

@main struct WorkspaceManagerTests {
    static func main() throws {
        let fm = FileManager.default
        let temporary = fm.temporaryDirectory.appendingPathComponent(
            "workspace-test-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: temporary) }
        let template = temporary.appendingPathComponent("template")
        let workspace = temporary.appendingPathComponent("workspace")
        try fm.createDirectory(at: template, withIntermediateDirectories: true)
        for name in WorkspaceManager.managed {
            let url = template.appendingPathComponent(name)
            try fm.createDirectory(at: url, withIntermediateDirectories: true)
        }
        try Data("{}".utf8).write(to: template.appendingPathComponent("profile/index.json"))
        let zip = temporary.appendingPathComponent("template.zip")
        let zipProcess = Process()
        zipProcess.executableURL = URL(fileURLWithPath: "/usr/bin/ditto")
        zipProcess.arguments = ["-c", "-k", template.path, zip.path]
        try zipProcess.run()
        zipProcess.waitUntilExit()
        precondition(zipProcess.terminationStatus == 0)
        let identifier = try WorkspaceManager.contentID(at: template)
        let archived = WorkspaceManager(template: zip, content: identifier)
        let fromArchive = temporary.appendingPathComponent("from-archive")
        try archived.install(at: fromArchive)
        guard case .current = try archived.state(at: fromArchive) else {
            fatalError("archive installation")
        }
        let rejected = WorkspaceManager(template: zip, content: String(repeating: "0", count: 64))
        do {
            try rejected.install(at: temporary.appendingPathComponent("bad"))
            fatalError("invalid archive content accepted")
        } catch {}
        try archived.dismissUpdate(at: fromArchive)
        precondition(archived.updateDismissed(at: fromArchive))
        try archived.install(at: fromArchive)
        precondition(!archived.updateDismissed(at: fromArchive))
        let first = WorkspaceManager(template: template, content: "first")
        guard case .empty = try first.state(at: workspace) else { fatalError("new workspace") }
        try first.install(at: workspace)
        guard case .current = try first.state(at: workspace) else { fatalError("marker") }
        let legacyFolders = ["scripts", "src", "third_party", "tools", "tests"]
        let initialItems = try Set(fm.contentsOfDirectory(atPath: workspace.path))
        precondition(initialItems == Set(["profile", "sample-data", WorkspaceManager.markerName]))
        for folder in legacyFolders {
            try fm.createDirectory(
                at: workspace.appendingPathComponent(folder), withIntermediateDirectories: true)
            try Data("legacy".utf8).write(to: workspace.appendingPathComponent("\(folder)/keep"))
        }
        let layout = workspace.appendingPathComponent("profile/user-layout.json")
        try Data("my work".utf8).write(to: layout)
        try Data("custom lua".utf8).write(
            to: workspace.appendingPathComponent("profile/custom.lua"))
        try Data("custom image".utf8).write(
            to: workspace.appendingPathComponent("profile/image.png"))
        try Data("custom sample".utf8).write(
            to: workspace.appendingPathComponent("sample-data/custom.json"))
        try fm.createDirectory(
            at: workspace.appendingPathComponent("workshop/sample-data"),
            withIntermediateDirectories: true)
        try Data("legacy sample".utf8).write(
            to: workspace.appendingPathComponent("workshop/sample-data/legacy.json"))
        try Data("unrelated".utf8).write(to: workspace.appendingPathComponent("workshop/keep.txt"))
        try Data("custom cmake".utf8).write(to: workspace.appendingPathComponent("CMakeLists.txt"))
        let screenshots = workspace.appendingPathComponent("screenshots")
        try fm.createDirectory(at: screenshots, withIntermediateDirectories: true)
        try Data("capture".utf8).write(to: screenshots.appendingPathComponent("shot.png"))
        let unrelated = workspace.appendingPathComponent("other-files")
        try fm.createDirectory(at: unrelated, withIntermediateDirectories: true)
        try Data("project".utf8).write(to: unrelated.appendingPathComponent("layout.json"))
        let second = WorkspaceManager(template: template, content: "second")
        guard case .updateAvailable = try second.state(at: workspace),
            fm.fileExists(atPath: layout.path)
        else { fatalError("update detection") }
        try second.install(at: workspace)
        guard case .current = try second.state(at: workspace),
            fm.fileExists(atPath: screenshots.appendingPathComponent("shot.png").path)
        else { fatalError("update or unrelated files") }
        let backupRoot = workspace.appendingPathComponent(".retro-canvas-backups")
        let backups = try fm.contentsOfDirectory(at: backupRoot, includingPropertiesForKeys: nil)
        guard backups.count == 1 else { fatalError("backup count") }
        let backup = backups[0]
        for (path, expected) in [
            ("profile/user-layout.json", "my work"), ("profile/custom.lua", "custom lua"),
            ("profile/image.png", "custom image"), ("sample-data/custom.json", "custom sample"),
            ("workshop/sample-data/legacy.json", "legacy sample"),
        ] {
            guard
                try String(contentsOf: backup.appendingPathComponent(path), encoding: .utf8)
                    == expected
            else {
                fatalError("Missing backed-up user file: \(path)")
            }
        }
        for name in legacyFolders {
            precondition(
                !fm.fileExists(atPath: backup.appendingPathComponent(name).path),
                "Development files must not be backed up")
            let contents = try String(
                contentsOf: workspace.appendingPathComponent("\(name)/keep"), encoding: .utf8)
            precondition(contents == "legacy", "Legacy files must be left untouched")
        }
        precondition(
            !fm.fileExists(atPath: backup.appendingPathComponent(WorkspaceManager.markerName).path))
        let updatedCMake = try String(
            contentsOf: workspace.appendingPathComponent("CMakeLists.txt"), encoding: .utf8)
        let savedProject = try String(
            contentsOf: unrelated.appendingPathComponent("layout.json"), encoding: .utf8)
        let unrelatedContents = try String(
            contentsOf: workspace.appendingPathComponent("workshop/keep.txt"), encoding: .utf8)
        precondition(
            updatedCMake == "custom cmake" && savedProject == "project"
                && unrelatedContents == "unrelated")
        precondition(
            !fm.fileExists(atPath: workspace.appendingPathComponent("workshop/sample-data").path))

        try Data("old cmake".utf8).write(to: workspace.appendingPathComponent("CMakeLists.txt"))
        try Data("old profile".utf8).write(
            to: workspace.appendingPathComponent("profile/custom.txt"))
        let failing = WorkspaceManager(
            template: template, content: "third", fileManager: FailingMoveFileManager(failAt: 2))
        do {
            try failing.install(at: workspace)
            fatalError("Failed update was accepted")
        } catch let error as WorkspaceInstallError {
            guard error.incomplete, let backup = error.backup else {
                fatalError("Missing partial update and backup details")
            }
            precondition(
                error.localizedDescription.contains(backup.path), "Error must identify the backup")
            let oldProfile = try String(
                contentsOf: backup.appendingPathComponent("profile/custom.txt"), encoding: .utf8)
            let newCMake = try String(
                contentsOf: workspace.appendingPathComponent("CMakeLists.txt"), encoding: .utf8)
            precondition(
                !fm.fileExists(atPath: backup.appendingPathComponent("CMakeLists.txt").path))
            precondition(oldProfile == "old profile" && newCMake == "old cmake")
            precondition(
                !fm.fileExists(atPath: workspace.appendingPathComponent("profile").path),
                "Update should not be automatically reversed")
            precondition(
                fm.fileExists(atPath: workspace.appendingPathComponent("sample-data").path))
            precondition(fm.fileExists(atPath: screenshots.appendingPathComponent("shot.png").path))
        }
        let missing = WorkspaceManager(
            template: temporary.appendingPathComponent("missing"), content: "missing")
        do {
            try missing.install(at: temporary.appendingPathComponent("not-created"))
            fatalError("Missing template was accepted")
        } catch let error as WorkspaceInstallError {
            precondition(
                !error.incomplete && error.backup == nil,
                "Early failure should not claim a partial update or backup")
        }
        let earlyWorkspace = temporary.appendingPathComponent("early-update")
        try first.install(at: earlyWorkspace)
        let failingEarly = WorkspaceManager(
            template: template, content: "second", fileManager: FailingMoveFileManager(failAt: 1))
        do {
            try failingEarly.install(at: earlyWorkspace)
            fatalError("Failed update was accepted")
        } catch let error as WorkspaceInstallError {
            precondition(
                !error.incomplete && error.backup == nil,
                "A failed first move must not claim a partial update")
            precondition(
                fm.fileExists(
                    atPath: earlyWorkspace.appendingPathComponent("profile/index.json").path))
        }
        let fresh = temporary.appendingPathComponent("partial-new")
        let failingFresh = WorkspaceManager(
            template: template, content: "first", fileManager: FailingMoveFileManager(failAt: 2))
        do {
            try failingFresh.install(at: fresh)
            fatalError("Failed new installation was accepted")
        } catch let error as WorkspaceInstallError {
            precondition(
                error.incomplete && error.backup == nil,
                "Partial new installation should not claim a backup")
            precondition(
                fm.fileExists(atPath: fresh.appendingPathComponent("profile/index.json").path))
            precondition(error.localizedDescription.contains("No previous files were backed up"))
        }
        let other = temporary.appendingPathComponent("other")
        try fm.createDirectory(at: other, withIntermediateDirectories: true)
        try Data("existing".utf8).write(to: other.appendingPathComponent("file"))
        guard case .unrecognized = try first.state(at: other) else { fatalError("unrecognized") }
        print("Workspace initialization and updates OK")
    }
}
