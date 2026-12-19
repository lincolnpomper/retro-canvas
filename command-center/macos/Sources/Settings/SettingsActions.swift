import AppKit
import SwiftUI

@MainActor extension Center {
    func showSettings() {
        editingSettings = settings
        settingsTab = 0
        settingsError = ""
        settingsSheet = true
    }
    func pickSetting(_ key: WritableKeyPath<AppSettings, String>, file: Bool = false) {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = !file
        panel.canChooseFiles = file
        if panel.runModal() == .OK, let url = panel.url {
            let executable =
                file && url.pathExtension.lowercased() == "app"
                ? Bundle(url: url)?.executableURL : nil
            editingSettings[keyPath: key] = (executable ?? url).path
        }
    }
    func saveSettings() {
        if !editingSettings.consoles.contains(where: { $0.host == editingSettings.console_host }) {
            editingSettings.console_host = editingSettings.consoles.first?.host ?? ""
        }
        activateWorkspace()
    }
    func setConsoleIntegration(
        _ console: ConsoleDevice, enabled: Bool, completion: ((Bool) -> Void)? = nil
    ) {
        guard !console.host.isEmpty, root != nil, !busy, let resources = Bundle.main.resourceURL
        else {
            completion?(false)
            return
        }
        let consoleResources = resources.appendingPathComponent("console")
        let executable = resources.appendingPathComponent("bin/retro-canvas-cli").path
        let args = [
            "console-integration", "--host", console.host,
            enabled ? "--enable" : "--disable", "--renderer",
            consoleResources.appendingPathComponent("retro-canvas").path, "--script",
            consoleResources.appendingPathComponent("retro-canvas-launch.sh").path,
            "--stock-launcher",
            consoleResources.appendingPathComponent("stock-retro-canvas-launch.sh").path,
            "--stock-manager",
            consoleResources.appendingPathComponent("stock-manage-integration.sh").path,
        ]
        settingsError = ""
        run(
            enabled ? L("settings.integration_enable") : L("settings.integration_disable"),
            executable, args
        ) { [weak self] success in
            guard let self else { return }
            self.integrationStatusHost = console.host
            self.integrationStatusRevision += 1
            if !success { self.settingsError = self.status }
            completion?(success)
        }
    }
}
