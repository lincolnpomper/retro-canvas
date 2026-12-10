import AppKit
import SwiftUI

@MainActor final class SessionListState: ObservableObject {
    @Published var sessions: [SavedSession] = []
    @Published var selected: Set<String> = []
    @Published var errorMessage = ""
    @Published var confirmDeletion = false
    func refresh(_ manager: SessionManagement) {
        do {
            sessions = try manager.list()
            selected = []
            errorMessage = ""
        } catch {
            sessions = []
            selected = []
            errorMessage = error.localizedDescription
        }
    }
    func deleteSelected(_ manager: SessionManagement) {
        do {
            try manager.trash(sessions.filter { selected.contains($0.id) })
            refresh(manager)
        } catch {
            let message = error.localizedDescription
            refresh(manager)
            errorMessage = message
        }
    }
}

struct SessionManagementView: View {
    @ObservedObject var model: Center
    let game: Game
    @Environment(\.dismiss) private var dismiss
    @StateObject private var state = SessionListState()

    private var manager: SessionManagement {
        SessionManagement(
            root: URL(fileURLWithPath: model.settings.test_sessions, isDirectory: true),
            gameID: game.id,
            activePath: model.gameRunning ? model.gameSessionPath : nil,
            gameStarting: model.gameRunning && model.gameSessionPath == nil,
            cli: Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli"))
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text(L("ui.manage_test_sessions")).font(.title2.bold())
            Text(game.name).font(.headline)
            Text(L("ui.saved_test_sessions_for_this_game_moving_a_session_to_trash_"))
                .foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            if !state.errorMessage.isEmpty {
                Label(state.errorMessage, systemImage: "exclamationmark.triangle.fill")
                    .foregroundStyle(.orange).fixedSize(horizontal: false, vertical: true)
            }
            if state.sessions.isEmpty {
                ContentUnavailableView(
                    L("ui.no_test_sessions"), systemImage: "clock",
                    description: Text(L("ui.run_a_game_test_to_create_a_session"))
                )
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                List(state.sessions) { session in
                    HStack(spacing: 12) {
                        Toggle(
                            L("ui.select_session"),
                            isOn: Binding(
                                get: { state.selected.contains(session.id) },
                                set: { checked in
                                    if checked {
                                        state.selected.insert(session.id)
                                    } else {
                                        state.selected.remove(session.id)
                                    }
                                })
                        ).labelsHidden().disabled(session.isActive)
                        VStack(alignment: .leading, spacing: 3) {
                            Text(
                                session.date.map {
                                    $0.formatted(date: .abbreviated, time: .shortened)
                                } ?? session.url.lastPathComponent
                            ).fontWeight(.medium)
                            Text(
                                session.isActive
                                    ? L("sessions.running")
                                    : (session.hasSave
                                        ? L("sessions.save_available") : L("sessions.no_save"))
                            )
                            .font(.caption).foregroundStyle(.secondary)
                        }
                        Spacer()
                        Button(L("ui.show_in_finder")) {
                            NSWorkspace.shared.activateFileViewerSelecting([session.url])
                        }.buttonStyle(.link)
                    }.padding(.vertical, 4)
                }
            }
            HStack {
                Button(L("ui.refresh")) { state.refresh(manager) }
                Button(L("ui.move_to_trash")) { state.confirmDeletion = true }.disabled(
                    state.selected.isEmpty)
                Spacer()
                Button(L("ui.done")) { dismiss() }.keyboardShortcut(.defaultAction)
            }
        }
        .padding(24).frame(width: 650, height: 510)
        .onAppear { state.refresh(manager) }
        .onChange(of: model.gameRunning) { state.refresh(manager) }
        .onChange(of: model.gameSessionPath) { state.refresh(manager) }
        .confirmationDialog(
            L("ui.move_selected_sessions_to_trash"), isPresented: $state.confirmDeletion,
            titleVisibility: .visible
        ) {
            Button(
                L("sessions.move_count", ["count": String(state.selected.count)]),
                role: .destructive
            ) { state.deleteSelected(manager) }
            Button(L("ui.cancel"), role: .cancel) {}
        } message: {
            Text(L("ui.their_copied_roms_saves_captures_and_logs_will_move_to_trash"))
        }
    }
}
