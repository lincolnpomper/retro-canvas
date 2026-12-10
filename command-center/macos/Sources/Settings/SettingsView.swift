import SwiftUI

struct SettingsView: View {
    @ObservedObject var model: Center
    func settingsRow(
        _ label: String, _ key: WritableKeyPath<AppSettings, String>, file: Bool = false
    ) -> some View {
        HStack {
            Text(label).frame(width: 125, alignment: .leading)
            TextField(
                label,
                text: Binding(
                    get: { model.editingSettings[keyPath: key] },
                    set: { model.editingSettings[keyPath: key] = $0 })
            ).textFieldStyle(.roundedBorder)
            Button(L("ui.choose")) { model.pickSetting(key, file: file) }
        }
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(L("ui.settings_2")).font(.title2.bold())
            Text(L("ui.these_settings_are_shared_with_the_command_line_tools_changi"))
                .foregroundStyle(.secondary)
            settingsRow(L("ui.workspace"), \.workspace)
            settingsRow(L("ui.test_sessions"), \.test_sessions)
            settingsRow(L("ui.screenshots"), \.screenshots)
            settingsRow(L("ui.retroarch"), \.retroarch, file: true)
            settingsRow(L("ui.retroarch_cores"), \.retroarch_cores)
            HStack {
                Text(L("ui.console_host")).frame(width: 125, alignment: .leading)
                TextField(L("ui.console_host"), text: $model.editingSettings.console_host)
                    .textFieldStyle(.roundedBorder)
            }
            HStack {
                Button(L("ui.restore_defaults")) { model.editingSettings = .defaults }
                Spacer()
            }
            Divider().padding(.top, 4)
            Text(L("workspace.advanced")).font(.headline)
            Text(L("workspace.advanced_description")).foregroundStyle(.secondary)
            HStack {
                Button(L("message.update_workspace")) { model.updateWorkspace() }
                Spacer()
            }
            if !model.settingsError.isEmpty {
                Text(model.settingsError).foregroundStyle(.red).font(.caption)
            }
            HStack {
                Spacer()
                Button(L("ui.cancel")) { model.settingsSheet = false }
                Button(L("ui.save")) { model.saveSettings() }.keyboardShortcut(.defaultAction)
            }
        }.padding(24).frame(width: 720)
    }
}
