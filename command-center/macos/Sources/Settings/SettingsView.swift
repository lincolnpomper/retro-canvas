import SwiftUI

@MainActor private final class SettingsIntegrationAlert: ObservableObject {
    @Published var isPresented = false
    var title = ""
    var message = ""
}

private struct SettingsInitialFocus: NSViewRepresentable {
    final class FocusView: NSView {
        private var didClearFocus = false

        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            guard let window, !didClearFocus else { return }
            didClearFocus = true
            DispatchQueue.main.async { [weak self, weak window] in
                guard let self, let window, self.window === window else { return }
                window.makeFirstResponder(nil)
            }
        }
    }

    func makeNSView(context: Context) -> FocusView { FocusView() }
    func updateNSView(_ view: FocusView, context: Context) {}
}

struct SettingsView: View {
    @ObservedObject var model: Center
    @StateObject private var integrationChecks = ConsoleIntegrationChecks()
    @StateObject private var integrationAlert = SettingsIntegrationAlert()
    @FocusState private var focusedConsoleHost: Int?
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
                                    RoundedRectangle(cornerRadius: 5)
                                        .fill(Color(nsColor: .controlBackgroundColor))
                                        .shadow(color: .black.opacity(0.08), radius: 1, y: 1)
                                }
                            }
                            .overlay {
                                RoundedRectangle(cornerRadius: 5)
                                    .strokeBorder(
                                        Color(nsColor: .separatorColor)
                                            .opacity(model.settingsTab == index ? 1 : 0.6))
                            }
                            .foregroundStyle(Color.primary)
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(model.settingsTab == index ? .isSelected : [])
                }
            }
            .padding(2)
            .background(
                Color(nsColor: .quaternaryLabelColor).opacity(0.15),
                in: RoundedRectangle(cornerRadius: 7)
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
                        ScrollView(.vertical) {
                            VStack(alignment: .leading, spacing: 0) {
                                ForEach(model.editingSettings.consoles.indices, id: \.self) {
                                    index in
                                    HStack {
                                        ConsoleIntegrationControl(
                                            console: model.editingSettings.consoles[index],
                                            busy: model.busy, checks: integrationChecks
                                        ).frame(width: 36)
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
                                        .focused($focusedConsoleHost, equals: index)
                                        ConsoleIntegrationButton(
                                            console: model.editingSettings.consoles[index],
                                            busy: model.busy, checks: integrationChecks
                                        ) { enabled, isStock in
                                            let console = model.editingSettings.consoles[index]
                                            let name = console.name.trimmingCharacters(
                                                in: .whitespacesAndNewlines)
                                            let displayName = name.isEmpty ? console.host : name
                                            model.setConsoleIntegration(console, enabled: enabled) {
                                                success in
                                                integrationAlert.title = L(
                                                    enabled
                                                        ? "settings.integration_enable"
                                                        : "settings.integration_disable")
                                                if success {
                                                    integrationAlert.message = L(
                                                        enabled
                                                            ? "settings.integration_enabled_notice"
                                                            : "settings.integration_disabled_notice",
                                                        ["console": displayName])
                                                    if !isStock {
                                                        integrationAlert.message +=
                                                            "\n\n"
                                                            + L(
                                                                "settings.integration_restart_notice"
                                                            )
                                                    }
                                                } else {
                                                    integrationAlert.message = L(
                                                        "settings.integration_failure_notice",
                                                        ["console": displayName])
                                                }
                                                integrationAlert.isPresented = true
                                            }
                                        }.frame(width: 36)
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
                                    .padding(10)
                                    .frame(maxWidth: .infinity, alignment: .leading)
                                    .background(
                                        Color(
                                            nsColor: NSColor.alternatingContentBackgroundColors[
                                                index % 2])
                                    )
                                }
                            }
                        }
                        .scrollIndicators(.visible)
                        .background(Color(nsColor: .textBackgroundColor))
                        .clipShape(RoundedRectangle(cornerRadius: 8))
                        .overlay {
                            RoundedRectangle(cornerRadius: 8)
                                .strokeBorder(Color(nsColor: .separatorColor))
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
            .frame(maxWidth: .infinity, minHeight: 310, maxHeight: 310, alignment: .topLeading)
            if !model.settingsError.isEmpty {
                Text(model.settingsError).foregroundStyle(.red).font(.caption)
            }
            HStack {
                Spacer()
                Button(L("ui.cancel")) { model.settingsSheet = false }
                Button(L("ui.save")) { model.saveSettings() }.keyboardShortcut(.defaultAction)
            }
        }.padding(24).frame(width: 720)
            .background(SettingsInitialFocus())
            .onAppear {
                integrationChecks.checkInitial(model.editingSettings.consoles.map(\.host))
            }
            .onChange(of: model.integrationStatusRevision) { _, _ in
                integrationChecks.check(model.integrationStatusHost)
            }
            .onChange(of: focusedConsoleHost) { previous, current in
                if let previous, model.editingSettings.consoles.indices.contains(previous) {
                    let host = model.editingSettings.consoles[previous].host
                    if host != integrationChecks.hostBeforeEditing { integrationChecks.check(host) }
                }
                if let current, model.editingSettings.consoles.indices.contains(current) {
                    integrationChecks.hostBeforeEditing =
                        model.editingSettings.consoles[current].host
                }
            }
            .alert(integrationAlert.title, isPresented: $integrationAlert.isPresented) {
                Button(L("ui.ok"), role: .cancel) {}
            } message: {
                Text(integrationAlert.message)
            }
    }
}

enum ConsoleIntegrationStatus {
    case unchecked, checking, enabled, disabled, stockEnabled, stockDisabled, unavailable
}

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
            case "stock-enabled": return .stockEnabled
            case "stock-disabled": return .stockDisabled
            default: return .unavailable
            }
        } catch { return .unavailable }
    }
}

@MainActor private final class ConsoleIntegrationChecks: ObservableObject {
    @Published private(set) var statuses: [String: ConsoleIntegrationStatus] = [:]
    var hostBeforeEditing = ""
    private var didCheckInitial = false

    func checkInitial(_ hosts: [String]) {
        guard !didCheckInitial else { return }
        didCheckInitial = true
        for host in Set(hosts) where !host.isEmpty { check(host) }
    }

    func check(_ host: String, completion: (() -> Void)? = nil) {
        guard !host.isEmpty, statuses[host] != .checking else { return }
        statuses[host] = .checking
        let executable = SettingsBackend.executable
        Task {
            let result = await Task.detached {
                ConsoleIntegrationChecker.check(host, executable: executable)
            }.value
            statuses[host] = result
            completion?()
        }
    }
}

@MainActor private final class ConsoleIntegrationCheckState: ObservableObject {
    @Published var showResult = false
}

private struct ConsoleIntegrationControl: View {
    let console: ConsoleDevice
    let busy: Bool
    @ObservedObject var checks: ConsoleIntegrationChecks
    @StateObject private var state = ConsoleIntegrationCheckState()

    private var status: ConsoleIntegrationStatus { checks.statuses[console.host] ?? .unchecked }

    private var statusMessage: String {
        switch status {
        case .unchecked: return L("settings.integration_not_checked")
        case .checking: return L("settings.integration_checking")
        case .enabled: return L("settings.integration_status_enabled")
        case .disabled: return L("settings.integration_status_disabled")
        case .stockEnabled: return L("settings.integration_status_stock_enabled")
        case .stockDisabled: return L("settings.integration_status_stock_disabled")
        case .unavailable: return L("settings.integration_unavailable")
        }
    }

    var body: some View {
        HStack(spacing: 4) {
            Button {
                checks.check(console.host) { state.showResult = true }
            } label: {
                if status == .checking {
                    ProgressView().controlSize(.small).frame(width: 16, height: 16)
                } else {
                    Image(systemName: "link")
                        .frame(width: 16, height: 16)
                        .overlay(alignment: .bottomTrailing) {
                            if status == .unavailable || status == .unchecked {
                                Image(
                                    systemName: status == .unavailable
                                        ? "xmark.circle.fill" : "questionmark.circle.fill"
                                )
                                .font(.system(size: 9, weight: .bold))
                                .foregroundStyle(
                                    status == .unavailable ? Color.red : Color.secondary
                                )
                                .background(Circle().fill(.background))
                                .offset(x: 4, y: 3)
                            }
                        }
                }
            }
            .disabled(busy || console.host.isEmpty || status == .checking)
            .help(statusMessage)
            .accessibilityLabel(L("settings.integration_retry"))
            .accessibilityValue(statusMessage)

        }
        .alert(L("settings.integration_retry"), isPresented: $state.showResult) {
            Button(L("ui.ok"), role: .cancel) {}
        } message: {
            Text(statusMessage)
        }
    }
}

private struct ConsoleIntegrationButton: View {
    let console: ConsoleDevice
    let busy: Bool
    @ObservedObject var checks: ConsoleIntegrationChecks
    let setEnabled: (Bool, Bool) -> Void

    var body: some View {
        let status = checks.statuses[console.host] ?? .unchecked
        let available =
            status == .enabled || status == .disabled || status == .stockEnabled
            || status == .stockDisabled
        let enabled = status == .enabled || status == .stockEnabled
        let isStock = status == .stockEnabled || status == .stockDisabled
        Button {
            setEnabled(!enabled, isStock)
        } label: {
            Image(systemName: enabled ? "power.circle.fill" : "power.circle")
        }
        .disabled(busy || !available)
        .help(
            L(
                available
                    ? (enabled ? "settings.integration_disable" : "settings.integration_enable")
                    : status == .checking
                        ? "settings.integration_checking"
                        : status == .unchecked
                            ? "settings.integration_not_checked"
                            : "settings.integration_unavailable")
        )
        .accessibilityLabel(
            L(enabled ? "settings.integration_disable" : "settings.integration_enable")
        )
        .frame(width: 36)
    }
}
