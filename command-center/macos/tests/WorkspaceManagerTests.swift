import Foundation

@main struct WorkspaceManagerTests {
    static func main() throws {
        let fm = FileManager.default
        let temporary = fm.temporaryDirectory.appendingPathComponent("workspace-test-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: temporary) }
        let template = temporary.appendingPathComponent("template")
        let workspace = temporary.appendingPathComponent("workspace")
        try fm.createDirectory(at: template, withIntermediateDirectories: true)
        for name in WorkspaceManager.managed {
            let url = template.appendingPathComponent(name)
            if name == "CMakeLists.txt" { try Data("cmake".utf8).write(to: url) }
            else { try fm.createDirectory(at: url, withIntermediateDirectories: true) }
        }
        try Data("{}".utf8).write(to: template.appendingPathComponent("profile/index.json"))
        try Data("script".utf8).write(to: template.appendingPathComponent("scripts/workshop.sh"))
        try fm.createDirectory(at: template.appendingPathComponent("workshop/sample-data"), withIntermediateDirectories: true)
        let zip = temporary.appendingPathComponent("template.zip")
        let zipProcess = Process(); zipProcess.executableURL = URL(fileURLWithPath: "/usr/bin/ditto")
        zipProcess.arguments = ["-c", "-k", template.path, zip.path]
        try zipProcess.run(); zipProcess.waitUntilExit()
        precondition(zipProcess.terminationStatus == 0)
        let identifier = try WorkspaceManager.contentID(at: template)
        let archived = WorkspaceManager(template: zip, content: identifier)
        let fromArchive = temporary.appendingPathComponent("from-archive")
        try archived.install(at: fromArchive)
        guard case .current = try archived.state(at: fromArchive) else { fatalError("archive installation") }
        let rejected = WorkspaceManager(template: zip, content: String(repeating: "0", count: 64))
        do { try rejected.install(at: temporary.appendingPathComponent("bad")); fatalError("invalid archive content accepted") } catch {}
        try archived.dismissUpdate(at: fromArchive)
        precondition(archived.updateDismissed(at: fromArchive))
        try archived.install(at: fromArchive)
        precondition(!archived.updateDismissed(at: fromArchive))
        let first = WorkspaceManager(template: template, content: "first")
        guard case .empty = try first.state(at: workspace) else { fatalError("new workspace") }
        try first.install(at: workspace)
        guard case .current = try first.state(at: workspace) else { fatalError("marker") }
        let layout = workspace.appendingPathComponent("profile/user-layout.json")
        try Data("my work".utf8).write(to: layout)
        let screenshots = workspace.appendingPathComponent("screenshots")
        try fm.createDirectory(at: screenshots, withIntermediateDirectories: true)
        try Data("capture".utf8).write(to: screenshots.appendingPathComponent("shot.png"))
        let second = WorkspaceManager(template: template, content: "second")
        guard case .updateAvailable = try second.state(at: workspace), fm.fileExists(atPath: layout.path) else { fatalError("update detection") }
        try second.install(at: workspace)
        guard case .current = try second.state(at: workspace), fm.fileExists(atPath: screenshots.appendingPathComponent("shot.png").path) else { fatalError("update or unrelated files") }
        let backupRoot = workspace.appendingPathComponent(".retro-canvas-backups")
        let backups = try fm.contentsOfDirectory(at: backupRoot, includingPropertiesForKeys: nil)
        guard backups.count == 1, try String(contentsOf: backups[0].appendingPathComponent("profile/user-layout.json"), encoding: .utf8) == "my work" else { fatalError("backup") }
        let other = temporary.appendingPathComponent("other")
        try fm.createDirectory(at: other, withIntermediateDirectories: true)
        try Data("existing".utf8).write(to: other.appendingPathComponent("file"))
        guard case .unrecognized = try first.state(at: other) else { fatalError("unrecognized") }
        print("Workspace initialization and updates OK")
    }
}
