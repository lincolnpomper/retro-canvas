import Darwin
import Foundation

@main struct SessionManagementTests {
    static func main() throws {
        precondition(
            SessionManagementError.activeSession.localizedDescription
                == "A game test is still starting or running. Close it before deleting sessions.",
            "English localization is missing")
        let fm = FileManager.default
        let root = fm.temporaryDirectory.appendingPathComponent(
            "rc-session-management-\(UUID().uuidString)")
        try fm.createDirectory(at: root, withIntermediateDirectories: true)
        defer { try? fm.removeItem(at: root) }
        func session(_ name: String, _ game: String) throws -> URL {
            let url = root.appendingPathComponent(name)
            try fm.createDirectory(at: url, withIntermediateDirectories: false)
            try (game + "\n").write(
                to: url.appendingPathComponent("profile-id.txt"), atomically: true, encoding: .utf8)
            return url
        }
        let first = try session(
            "session-20261128-120000-000001-abcdefgh", "gba-fire-emblem-sacred-stones")
        let second = try session(
            "session-20261128-130000-000002-abcdefgh", "gba-fire-emblem-sacred-stones")
        let other = try session("session-20261128-140000-000003-abcdefgh", "snes-super-metroid")
        let unrelated = root.appendingPathComponent("my-files")
        try fm.createDirectory(at: unrelated, withIntermediateDirectories: false)
        try fm.createSymbolicLink(
            at: root.appendingPathComponent("session-20261128-150000-000004-abcdefgh"),
            withDestinationURL: first)
        let save = first.appendingPathComponent("gba-fire-emblem-sacred-stones.srm")
        try "save".write(to: save, atomically: true, encoding: .utf8)
        try fm.createSymbolicLink(
            at: second.appendingPathComponent(save.lastPathComponent), withDestinationURL: save)
        guard let executable = ProcessInfo.processInfo.environment["RETRO_TEST_CLI"] else {
            throw SessionManagementError.backendUnavailable
        }
        let manager = SessionManagement(
            root: root, gameID: "gba-fire-emblem-sacred-stones", activePath: nil,
            gameStarting: false, cli: URL(fileURLWithPath: executable))
        let rows = try manager.list()
        precondition(
            rows.count == 2 && rows[0].url == second.resolvingSymlinksInPath() && !rows[0].hasSave
                && rows[1].url == first.resolvingSymlinksInPath() && rows[1].hasSave,
            "game filtering, ordering, or save detection failed")
        let active = SessionManagement(
            root: root, gameID: "gba-fire-emblem-sacred-stones", activePath: first.path,
            gameStarting: false)
        var didMove = false
        do {
            try active.trash(rows) { _ in didMove = true }
            preconditionFailure("active session accepted")
        } catch SessionManagementError.activeSession {}
        precondition(
            !didMove && fm.fileExists(atPath: first.path) && fm.fileExists(atPath: second.path),
            "selection was partly moved")
        let starting = SessionManagement(
            root: root, gameID: "gba-fire-emblem-sacred-stones", activePath: nil, gameStarting: true
        )
        do {
            try starting.trash([rows[0]]) { _ in didMove = true }
            preconditionFailure("starting session accepted")
        } catch SessionManagementError.activeSession {}
        try "\(getpid())\n".write(
            to: second.appendingPathComponent("retroarch.pid"), atomically: true, encoding: .utf8)
        do {
            try manager.trash([rows[0]]) { _ in didMove = true }
            preconditionFailure("live PID accepted")
        } catch SessionManagementError.activeSession {}
        try fm.removeItem(at: second.appendingPathComponent("retroarch.pid"))
        let archive = root.appendingPathComponent("fake-trash")
        try fm.createDirectory(at: archive, withIntermediateDirectories: false)
        try manager.trash([rows[1]]) { url in
            try fm.moveItem(at: url, to: archive.appendingPathComponent(url.lastPathComponent))
        }
        precondition(
            !fm.fileExists(atPath: first.path) && fm.fileExists(atPath: second.path)
                && fm.fileExists(atPath: other.path), "wrong session moved")
        do {
            try manager.trash([rows[1]]) { _ in didMove = true }
            preconditionFailure("missing session accepted")
        } catch SessionManagementError.invalidSelection {}
        try fm.moveItem(at: second, to: archive.appendingPathComponent("previous-session"))
        _ = try session(second.lastPathComponent, "gba-fire-emblem-sacred-stones")
        do {
            try manager.trash([rows[0]]) { _ in didMove = true }
            preconditionFailure("replacement session accepted")
        } catch SessionManagementError.invalidSelection {}
        precondition(fm.fileExists(atPath: second.path), "replacement session was moved")
        print("PASS: game sessions, selective trash, active session and symlink protection")
    }
}
