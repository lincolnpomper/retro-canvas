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
        if !editingSettings.consoles.contains(where: { $0.host == editingSettings.console_host }),
            let first = editingSettings.consoles.first
        {
            editingSettings.console_host = first.host
        }
        activateWorkspace()
    }
}
