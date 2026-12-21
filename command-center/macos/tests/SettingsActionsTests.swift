import Foundation

@main struct SettingsActionsTests {
    @MainActor static func main() {
        let args = CommandLine.arguments
        if args.count != 2 {
            guard
                args.count == 5 && args[1] == "console-integration" && args[2] == "--host"
                    && args[4] == "--status"
            else {
                exit(2)
            }
            switch args[3] {
            case "enabled":
                FileHandle.standardError.write(Data("diagnostic\n".utf8))
                print("enabled")
            case "disabled": print("disabled")
            case "stock-enabled": print("stock-enabled")
            case "stock-disabled": print("stock-disabled")
            case "bad-output": print("unknown")
            case "failed":
                print("enabled")
                exit(1)
            default: exit(2)
            }
            return
        }
        let executable = URL(fileURLWithPath: args[0])
        precondition(ConsoleIntegrationChecker.check("enabled", executable: executable) == .enabled)
        precondition(
            ConsoleIntegrationChecker.check("disabled", executable: executable) == .disabled)
        precondition(
            ConsoleIntegrationChecker.check("stock-enabled", executable: executable)
                == .stockEnabled)
        precondition(
            ConsoleIntegrationChecker.check("stock-disabled", executable: executable)
                == .stockDisabled)
        precondition(
            ConsoleIntegrationChecker.check("bad-output", executable: executable) == .unavailable)
        precondition(
            ConsoleIntegrationChecker.check("failed", executable: executable) == .unavailable)
        precondition(ConsoleIntegrationChecker.check("", executable: executable) == .unavailable)
        precondition(ConsoleIntegrationChecker.check("enabled", executable: nil) == .unavailable)
        precondition(
            ConsoleIntegrationChecker.check(
                "enabled", executable: URL(fileURLWithPath: "/nonexistent/retro-canvas-cli"))
                == .unavailable)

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
