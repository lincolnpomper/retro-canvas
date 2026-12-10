import Foundation

@main struct ROMValidationTests {
    static func main() throws {
        let cli = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(
            "rc-rom-test-\(UUID().uuidString)")
        try FileManager.default.createDirectory(
            at: root.appendingPathComponent("profile/snes/example"),
            withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: root) }
        let rom = root.appendingPathComponent("any filename.sfc")
        try Data("abc".utf8).write(to: rom)
        try Data(
            #"{"version":1,"default":"snes/example/layout.json","profiles":{"snes-example":"snes/example/layout.json"}}"#
                .utf8
        )
        .write(to: root.appendingPathComponent("profile/index.json"))
        try Data("{}".utf8).write(
            to: root.appendingPathComponent("profile/snes/example/layout.json"))
        let profile = root.appendingPathComponent("profile/snes/example/profile.json")
        try Data(#"{"id":"snes-example","sha1":"a9993e364706816aba3e25717850c26c9cd0d89d"}"#.utf8)
            .write(to: profile)
        func check() throws -> Bool {
            try ROMValidation.matches(rom, workspace: root, gameID: "snes-example", cli: cli)
        }
        let matched = try check()
        precondition(matched)
        try Data("different".utf8).write(to: rom)
        let mismatch = try check()
        precondition(!mismatch)
        try Data("{".utf8).write(to: profile)
        do {
            _ = try check()
            preconditionFailure("An invalid profile must be reported as an error, not a mismatch")
        } catch is SettingsError {}
        print("PASS: shared ROM verifier match, mismatch, and error")
    }
}
