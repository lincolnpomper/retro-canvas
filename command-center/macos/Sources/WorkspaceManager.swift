import Foundation

struct WorkspaceMarker: Codable {
    let type: String
    let version: Int
    let content: String
}

enum WorkspaceState {
    case empty, unrecognized, current, updateAvailable
}

struct WorkspaceManager {
    static let markerName = ".retro-canvas-workspace.json"
    static let managed = ["CMakeLists.txt", "profile", "workshop", "scripts", "src", "third_party", "tools", "tests"]
    let template: URL
    let content: String
    private let fm = FileManager.default

    func state(at workspace: URL) throws -> WorkspaceState {
        var directory: ObjCBool = false
        guard fm.fileExists(atPath: workspace.path, isDirectory: &directory) else { return .empty }
        guard directory.boolValue else { throw SettingsError.invalid("The workspace path is not a folder: \(workspace.path)") }
        let entries = try fm.contentsOfDirectory(atPath: workspace.path)
        if entries.isEmpty { return .empty }
        let markerURL = workspace.appendingPathComponent(Self.markerName)
        guard let data = try? Data(contentsOf: markerURL),
              let marker = try? JSONDecoder().decode(WorkspaceMarker.self, from: data),
              marker.type == "retro-canvas-workspace", marker.version == 1,
              fm.fileExists(atPath: workspace.appendingPathComponent("profile/index.json").path),
              fm.fileExists(atPath: workspace.appendingPathComponent("scripts/workshop.sh").path) else { return .unrecognized }
        return marker.content == content ? .current : .updateAvailable
    }

    // Call only after the user approves replacing managed items in a non-empty folder.
    func install(at workspace: URL) throws {
        let parent = workspace.deletingLastPathComponent()
        try fm.createDirectory(at: parent, withIntermediateDirectories: true)
        let stage = parent.appendingPathComponent(".retro-canvas-stage-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: stage) }
        try fm.createDirectory(at: stage, withIntermediateDirectories: false)
        for name in Self.managed {
            let source = template.appendingPathComponent(name)
            guard fm.fileExists(atPath: source.path) else { throw SettingsError.invalid("The bundled workspace is missing \(name).") }
            try fm.copyItem(at: source, to: stage.appendingPathComponent(name))
        }
        let marker = WorkspaceMarker(type: "retro-canvas-workspace", version: 1, content: content)
        let encoder = JSONEncoder(); encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        try encoder.encode(marker).write(to: stage.appendingPathComponent(Self.markerName), options: .atomic)
        try fm.createDirectory(at: workspace, withIntermediateDirectories: true)
        let backup = workspace.appendingPathComponent(".retro-canvas-backups/\(UUID().uuidString)")
        var movedOld: [String] = []; var movedNew: [String] = []
        do {
            for name in Self.managed + [Self.markerName] {
                let target = workspace.appendingPathComponent(name)
                if fm.fileExists(atPath: target.path) {
                    try fm.createDirectory(at: backup, withIntermediateDirectories: true)
                    try fm.moveItem(at: target, to: backup.appendingPathComponent(name)); movedOld.append(name)
                }
                try fm.moveItem(at: stage.appendingPathComponent(name), to: target); movedNew.append(name)
            }
        } catch {
            for name in movedNew.reversed() { try? fm.removeItem(at: workspace.appendingPathComponent(name)) }
            for name in movedOld.reversed() { try? fm.moveItem(at: backup.appendingPathComponent(name), to: workspace.appendingPathComponent(name)) }
            throw error
        }
    }
}
