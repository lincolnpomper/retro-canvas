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
    private func consoleField(_ index: Int, _ key: WritableKeyPath<ConsoleDevice, String>)
        -> Binding<String>
    {
        Binding(
            get: {
                guard model.editingSettings.consoles.indices.contains(index) else { return "" }
                return model.editingSettings.consoles[index][keyPath: key]
            },
            set: { value in
                guard model.editingSettings.consoles.indices.contains(index) else { return }
                model.editingSettings.consoles[index][keyPath: key] = value
            })
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(L("ui.settings_2")).font(.title2.bold())
            Text(L("ui.these_settings_are_shared_with_the_command_line_tools_changi"))
                .foregroundStyle(.secondary)
            HStack {
                Picker(L("ui.settings_2"), selection: $model.settingsTab) {
                    Text(L("settings.paths")).tag(0)
                    Text(L("settings.consoles")).tag(1)
                    Text(L("workspace.advanced")).tag(2)
                }
                .pickerStyle(.segmented)
                .labelsHidden()
                .frame(width: 360)
                Spacer()
            }
            Group {
                if model.settingsTab == 0 {
                    VStack(alignment: .leading, spacing: 12) {
                        settingsRow(L("ui.workspace"), \.workspace)
                        settingsRow(L("ui.test_sessions"), \.test_sessions)
                        settingsRow(L("ui.screenshots"), \.screenshots)
                        settingsRow(L("ui.retroarch"), \.retroarch, file: true)
                        settingsRow(L("ui.retroarch_cores"), \.retroarch_cores)
                        Button(L("ui.restore_defaults")) {
                            let defaults = AppSettings.defaults
                            model.editingSettings.workspace = defaults.workspace
                            model.editingSettings.test_sessions = defaults.test_sessions
                            model.editingSettings.screenshots = defaults.screenshots
                            model.editingSettings.retroarch = defaults.retroarch
                            model.editingSettings.retroarch_cores = defaults.retroarch_cores
                        }
                        Spacer()
                    }
                } else if model.settingsTab == 1 {
                    VStack(alignment: .leading, spacing: 10) {
                        ScrollView {
                            VStack(alignment: .leading, spacing: 12) {
                                ForEach(model.editingSettings.consoles.indices, id: \.self) {
                                    index in
                                    HStack {
                                        TextField(
                                            L("settings.console_name"),
                                            text: consoleField(index, \.name))
                                        Picker(
                                            L("settings.console_model"),
                                            selection: consoleField(index, \.model)
                                        ) {
                                            Text("RG DS Plus").tag("rg-ds-plus")
                                            Text("RG DS").tag("rg-ds")
                                        }.labelsHidden().frame(width: 140)
                                        TextField(
                                            L("settings.console_address"),
                                            text: consoleField(index, \.host))
                                        Button(role: .destructive) {
                                            if model.editingSettings.consoles.indices.contains(
                                                index)
                                            {
                                                model.editingSettings.consoles.remove(at: index)
                                            }
                                        } label: {
                                            Image(systemName: "minus.circle")
                                        }.help(L("settings.remove_console"))
                                    }
                                }
                            }
                            // Keep native focus rings inside the scroll view's clipped area.
                            .padding(4)
                        }
                        Button(L("settings.add_console")) {
                            model.editingSettings.consoles.append(
                                ConsoleDevice(name: "", host: "", model: "rg-ds"))
                        }
                        Spacer()
                    }
                } else {
                    VStack(alignment: .leading, spacing: 12) {
                        Text(L("workspace.advanced_description")).foregroundStyle(.secondary)
                        Button(L("message.update_workspace")) { model.updateWorkspace() }
                        Spacer()
                    }
                }
            }
            .frame(maxWidth: .infinity, minHeight: 240, maxHeight: 240, alignment: .topLeading)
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
