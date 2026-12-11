import Foundation

@main struct SessionStateTests {
    @MainActor static func main() throws {
        let cli = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(
            "rc-session-state-\(UUID().uuidString)")
        let session = root.appendingPathComponent("session-20261128-120000-000001-abcdefgh")
        try FileManager.default.createDirectory(at: session, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: root) }
        try "gba-example\n".write(
            to: session.appendingPathComponent("profile-id.txt"), atomically: true, encoding: .utf8)

        let manager = SessionManagement(
            root: root, gameID: "gba-example", activePath: session.path, gameStarting: false,
            cli: cli)
        let state = SessionListState()
        state.refresh(manager)
        precondition(
            state.sessions.count == 1 && state.sessions[0].isActive && state.errorMessage.isEmpty)
        state.selected = [state.sessions[0].id]
        state.deleteSelected(manager)
        precondition(FileManager.default.fileExists(atPath: session.path))
        precondition(state.selected.isEmpty && state.sessions.count == 1)
        precondition(
            state.errorMessage == SessionManagementError.activeSession.localizedDescription)
        state.refresh(manager)
        precondition(state.errorMessage.isEmpty && state.sessions.count == 1)
        print("PASS: session list state and active-session protection")
    }
}
