import Foundation

// Legacy experiment: not included in the Command Center build. Existing
// project folders remain on disk for manual use until theme support is designed.
struct LayoutProject: Identifiable, Codable, Hashable {
    let id: UUID
    var name: String
    let gameID: String
    let version: Int
}

enum ProjectError: LocalizedError {
    case invalidName, invalidProject, duplicateName, missingCatalog
    var errorDescription: String? {
        switch self {
        case .invalidName: return "Enter a project name (1–100 characters)."
        case .invalidProject: return "The layout project is invalid or belongs to another game."
        case .duplicateName: return "A project with this name already exists for this game."
        case .missingCatalog: return "The game has no component catalog."
        }
    }
}

struct LayoutProjectStore {
    let directory: URL
    private let fm = FileManager.default
    func folder(_ id: UUID) -> URL { directory.appendingPathComponent(id.uuidString, isDirectory: true) }
    func layout(_ project: LayoutProject) -> URL { folder(project.id).appendingPathComponent("layout.json") }
    func read(_ folder: URL) throws -> LayoutProject {
        let project = try JSONDecoder().decode(LayoutProject.self, from: Data(contentsOf: folder.appendingPathComponent("project.json")))
        guard project.version == 1, folder.lastPathComponent == project.id.uuidString, fm.fileExists(atPath: folder.appendingPathComponent("layout.json").path), fm.fileExists(atPath: folder.appendingPathComponent("components.json").path) else { throw ProjectError.invalidProject }
        return project
    }
    func list(game: String) throws -> [LayoutProject] {
        guard fm.fileExists(atPath: directory.path) else { return [] }
        return try fm.contentsOfDirectory(at: directory, includingPropertiesForKeys: [.isDirectoryKey], options: [.skipsHiddenFiles]).compactMap { url -> LayoutProject? in
            guard UUID(uuidString: url.lastPathComponent) != nil else { return nil }
            let project = try read(url)
            return project.gameID == game ? project : nil
        }.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
    }
    func checkedName(_ value: String, game: String, except: UUID? = nil) throws -> String {
        let name = value.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !name.isEmpty, name.count <= 100, name.rangeOfCharacter(from: .controlCharacters) == nil else { throw ProjectError.invalidName }
        if try list(game: game).contains(where: { $0.id != except && $0.name.localizedCaseInsensitiveCompare(name) == .orderedSame }) { throw ProjectError.duplicateName }
        return name
    }
    func write(_ project: LayoutProject, in folder: URL) throws {
        let encoder = JSONEncoder(); encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        try encoder.encode(project).write(to: folder.appendingPathComponent("project.json"), options: .atomic)
    }
    func create(name: String, game: String, gameFolder: URL, copying source: LayoutProject? = nil) throws -> LayoutProject {
        let name = try checkedName(name, game: game)
        let project = LayoutProject(id: UUID(), name: name, gameID: game, version: 1)
        try fm.createDirectory(at: directory, withIntermediateDirectories: true)
        let temporary = directory.appendingPathComponent(".creating-\(UUID().uuidString)", isDirectory: true)
        do {
            if let source {
                guard try read(folder(source.id)) == source, source.gameID == game else { throw ProjectError.invalidProject }
                try fm.copyItem(at: folder(source.id), to: temporary)
            } else {
                guard fm.fileExists(atPath: gameFolder.appendingPathComponent("components.json").path) else { throw ProjectError.missingCatalog }
                try fm.createDirectory(at: temporary, withIntermediateDirectories: false)
                for file in ["layout.json", "components.json"] { try fm.copyItem(at: gameFolder.appendingPathComponent(file), to: temporary.appendingPathComponent(file)) }
                let resolvedFolder = gameFolder.resolvingSymlinksInPath()
                guard let enumerator = fm.enumerator(at: resolvedFolder, includingPropertiesForKeys: [.isRegularFileKey, .isSymbolicLinkKey], options: [.skipsHiddenFiles]) else { throw ProjectError.invalidProject }
                for case let item as URL in enumerator {
                    let attrs = try item.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey])
                    if attrs.isSymbolicLink == true { enumerator.skipDescendants(); continue }
                    guard attrs.isRegularFile == true, item.pathExtension.lowercased() == "png" else { continue }
                    let relative = String(item.path.dropFirst(resolvedFolder.path.count + 1))
                    let destination = temporary.appendingPathComponent(relative)
                    try fm.createDirectory(at: destination.deletingLastPathComponent(), withIntermediateDirectories: true)
                    try fm.copyItem(at: item, to: destination)
                }
            }
            try write(project, in: temporary)
            try fm.moveItem(at: temporary, to: folder(project.id))
            return project
        } catch { try? fm.removeItem(at: temporary); throw error }
    }
    func rename(_ project: LayoutProject, to name: String) throws -> LayoutProject {
        guard try read(folder(project.id)) == project else { throw ProjectError.invalidProject }
        var updated = project; updated.name = try checkedName(name, game: project.gameID, except: project.id)
        try write(updated, in: folder(project.id)); return updated
    }
}
