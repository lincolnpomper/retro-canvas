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
                    Button(labels[index]) { model.settingsTab = index }
                        .buttonStyle(.plain)
                        .frame(width: 120, height: 28)
                        .foregroundStyle(model.settingsTab == index ? Color.white : Color.primary)
                        .background(model.settingsTab == index ? Color.accentColor : Color.clear)
                        .clipShape(RoundedRectangle(cornerRadius: 6))
                }
            }
            .background(Color(nsColor: .controlBackgroundColor))
            .clipShape(RoundedRectangle(cornerRadius: 6))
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

private enum ConsoleIntegrationStatus { case checking, enabled, disabled, unavailable }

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

    nonisolated private static func check(_ host: String) -> ConsoleIntegrationStatus {
        guard !host.isEmpty, !host.hasPrefix("-"),
            host.range(of: "^[A-Za-z0-9_@.:-]+$", options: .regularExpression) != nil
        else { return .unavailable }
        let process = Process()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/ssh")
        process.arguments = [
            "-o", "BatchMode=yes", "-o", "ConnectTimeout=4", "-o", "StrictHostKeyChecking=yes",
            host,
            "f=/storage/.config/emulationstation/es_systems_zz_retro_canvas.cfg; "
                + "if [ ! -e \"$f\" ] && [ ! -L \"$f\" ]; then exit 1; fi; "
                + "if [ -f \"$f\" ] && [ ! -L \"$f\" ] && "
                + "grep -Fqx '<!-- Retro Canvas managed launcher v1 -->' \"$f\" && "
                + "[ -x /storage/retro-canvas-native/integration/retro-canvas-launch.sh ]; "
                + "then exit 0; else exit 2; fi",
        ]
        process.standardInput = FileHandle.nullDevice
        process.standardOutput = FileHandle.nullDevice
        process.standardError = FileHandle.nullDevice
        do {
            try process.run()
            process.waitUntilExit()
            switch process.terminationStatus {
            case 0: return .enabled
            case 1: return .disabled
            default: return .unavailable
            }
        } catch { return .unavailable }
    }

    var body: some View {
        HStack {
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
                    .help(L("settings.integration_unavailable"))
            }
        }
        .task(id: "\(console.host):\(state.refresh):\(revision)") {
            state.status = .checking
            let host = console.host
            try? await Task.sleep(for: .milliseconds(350))
            guard !Task.isCancelled else { return }
            let result = await Task.detached { Self.check(host) }.value
            guard !Task.isCancelled else { return }
            state.status = result
        }
    }
}
