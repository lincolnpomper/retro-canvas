import Foundation
@main struct ROMValidationTests {
    static func main() throws {
        let root = FileManager.default.temporaryDirectory.appendingPathComponent("rc-rom-test-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: root.appendingPathComponent("profile/snes/example"), withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: root) }
        let rom = root.appendingPathComponent("any filename.sfc")
        try Data("abc".utf8).write(to: rom)
        let hash = try ROMValidation.sha1(rom)
        precondition(hash == "a9993e364706816aba3e25717850c26c9cd0d89d")
        let profile = root.appendingPathComponent("profile/snes/example/profile.json")
        try "{\"id\":\"snes-example\",\"sha1\":\"\(hash)\"}".write(to: profile, atomically: true, encoding: .utf8)
        let game = Game(id: "snes-example", layout: "snes/example/layout.json")
        let expected = try ROMValidation.expectedHash(workspace: root, game: game)
        precondition(hash == expected)
        try Data("different".utf8).write(to: rom)
        let changed = try ROMValidation.sha1(rom)
        precondition(changed != expected)
        print("PASS: known SHA-1, game profile and changed ROM")
    }
}
