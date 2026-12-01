import Foundation

/// Edit → preview → save flow of the inline Workshop editor against the real CLI.
/// The layout is copied to a temporary file so the repository is never modified.
@main struct WorkshopEditorModelTests {
    @MainActor static func main() async throws {
        let cli = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
        let workspace = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true).standardizedFileURL
        let directory = FileManager.default.temporaryDirectory.appendingPathComponent("rc-editor-tests-\(UUID().uuidString)", isDirectory: true)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: directory) }
        let layoutFile = directory.appendingPathComponent("layout.json")
        try FileManager.default.copyItem(at: workspace.appendingPathComponent("profile/gba/metroid-fusion/layout.json"), to: layoutFile)

        let model = WorkshopEditorModel(gameName: "Metroid Fusion", workspace: workspace, profile: "gba-metroid-fusion",
                                        layoutFile: layoutFile, loader: LayoutPreviewLoader(executable: cli))
        defer { model.close() }
        await model.open()
        precondition(model.loadError == nil && model.preview != nil, "opening must load and preview the saved layout")
        precondition(!model.isDirty && !model.canSave)

        model.tab = .texts
        model.addText("HELLO {x}")
        precondition(model.isDirty && model.selectedEntry?.value == "HELLO x", "added text must be sanitized and selected")
        precondition(!model.canSave, "saving must wait for the preview of the latest change")
        try await waitUntil { model.canSave }
        model.save()
        precondition(model.saveError == nil && !model.isDirty)
        let written = try Data(contentsOf: layoutFile)
        precondition(written == model.draft?.data, "save must write the draft bytes")

        model.tab = .components
        model.addComponent("not_a_component")
        try await waitUntil { model.previewError != nil }
        precondition(model.isDirty && !model.canSave, "a draft the CLI rejects must not be savable")
        model.remove(model.selectedEntry!.source)
        precondition(!model.isDirty, "removing the bad component restores the saved draft")

        model.tab = .texts
        let text = model.entries(in: .texts).last!
        model.setPosition(text.source, x: text.x + 1, y: text.y)
        try await waitUntil { model.canSave }
        let external = Data("{}\n".utf8)
        try external.write(to: layoutFile)
        model.save()
        precondition(model.saveError != nil && model.isDirty, "a file changed on disk must not be overwritten")
        let untouched = try Data(contentsOf: layoutFile)
        precondition(untouched == external)
        print("PASS: Workshop editor edit, preview and save")
    }

    @MainActor static func waitUntil(_ condition: () -> Bool) async throws {
        for _ in 0..<200 where !condition() { try await Task.sleep(for: .milliseconds(50)) }
        precondition(condition(), "timed out waiting for the preview")
    }
}
