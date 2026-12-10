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
        try fm.createDirectory(
            at: root.appendingPathComponent("profile/snes/game"), withIntermediateDirectories: true)
        try fm.createDirectory(
            at: root.appendingPathComponent("scripts"), withIntermediateDirectories: true)
        let script = root.appendingPathComponent("scripts/validate-layouts.sh")
        try Data(
            """
            #!/bin/bash
            echo check >> checks.txt
            if grep -q STRUCTURE profile/snes/game/layout.json; then
                echo '{"ok":false,"layouts":[{"issues":[{"kind":"invalid_layout","path":"components1","message":"unknown property"},{"kind":"invalid_layout","path":"texts[0].y","message":"y outside allowed range"}],"allowed_overlaps":[]}]}'
                exit 2
            fi
            if grep -q BAD profile/snes/game/layout.json; then
                echo '{"ok":false,"layouts":[{"issues":[{"kind":"outside_canvas","component":"sprite"}],"allowed_overlaps":[]}]}'
                exit 1
            fi
            echo '{"ok":true,"layouts":[{"issues":[],"allowed_overlaps":[]}]}'
            """.utf8
        ).write(to: script)
        try fm.setAttributes([.posixPermissions: 0o755], ofItemAtPath: script.path)
        let layout = root.appendingPathComponent("profile/snes/game/layout.json")
        try Data("OK".utf8).write(to: layout)
        let validator = LayoutValidation(executable: script)
        validator.select(
            workspace: root, game: Game(id: "snes-game", layout: "snes/game/layout.json"))
        try await waitFor { validator.state == .valid }
        print("Initial validation completed")
        try Data("BAD".utf8).write(to: layout, options: .atomic)
        try await waitFor { validator.state == .issues }
        print("File change detected")
        precondition(validator.details.contains("Outside canvas"))
        try Data("STRUCTURE".utf8).write(to: layout, options: .atomic)
        try await waitFor { validator.state == .issues && validator.details.contains("texts[0].y") }
        precondition(validator.details.contains("components1: unknown property"))
        precondition(validator.details.contains("texts[0].y: y outside allowed range"))
        try Data("OK".utf8).write(to: layout, options: .atomic)
        try await waitFor {
            validator.state == .valid && validator.details.contains("passed validation")
        }
        validator.select(workspace: nil, game: nil)
        precondition(validator.state == .waiting)
        print("PASS: native file events, atomic replacement, validation and issue recovery")
    }
}
