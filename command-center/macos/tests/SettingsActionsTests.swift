import Foundation

@main struct SettingsActionsTests {
    @MainActor static func main() {
        let center = Center(initializeWorkspace: false)
        var saved = AppSettings.defaults
        saved.workspace = "/tmp/retro-canvas-workspace"
        saved.console_host = "console.local"
        center.settings = saved
        center.editingSettings.workspace = "/tmp/unsaved"
        center.settingsError = "previous error"

        center.prepareInitialWorkspace()
        precondition(center.root == nil && center.editingSettings.workspace == "/tmp/unsaved")

        center.showSettings()
        precondition(
            center.settingsSheet && center.editingSettings == saved && center.settingsError.isEmpty)
        center.editingSettings.workspace = "/tmp/changed"
        center.settingsSheet = false
        precondition(center.settings == saved)

        center.showSettings()
        precondition(center.editingSettings == saved && center.settingsSheet)
        print("PASS: settings open, discard and reopen")
    }
}
