import Foundation

struct Game: Equatable {
    let id: String
    let layout: String
    var folder: String { (layout as NSString).deletingLastPathComponent }
}

@main struct LayoutValidationTests {
    @MainActor static func waitFor(_ condition: @MainActor () -> Bool) async throws {
        for _ in 0..<100 {
            if condition() { return }
            try await Task.sleep(nanoseconds: 100_000_000)
        }
        fatalError("Timed out waiting for validation")
    }
    @MainActor static func main() async throws {
        let fm = FileManager.default
        let root = fm.temporaryDirectory.appendingPathComponent("rc-watch-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: root) }
        try fm.createDirectory(at: root.appendingPathComponent("profile/snes/game"), withIntermediateDirectories: true)
        try fm.createDirectory(at: root.appendingPathComponent("scripts"), withIntermediateDirectories: true)
        let script = root.appendingPathComponent("scripts/validate-layouts.sh")
        try Data("#!/bin/bash\necho check >> checks.txt\nif grep -q BAD profile/snes/game/layout.json; then echo '{\"ok\":false,\"layouts\":[{\"issues\":[{\"kind\":\"outside_canvas\",\"component\":\"sprite\"}],\"allowed_overlaps\":[]}]}'; exit 1; fi\necho '{\"ok\":true,\"layouts\":[{\"issues\":[],\"allowed_overlaps\":[]}]}'\n".utf8).write(to: script)
        try fm.setAttributes([.posixPermissions: 0o755], ofItemAtPath: script.path)
        let layout = root.appendingPathComponent("profile/snes/game/layout.json")
        try Data("OK".utf8).write(to: layout)
        let validator = LayoutValidation(executable: script)
        validator.select(workspace: root, game: Game(id: "snes-game", layout: "snes/game/layout.json"))
        try await waitFor { validator.state == .valid }
        print("Initial validation completed")
        try Data("BAD".utf8).write(to: layout, options: .atomic)
        try await waitFor { validator.state == .issues }
        print("File change detected")
        precondition(validator.details.contains("Outside canvas"))
        try Data("OK".utf8).write(to: layout, options: .atomic)
        try await waitFor { validator.state == .valid && validator.details.contains("passed validation") }
        validator.select(workspace: nil, game: nil)
        precondition(validator.state == .waiting)
        print("PASS: native file events, atomic replacement, validation and issue recovery")
    }
}
