import AppKit
import SwiftUI

@MainActor extension Center {
    func prepareInitialWorkspace() {
        guard shouldPrepareWorkspace else { return }
        shouldPrepareWorkspace = false
        editingSettings = settings
        activateWorkspace()
    }
    private func workspaceManager() throws -> WorkspaceManager {
        guard let resources = Bundle.main.resourceURL else {
            throw SettingsError.invalid(L("error.app_resources_missing"))
        }
        let template = resources.appendingPathComponent("workspace-template.zip")
        let content = try String(
            contentsOf: resources.appendingPathComponent("WorkspaceContentID.txt"), encoding: .utf8
        ).trimmingCharacters(in: .whitespacesAndNewlines)
        guard !content.isEmpty else {
            throw SettingsError.invalid(L("error.workspace_identifier_missing"))
        }
        return WorkspaceManager(template: template, content: content)
    }
    private func setWideMessage(_ text: String, on alert: NSAlert) {
        let width: CGFloat = 460
        let font = NSFont.systemFont(ofSize: NSFont.systemFontSize)
        let height = ceil(
            (text as NSString).boundingRect(
                with: NSSize(width: width, height: .greatestFiniteMagnitude),
                options: [.usesLineFragmentOrigin, .usesFontLeading],
                attributes: [.font: font]
            ).height)
        let label = NSTextField(wrappingLabelWithString: text)
        label.font = font
        label.frame = NSRect(x: 0, y: 0, width: width, height: height + 4)
        alert.accessoryView = label
    }
    func activateWorkspace() {
        do {
            try editingSettings.validate()
            if workshopRunning && editingSettings.workspace != settings.workspace {
                throw SettingsError.invalid(L("error.close_workshop"))
            }
            let url = URL(fileURLWithPath: editingSettings.workspace, isDirectory: true)
            let manager = try workspaceManager()
            switch try manager.state(at: url) {
            case .empty:
                try manager.install(at: url)
            case .unrecognized:
                let alert = NSAlert()
                alert.alertStyle = .warning
                alert.messageText = L("message.this_folder_already_contains_files")
                setWideMessage(L("workspace.unrecognized", ["path": url.path]), on: alert)
                alert.addButton(withTitle: L("message.use_this_folder"))
                alert.addButton(withTitle: L("message.choose_another"))
                alert.addButton(withTitle: L("ui.cancel"))
                let response = alert.runModal()
                if response == .alertSecondButtonReturn {
                    settingsSheet = false
                    chooseProject()
                    return
                }
                guard response == .alertFirstButtonReturn else { return }
                try manager.install(at: url)
            case .updateAvailable:
                if !manager.updateDismissed(at: url) {
                    if confirmWorkspaceUpdate(url) {
                        guard !workshopRunning && !busy && !gameRunning else {
                            throw SettingsError.invalid(L("error.close_running_tools"))
                        }
                        try manager.install(at: url)
                    } else {
                        try manager.dismissUpdate(at: url)
                    }
                }
            case .current: break
            }
            let entries = try GameCatalog.load(workspace: url)
            try editingSettings.save()
            settings = editingSettings
            settingsSheet = false
            showCatalog(entries, at: url)
        } catch {
            settingsError = error.localizedDescription
            status = L("errors.prepare_workspace", ["error": error.localizedDescription])
            output = status
            showOutput = true
            showWorkspaceInstallError(error)
        }
    }
    private func showWorkspaceInstallError(_ error: Error) {
        guard let failure = error as? WorkspaceInstallError else { return }
        let alert = NSAlert()
        alert.alertStyle = .warning
        alert.messageText = L("workspace.install_failed_title")
        setWideMessage(failure.localizedDescription, on: alert)
        alert.runModal()
    }
    private func confirmWorkspaceUpdate(_ url: URL) -> Bool {
        let alert = NSAlert()
        alert.alertStyle = .informational
        alert.messageText = L("message.workspace_update_available")
        setWideMessage(L("workspace.update_prompt", ["path": url.path]), on: alert)
        alert.addButton(withTitle: L("message.update_workspace"))
        alert.addButton(withTitle: L("message.later"))
        return alert.runModal() == .alertFirstButtonReturn
    }
    func updateWorkspace() {
        do {
            guard let root else { throw SettingsError.invalid(L("workspace.no_active")) }
            guard !workshopRunning && !busy && !gameRunning else {
                throw SettingsError.invalid(L("error.close_running_tools"))
            }
            let manager = try workspaceManager()
            guard case .updateAvailable = try manager.state(at: root) else {
                let alert = NSAlert()
                alert.messageText = L("workspace.no_update")
                alert.runModal()
                return
            }
            guard confirmWorkspaceUpdate(root) else {
                try manager.dismissUpdate(at: root)
                return
            }
            try manager.install(at: root)
            showCatalog(try GameCatalog.load(workspace: root), at: root)
            settingsError = ""
            let alert = NSAlert()
            alert.messageText = L("workspace.update_complete")
            alert.runModal()
        } catch {
            settingsError = error.localizedDescription
            status = error.localizedDescription
            output = status
            showOutput = true
            showWorkspaceInstallError(error)
        }
    }
    func chooseProject() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.message = L("ui.choose_workspace_folder")
        if panel.runModal() == .OK, let url = panel.url {
            editingSettings = settings
            editingSettings.workspace = url.path
            saveSettings()
        }
    }
}
