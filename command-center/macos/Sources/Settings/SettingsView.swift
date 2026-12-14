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
            HStack(spacing: 0) {
                ForEach(0..<3, id: \.self) { index in
                    let labels = [
                        L("settings.paths"), L("settings.consoles"), L("workspace.advanced"),
                    ]
                    Button {
                        model.settingsTab = index
                    } label: {
                        Text(labels[index])
                            .frame(width: 120, height: 28)
                            .background {
                                if model.settingsTab == index {
                                    RoundedRectangle(cornerRadius: 6).fill(Color.accentColor)
                                }
                            }
                            .foregroundStyle(
                                model.settingsTab == index ? Color.white : Color.primary
                            )
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(model.settingsTab == index ? .isSelected : [])
                }
            }
            .background(
                Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 6)
            )
            .frame(maxWidth: .infinity, alignment: .leading)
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
                        if model.editingSettings.consoles.isEmpty {
                            Text(L("settings.no_consoles")).foregroundStyle(.secondary)
                        }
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
                                            L("settings.console_address_example"),
                                            text: consoleField(index, \.host)
                                        )
                                        .accessibilityLabel(L("settings.console_address"))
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
                                    ConsoleIntegrationControl(
                                        console: model.editingSettings.consoles[index],
                                        busy: model.busy, revision: model.integrationStatusRevision
                                    ) { enabled in
                                        model.setConsoleIntegration(
                                            model.editingSettings.consoles[index], enabled: enabled)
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

enum ConsoleIntegrationStatus { case checking, enabled, disabled, unavailable }

enum ConsoleIntegrationChecker {
    static func check(_ host: String, executable: URL?) -> ConsoleIntegrationStatus {
        guard !host.isEmpty, let executable else { return .unavailable }
        let process = Process()
        process.executableURL = executable
        process.arguments = ["console-integration", "--host", host, "--status"]
        process.standardInput = FileHandle.nullDevice
        let output = Pipe()
        process.standardOutput = output
        process.standardError = FileHandle.nullDevice
        do {
            try process.run()
            let data = output.fileHandleForReading.readDataToEndOfFile()
            process.waitUntilExit()
            guard process.terminationReason == .exit, process.terminationStatus == 0 else {
                return .unavailable
            }
            switch String(decoding: data, as: UTF8.self).trimmingCharacters(
                in: .whitespacesAndNewlines)
            {
            case "enabled": return .enabled
            case "disabled": return .disabled
            default: return .unavailable
            }
        } catch { return .unavailable }
    }
}

@MainActor private final class ConsoleIntegrationCheckState: ObservableObject {
    @Published var status = ConsoleIntegrationStatus.checking
    @Published var refresh = 0
}

private struct ConsoleIntegrationControl: View {
    let console: ConsoleDevice
    let busy: Bool
    let revision: Int
    let setEnabled: (Bool) -> Void
    @StateObject private var state = ConsoleIntegrationCheckState()

    var body: some View {
        VStack(alignment: .leading) {
            switch state.status {
            case .checking:
                Button(L("settings.integration_checking")) {}.disabled(true)
            case .enabled:
                Button(L("settings.integration_disable")) { setEnabled(false) }.disabled(busy)
            case .disabled:
                Button(L("settings.integration_enable")) { setEnabled(true) }.disabled(busy)
            case .unavailable:
                Button(L("settings.integration_retry")) { state.refresh += 1 }
                    .disabled(busy || console.host.isEmpty)
            }
            if state.status == .enabled {
                Text(L("settings.integration_status_enabled"))
            } else if state.status == .disabled {
                Text(L("settings.integration_status_disabled"))
            } else if state.status == .unavailable && !console.host.isEmpty {
                Text(L("settings.integration_unavailable"))
            }
        }
        .task(id: "\(console.host):\(state.refresh):\(revision)") {
            state.status = .checking
            let host = console.host
            let executable = SettingsBackend.executable
            try? await Task.sleep(for: .milliseconds(350))
            guard !Task.isCancelled else { return }
            let result = await Task.detached {
                ConsoleIntegrationChecker.check(host, executable: executable)
            }.value
            guard !Task.isCancelled else { return }
            state.status = result
        }
    }
}
