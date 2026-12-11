import Darwin
import Foundation

struct SavedSession: Identifiable, Hashable {
    var id: String { url.path }
    let url: URL
    let date: Date?
    let hasSave: Bool
    let isActive: Bool
    let fileNumber: UInt64
}

enum SessionManagementError: LocalizedError {
    case invalidDirectory, invalidSelection, activeSession, backendUnavailable
    var code: String {
        switch self {
        case .invalidDirectory: return "sessions.error.invalid_directory"
        case .invalidSelection: return "sessions.error.invalid_selection"
        case .activeSession: return "sessions.error.active"
        case .backendUnavailable: return "sessions.error.backend_unavailable"
        }
    }
    var errorDescription: String? { L(code) }
}

struct SessionManagement {
    private struct ListReport: Decodable {
        struct Entry: Decodable {
            let path: String
            let hasSave: Bool
            enum CodingKeys: String, CodingKey {
                case path
                case hasSave = "has_save"
            }
        }
        let version: Int
        let game: String
        let directory: String
        let sessions: [Entry]
    }

    private static let namePattern = #"^session-[0-9]{8}-[0-9]{6}-[0-9]{6}-[a-z0-9_]{8}$"#
    let root: URL
    let gameID: String
    let activePath: String?
    let gameStarting: Bool
    var cli: URL? = nil

    private var folder: URL { root.standardizedFileURL.resolvingSymlinksInPath() }
    private func isActive(_ url: URL) -> Bool {
        if gameStarting { return true }
        if let activePath,
            URL(fileURLWithPath: activePath).standardizedFileURL.resolvingSymlinksInPath()
                == url.resolvingSymlinksInPath()
        {
            return true
        }
        let pidFile = url.appendingPathComponent("retroarch.pid")
        guard
            let values = try? pidFile.resourceValues(forKeys: [
                .isRegularFileKey, .isSymbolicLinkKey,
            ]),
            values.isRegularFile == true, values.isSymbolicLink != true,
            let text = try? String(contentsOf: pidFile, encoding: .utf8),
            let pid = Int32(text.trimmingCharacters(in: .whitespacesAndNewlines)), pid > 0
        else { return false }
        // A reused PID may conservatively block removal, but never risks an active session.
        return kill(pid, 0) == 0 || errno == EPERM
    }
    private func checkedSession(_ url: URL, hasSave: Bool) -> SavedSession? {
        let url = url.standardizedFileURL
        guard url.deletingLastPathComponent() == folder,
            url.lastPathComponent.range(of: Self.namePattern, options: .regularExpression) != nil,
            let values = try? url.resourceValues(forKeys: [
                .isDirectoryKey, .isSymbolicLinkKey, .creationDateKey,
            ]),
            values.isDirectory == true, values.isSymbolicLink != true,
            let attributes = try? FileManager.default.attributesOfItem(atPath: url.path),
            let fileNumber = (attributes[.systemFileNumber] as? NSNumber)?.uint64Value
        else { return nil }
        let profile = url.appendingPathComponent("profile-id.txt")
        guard
            let profileValues = try? profile.resourceValues(forKeys: [
                .isRegularFileKey, .isSymbolicLinkKey,
            ]),
            profileValues.isRegularFile == true, profileValues.isSymbolicLink != true,
            let contents = try? String(contentsOf: profile, encoding: .utf8),
            contents.trimmingCharacters(in: .whitespacesAndNewlines) == gameID
        else { return nil }
        let dateFormatter = DateFormatter()
        dateFormatter.locale = Locale(identifier: "en_US_POSIX")
        dateFormatter.dateFormat = "yyyyMMdd-HHmmss"
        let dateString = String(url.lastPathComponent.dropFirst("session-".count).prefix(15))
        return SavedSession(
            url: url, date: dateFormatter.date(from: dateString) ?? values.creationDate,
            hasSave: hasSave, isActive: isActive(url), fileNumber: fileNumber)
    }
    func list() throws -> [SavedSession] {
        var isDirectory: ObjCBool = false
        guard FileManager.default.fileExists(atPath: folder.path, isDirectory: &isDirectory) else {
            return []
        }
        guard isDirectory.boolValue else { throw SessionManagementError.invalidDirectory }
        guard let cli else { throw SessionManagementError.backendUnavailable }
        let process = Process()
        process.executableURL = cli
        process.arguments = [
            "sessions", "list", "--game", gameID, "--directory", folder.path, "--json",
        ]
        let output = Pipe()
        process.standardOutput = output
        process.standardError = FileHandle.nullDevice
        do { try process.run() } catch { throw SessionManagementError.backendUnavailable }
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        guard process.terminationStatus == 0,
            let report = try? JSONDecoder().decode(ListReport.self, from: data),
            report.version == 1, report.game == gameID, report.directory.hasPrefix("/"),
            URL(fileURLWithPath: report.directory).standardizedFileURL.resolvingSymlinksInPath()
                == folder,
            report.sessions.allSatisfy({ $0.path.hasPrefix("/") })
        else { throw SessionManagementError.backendUnavailable }
        return report.sessions
            .compactMap { checkedSession(URL(fileURLWithPath: $0.path), hasSave: $0.hasSave) }
            .sorted { $0.url.lastPathComponent > $1.url.lastPathComponent }
    }
    func trash(
        _ selected: [SavedSession],
        move: (URL) throws -> Void = { url in
            var result: NSURL?
            try FileManager.default.trashItem(at: url, resultingItemURL: &result)
        }
    ) throws {
        guard !selected.isEmpty else { return }
        // Check the complete selection before any mutation; check again immediately before each move.
        func verify(_ item: SavedSession) throws -> SavedSession {
            guard let current = checkedSession(item.url, hasSave: item.hasSave),
                current.fileNumber == item.fileNumber
            else {
                throw SessionManagementError.invalidSelection
            }
            guard !current.isActive else { throw SessionManagementError.activeSession }
            return current
        }
        for item in selected { _ = try verify(item) }
        for item in selected {
            let current = try verify(item)
            try move(current.url)
        }
    }
}
