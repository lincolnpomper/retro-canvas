import CryptoKit
import Foundation
import os

struct WorkspaceMarker: Codable {
    let type: String
    let version: Int
    let content: String
}

enum WorkspaceState {
    case empty, unrecognized, current, updateAvailable
}

struct WorkspaceInstallError: LocalizedError {
    let underlying: Error
    let incomplete: Bool
    let backup: URL?

    var errorDescription: String? {
        let detail = underlying.localizedDescription
        if let backup {
            return L("workspace.install_failed_backup", ["error": detail, "path": backup.path])
        }
        if incomplete { return L("workspace.install_failed_partial", ["error": detail]) }
        return L("workspace.install_failed_unchanged", ["error": detail])
    }
}

struct WorkspaceManager {
    static let markerName = ".retro-canvas-workspace.json"
    static let managed = ["profile", "sample-data"]
    private static let logger = Logger(
        subsystem: "org.retrocanvas.commandcenter", category: "workspace")
    let template: URL
    let content: String
    private let fm: FileManager

    init(template: URL, content: String, fileManager: FileManager = .default) {
        self.template = template
        self.content = content
        self.fm = fileManager
    }

    func state(at workspace: URL) throws -> WorkspaceState {
        var directory: ObjCBool = false
        guard fm.fileExists(atPath: workspace.path, isDirectory: &directory) else { return .empty }
        guard directory.boolValue else {
            throw SettingsError.invalid(L("workspace.not_folder", ["path": workspace.path]))
        }
        let entries = try fm.contentsOfDirectory(atPath: workspace.path)
        if entries.isEmpty { return .empty }
        let markerURL = workspace.appendingPathComponent(Self.markerName)
        guard let data = try? Data(contentsOf: markerURL),
            let marker = try? JSONDecoder().decode(WorkspaceMarker.self, from: data),
            marker.type == "retro-canvas-workspace", marker.version == 1,
            fm.fileExists(atPath: workspace.appendingPathComponent("profile/index.json").path)
        else { return .unrecognized }
        return marker.content == content ? .current : .updateAvailable
    }

    func updateDismissed(at workspace: URL) -> Bool {
        let url = workspace.appendingPathComponent(".retro-canvas-dismissed-update.json")
        guard let data = try? Data(contentsOf: url),
            let value = try? JSONDecoder().decode(WorkspaceMarker.self, from: data)
        else { return false }
        return value.type == "retro-canvas-dismissed-update" && value.version == 1
            && value.content == content
    }

    func dismissUpdate(at workspace: URL) throws {
        let marker = WorkspaceMarker(
            type: "retro-canvas-dismissed-update", version: 1, content: content)
        try JSONEncoder().encode(marker).write(
            to: workspace.appendingPathComponent(".retro-canvas-dismissed-update.json"),
            options: .atomic)
    }

    private func extractedTemplate() throws -> (URL, Bool) {
        var directory: ObjCBool = false
        guard fm.fileExists(atPath: template.path, isDirectory: &directory) else {
            throw SettingsError.invalid("The workspace template is missing.")
        }
        if directory.boolValue { return (template, false) }
        let temp = fm.temporaryDirectory.appendingPathComponent(
            "retro-canvas-template-\(UUID().uuidString)")
        try fm.createDirectory(at: temp, withIntermediateDirectories: false)
        do {
            let process = Process()
            process.executableURL = URL(fileURLWithPath: "/usr/bin/ditto")
            process.arguments = ["-x", "-k", template.path, temp.path]
            process.standardOutput = FileHandle.nullDevice
            process.standardError = FileHandle.nullDevice
            try process.run()
            process.waitUntilExit()
            guard process.terminationStatus == 0 else {
                throw SettingsError.invalid("The workspace template could not be extracted.")
            }
            guard try Self.contentID(at: temp) == content else {
                throw SettingsError.invalid("The workspace template could not be verified.")
            }
            return (temp, true)
        } catch {
            try? fm.removeItem(at: temp)
            throw error
        }
    }

    static func contentID(at root: URL) throws -> String {
        let fm = FileManager.default
        guard
            let enumerator = fm.enumerator(
                at: root, includingPropertiesForKeys: [.isRegularFileKey, .isSymbolicLinkKey])
        else {
            throw SettingsError.invalid("Cannot inspect workspace template.")
        }
        var files: [URL] = []
        for case let url as URL in enumerator {
            let values = try url.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey])
            if values.isSymbolicLink == true {
                throw SettingsError.invalid("Workspace template contains a symbolic link.")
            }
            if values.isRegularFile == true { files.append(url) }
        }
        files.sort { $0.path < $1.path }
        let base = root.standardizedFileURL.path + "/"
        var digest = SHA256()
        for file in files {
            let path = file.standardizedFileURL.path
            guard path.hasPrefix(base) else {
                throw SettingsError.invalid("Invalid workspace template path.")
            }
            digest.update(data: Data(path.dropFirst(base.count).utf8))
            digest.update(data: Data([0]))
            var part = SHA256()
            do {
                let handle = try FileHandle(forReadingFrom: file)
                defer { try? handle.close() }
                while let chunk = try handle.read(upToCount: 64 * 1024), !chunk.isEmpty {
                    part.update(data: chunk)
                }
            }
            digest.update(data: Data(part.finalize()))
        }
        return digest.finalize().map { String(format: "%02x", $0) }.joined()
    }

    // Call only after the user approves replacing managed items in a non-empty folder.
    func install(at workspace: URL) throws {
        do {
            try installContent(at: workspace)
        } catch {
            let failure =
                error as? WorkspaceInstallError
                ?? WorkspaceInstallError(underlying: error, incomplete: false, backup: nil)
            Self.logger.error(
                "Workspace installation failed at \(workspace.path, privacy: .public): \(failure.localizedDescription, privacy: .public)"
            )
            throw failure
        }
    }

    private func installContent(at workspace: URL) throws {
        let (sourceTemplate, temporary) = try extractedTemplate()
        defer { if temporary { try? fm.removeItem(at: sourceTemplate) } }
        let parent = workspace.deletingLastPathComponent()
        try fm.createDirectory(at: parent, withIntermediateDirectories: true)
        let stage = parent.appendingPathComponent(".retro-canvas-stage-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: stage) }
        try fm.createDirectory(at: stage, withIntermediateDirectories: false)
        for name in Self.managed {
            let source = sourceTemplate.appendingPathComponent(name)
            guard fm.fileExists(atPath: source.path) else {
                throw SettingsError.invalid(L("workspace.missing_item", ["name": name]))
            }
            try fm.copyItem(at: source, to: stage.appendingPathComponent(name))
        }
        let marker = WorkspaceMarker(type: "retro-canvas-workspace", version: 1, content: content)
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        try encoder.encode(marker).write(
            to: stage.appendingPathComponent(Self.markerName), options: .atomic)
        try fm.createDirectory(at: workspace, withIntermediateDirectories: true)
        let backup = workspace.appendingPathComponent(".retro-canvas-backups/\(UUID().uuidString)")
        var changed = false
        var hasBackup = false
        do {
            let legacySamples = workspace.appendingPathComponent("workshop/sample-data")
            if fm.fileExists(atPath: legacySamples.path) {
                try fm.createDirectory(
                    at: backup.appendingPathComponent("workshop"), withIntermediateDirectories: true
                )
                try fm.moveItem(
                    at: legacySamples, to: backup.appendingPathComponent("workshop/sample-data"))
                changed = true
                hasBackup = true
            }
            for name in Self.managed + [Self.markerName] {
                let target = workspace.appendingPathComponent(name)
                if fm.fileExists(atPath: target.path) {
                    if name != Self.markerName {
                        try fm.createDirectory(at: backup, withIntermediateDirectories: true)
                        try fm.moveItem(at: target, to: backup.appendingPathComponent(name))
                        hasBackup = true
                    } else {
                        try fm.removeItem(at: target)
                    }
                    changed = true
                }
                try fm.moveItem(at: stage.appendingPathComponent(name), to: target)
                changed = true
            }
            try? fm.removeItem(
                at: workspace.appendingPathComponent(".retro-canvas-dismissed-update.json"))
        } catch {
            throw WorkspaceInstallError(
                underlying: error, incomplete: changed, backup: hasBackup ? backup : nil)
        }
    }
}
