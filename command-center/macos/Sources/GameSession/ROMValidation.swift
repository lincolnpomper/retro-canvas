import Foundation

enum ROMValidation {
    private struct Report: Decodable {
        struct Profile: Decodable { let id: String }
        let expected: String
        let matched: Bool
        let game: Profile?
    }

    static func matches(
        _ rom: URL, workspace: URL, gameID: String,
        cli: URL? = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli")
    ) throws -> Bool {
        guard let cli else { throw CocoaError(.fileNoSuchFile) }
        let process = Process()
        process.executableURL = cli
        process.arguments = [
            "--workspace", workspace.path, "rom", "identify", rom.path, "--expected", gameID,
            "--json",
        ]
        let output = Pipe()
        process.standardOutput = output
        process.standardError = output
        try process.run()
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        guard process.terminationReason == .exit,
            let report = try? JSONDecoder().decode(Report.self, from: data),
            report.expected == gameID
        else {
            let detail = String(decoding: data, as: UTF8.self).trimmingCharacters(
                in: .whitespacesAndNewlines)
            throw SettingsError.invalid(detail.isEmpty ? L("rom.invalid_report") : detail)
        }
        if process.terminationStatus == 0, report.matched, report.game?.id == gameID { return true }
        if process.terminationStatus == 1, !report.matched, report.game == nil { return false }
        throw SettingsError.invalid(L("rom.invalid_report"))
    }
}
