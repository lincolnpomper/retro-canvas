import Foundation

extension Center {
    /// Development builds made with `build.sh --skip-console` omit the Linux console executables.
    var consoleBinariesBundled: Bool {
        guard let console = Bundle.main.resourceURL?.appendingPathComponent("console") else { return false }
        return ["retro-canvas", "retro-canvas-console-launcher", "retro-canvas-console-installer"].allSatisfy {
            FileManager.default.isExecutableFile(atPath: console.appendingPathComponent($0).path)
        }
    }
    func deploy() {
        guard consoleBinariesBundled, let selected, let root, let resources = Bundle.main.resourceURL, !settings.console_host.isEmpty, !remoteROM.isEmpty else { return }
        let executable = resources.appendingPathComponent("bin/retro-canvas-cli").path
        let console = resources.appendingPathComponent("console")
        var args = ["--workspace", root.path, "console-deploy", "--host", settings.console_host, "--game", selected.id, "--rom", remoteROM,
                    "--renderer", console.appendingPathComponent("retro-canvas").path,
                    "--launcher", console.appendingPathComponent("retro-canvas-console-launcher").path,
                    "--installer", console.appendingPathComponent("retro-canvas-console-installer").path]
        if !remoteSave.isEmpty { args += ["--save", remoteSave] }
        deploySheet = false; run(L("ui.deploy_to_console_2"), executable, args)
    }
}
