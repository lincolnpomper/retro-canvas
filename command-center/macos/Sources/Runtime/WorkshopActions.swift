import Foundation

extension Center {
    func workshopArguments(for game: Game) -> [String] {
        ["--workspace", root?.path ?? "", "workshop", game.id, "--scale", String(scale)]
    }
    func openWorkshop(for game: Game) {
        if workshopRunning {
            workshopAlreadyOpen = true
            return
        }
        recheckRequirements()
        guard !busy, workshopReady else { return }
        guard
            let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli")
                .path,
            FileManager.default.isExecutableFile(atPath: executable)
        else {
            status = L("message.the_bundled_workshop_executable_is_unavailable_reinstall_the")
            output = status
            showOutput = true
            return
        }
        let args = workshopArguments(for: game)
        workshopGameName = game.name
        run(L("message.workshop"), executable, args, kind: .workshop)
    }
}
