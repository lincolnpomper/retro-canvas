import AppKit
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
        let temporary = FileManager.default.temporaryDirectory.appendingPathComponent(
            "rc-capture-test-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: temporary, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: temporary) }
        let center = Center(initializeWorkspace: false)
        center.root = temporary
        precondition(
            !center.canCaptureMac && center.canCapture,
            "Mac capture must require an active test; console capture remains available")
        let sessionPrefix = temporary.appendingPathComponent("session with spaces ").path
        let session = sessionPrefix + "é"
        center.run(
            "Game session", "/bin/bash",
            [
                "-c",
                "printf '{\"version\":1,\"event\":\"session_started\",\"path\":\"%s\\303' \"$1\"; sleep .1; printf '\\251\"}\\n'; sleep 2; echo game-finished",
                "game", sessionPrefix,
            ], kind: .game)
        precondition(center.gameRunning && center.running && !center.canCapture)
        try await waitUntil { center.canCapture }
        precondition(
            center.canCaptureMac, "Mac capture did not become available for the active game test")
        precondition(center.gameSessionPath == session)
        precondition(
            center.captureMacArguments().last == session,
            "Capture did not target the active session")
        let marker = temporary.appendingPathComponent("capture complete")
        center.run(
            "Capture", "/bin/bash",
            ["-c", "echo captured > \"$1\"; sleep .2", "capture", marker.path], kind: .capture)
        precondition(center.gameRunning && center.captureRunning && !center.canCapture)
        center.run("Duplicate", "/bin/bash", ["-c", "exit 0"], kind: .capture)
        try await waitUntil { !center.captureRunning }
        precondition(FileManager.default.fileExists(atPath: marker.path), "Capture did not run")
        precondition(
            center.gameRunning && center.running && center.canCapture,
            "Capture stopped the game session")
        precondition(center.output.contains("Capture finished."), "Capture result was not reported")
        let top = temporary.appendingPathComponent("screenshot-test-top.png")
        let bottom = temporary.appendingPathComponent("screenshot-test-bottom.png")
        let bitmap = NSBitmapImageRep(
            bitmapDataPlanes: nil, pixelsWide: 1, pixelsHigh: 1, bitsPerSample: 8,
            samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB,
            bytesPerRow: 4, bitsPerPixel: 32)!
        let png = bitmap.representation(using: .png, properties: [:])!
        try png.write(to: top)
        try png.write(to: bottom)
        center.settings.screenshots = temporary.path
        center.run(
            "Capture images", "/bin/bash",
            [
                "-c",
                "printf '{\"version\":1,\"event\":\"capture_complete\",\"top\":\"%s\",\"bottom\":\"%s\"}\\n' \"$1\" \"$2\"",
                "capture", top.path, bottom.path,
            ], kind: .capture)
        try await waitUntil { !center.captureRunning }
        precondition(
            center.captureResult?.top == top && center.captureResult?.bottom == bottom,
            "Captured image pair was not presented")
        center.captureResult = nil
        let mismatch = try JSONSerialization.data(withJSONObject: [
            "version": 1, "event": "capture_complete", "top": top.path,
            "bottom": temporary.appendingPathComponent("screenshot-other-bottom.png").path,
        ])
        precondition(
            CaptureResult.fromOutput(
                String(decoding: mismatch, as: UTF8.self), directory: temporary.path) == nil,
            "Mismatched screenshot pair accepted")
        center.run("Failed capture", "/bin/bash", ["-c", "exit 7"], kind: .capture)
        try await waitUntil { !center.captureRunning }
        precondition(
            center.gameRunning && center.output.contains("Failed capture failed (exit 7)."))
        try await waitUntil { !center.running }
        precondition(!center.gameRunning && center.canCapture)
        precondition(!center.canCaptureMac, "Mac capture remained available after the game ended")
        let first = Game(id: "snes-super-metroid", layout: "snes/super-metroid/layout.json")
        let second = Game(
            id: "snes-super-mario-world", layout: "snes/super-mario-world/layout.json")
        precondition(
            center.workshopArguments(for: first) == [
                "--workspace", temporary.path, "workshop", first.id, "--scale", "2",
            ], "Workshop must use the game's active layout")
        center.selected = first
        center.workshopGameName = first.name
        center.run("Workshop", "/bin/bash", ["-c", "sleep 2"], kind: .workshop)
        precondition(center.workshopRunning && !center.busy)
        center.selected = second
        center.openWorkshop(for: second)
        precondition(
            center.workshopAlreadyOpen && center.workshopGameName == first.name,
            "Existing Workshop was not preserved")
        let duplicate = temporary.appendingPathComponent("duplicate")
        center.run(
            "Second Workshop", "/bin/bash", ["-c", "touch \"$1\"", "duplicate", duplicate.path],
            kind: .workshop)
        let validated = temporary.appendingPathComponent("validated")
        center.run(
            "Validate layout", "/bin/bash", ["-c", "touch \"$1\"", "validate", validated.path])
        try await waitUntil { !center.running }
        precondition(
            center.workshopRunning && FileManager.default.fileExists(atPath: validated.path),
            "Validation did not run alongside Workshop")
        precondition(
            !FileManager.default.fileExists(atPath: duplicate.path), "A second Workshop started")
        try await waitUntil { !center.workshopRunning }
        precondition(center.workshopGameName == nil)
        print(
            "PASS: concurrent capture, a single Workshop, navigation and validation alongside Workshop"
        )
    }
}
