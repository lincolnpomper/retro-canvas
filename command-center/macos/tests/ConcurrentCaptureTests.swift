import Foundation

@main struct ConcurrentCaptureTests {
    @MainActor static func waitUntil(_ predicate: @MainActor () -> Bool) async throws {
        for _ in 0..<100 {
            if predicate() { return }
            try await Task.sleep(nanoseconds: 50_000_000)
        }
        fatalError("Timed out waiting for process state")
    }
    @MainActor static func main() async throws {
        let temporary = FileManager.default.temporaryDirectory.appendingPathComponent("rc-capture-test-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: temporary, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: temporary) }
        let center = Center(initializeWorkspace: false)
        center.root = temporary
        let sessionPrefix = temporary.appendingPathComponent("session with spaces ").path
        let session = sessionPrefix + "é"
        center.run("Game session", "/bin/bash", ["-c", "printf 'Isolated session: %s\\303' \"$1\"; sleep .1; printf '\\251\\n'; sleep 2; echo game-finished", "game", sessionPrefix], kind: .game)
        precondition(center.gameRunning && center.running && !center.canCapture)
        try await waitUntil { center.canCapture }
        precondition(center.gameSessionPath == session)
        precondition(center.captureMacArguments().last == session, "Capture did not target the active session")
        let marker = temporary.appendingPathComponent("capture complete")
        center.run("Capture", "/bin/bash", ["-c", "echo captured > \"$1\"; sleep .2", "capture", marker.path], kind: .capture)
        precondition(center.gameRunning && center.captureRunning && !center.canCapture)
        center.run("Duplicate", "/bin/bash", ["-c", "exit 0"], kind: .capture)
        try await waitUntil { !center.captureRunning }
        precondition(FileManager.default.fileExists(atPath: marker.path), "Capture did not run")
        precondition(center.gameRunning && center.running && center.canCapture, "Capture stopped the game session")
        precondition(center.output.contains("Capture finished."), "Capture result was not reported")
        center.run("Failed capture", "/bin/bash", ["-c", "exit 7"], kind: .capture)
        try await waitUntil { !center.captureRunning }
        precondition(center.gameRunning && center.output.contains("Failed capture failed (exit 7)."))
        try await waitUntil { !center.running }
        precondition(!center.gameRunning && center.canCapture)
        let first = Game(id: "snes-super-metroid", layout: "snes/super-metroid/layout.json")
        let second = Game(id: "snes-super-mario-world", layout: "snes/super-mario-world/layout.json")
        precondition(center.workshopArguments(for: first) == ["--workshop", first.id, "--scale", "2"], "Workshop must use the game's active layout")
        center.selected = first
        center.workshopGameName = first.name
        center.run("Workshop", "/bin/bash", ["-c", "sleep 2"], kind: .workshop)
        precondition(center.workshopRunning && !center.busy)
        center.selected = second
        center.openWorkshop(for: second)
        precondition(center.workshopAlreadyOpen && center.workshopGameName == first.name, "Existing Workshop was not preserved")
        let duplicate = temporary.appendingPathComponent("duplicate")
        center.run("Second Workshop", "/bin/bash", ["-c", "touch \"$1\"", "duplicate", duplicate.path], kind: .workshop)
        let validated = temporary.appendingPathComponent("validated")
        center.run("Validate layout", "/bin/bash", ["-c", "touch \"$1\"", "validate", validated.path])
        try await waitUntil { !center.running }
        precondition(center.workshopRunning && FileManager.default.fileExists(atPath: validated.path), "Validation did not run alongside Workshop")
        precondition(!FileManager.default.fileExists(atPath: duplicate.path), "A second Workshop started")
        try await waitUntil { !center.workshopRunning }
        precondition(center.workshopGameName == nil)
        print("PASS: concurrent capture, a single Workshop, navigation and validation alongside Workshop")
    }
}
