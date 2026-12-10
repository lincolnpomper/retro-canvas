import Foundation

/// Edit → preview → save flow of the inline Workshop editor against the real CLI.
/// The layout is copied to a temporary file so the repository is never modified.
@main struct WorkshopEditorModelTests {
    @MainActor static func main() async throws {
        let cli = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
        let sourceWorkspace = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
            .standardizedFileURL
        let directory = FileManager.default.temporaryDirectory.appendingPathComponent(
            "rc-editor-tests-\(UUID().uuidString)", isDirectory: true)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: directory) }
        let workspace = directory.appendingPathComponent("workspace")
        try FileManager.default.createDirectory(at: workspace, withIntermediateDirectories: true)
        for item in ["profile", "workshop"] {
            try FileManager.default.copyItem(
                at: sourceWorkspace.appendingPathComponent(item),
                to: workspace.appendingPathComponent(item))
        }
        let layoutFile = directory.appendingPathComponent("layout.json")
        try FileManager.default.copyItem(
            at: workspace.appendingPathComponent("profile/gba/metroid-fusion/layout.json"),
            to: layoutFile)
        // Existing layouts can have valid formatting unlike the editor's writer.
        let original = try Data(contentsOf: layoutFile)
        let compact = try JSONSerialization.data(
            withJSONObject: JSONSerialization.jsonObject(with: original))
        try compact.write(to: layoutFile)
        let package = workspace.appendingPathComponent("profile/gba/metroid-fusion")
        let decorations = package.appendingPathComponent("images/decorations")
        try FileManager.default.createDirectory(at: decorations, withIntermediateDirectories: true)
        let tile = sourceWorkspace.appendingPathComponent("tests/fixtures/green.png")
        try FileManager.default.copyItem(
            at: tile, to: decorations.appendingPathComponent("Frame 2.png"))
        try Data().write(to: decorations.appendingPathComponent("ignored.jpg"))

        let model = WorkshopEditorModel(
            gameName: "Metroid Fusion", workspace: workspace, profile: "gba-metroid-fusion",
            layoutFile: layoutFile, loader: LayoutPreviewLoader(executable: cli))
        defer { model.close() }
        await model.open()
        precondition(
            model.loadError == nil && model.preview != nil,
            "opening must load and preview the saved layout")
        precondition(
            !model.isDirty && !model.canSave,
            "opening a differently formatted layout is not an edit")
        for tab in WorkshopTab.allCases {
            model.tab = tab
            for entry in model.entries(in: tab) {
                model.select(entry.source)
                precondition(!model.isDirty, "selecting entries must not mark the layout dirty")
            }
        }
        model.tab = .components
        precondition(
            model.availableImages == ["images/decorations/Frame 2.png"],
            "only decorative PNGs are offered, not component images")
        precondition(WorkshopImageCatalog.filename(model.availableImages[0]) == "Frame 2.png")
        precondition(model.title(of: model.entries(in: .texts)[0]) == "textTitle")
        let component = model.entries(in: .components)[0]
        precondition(model.title(of: component) == WorkshopItemName.compact(component.value))
        precondition(
            !model.canAddComponent(component.value),
            "a used component must be disabled in the picker")
        if let available = model.catalog.first(where: { model.canAddComponent($0.name) }) {
            model.addComponent(available.name)
            precondition(!model.canAddComponent(available.name), "adding disables the component")
            model.remove(model.selectedEntry!.source)
            precondition(
                model.canAddComponent(available.name),
                "removing makes the component available again")
        }

        model.tab = .texts
        let originalTexts = model.entries(in: .texts)
        precondition(originalTexts.count >= 2)
        model.select(originalTexts[0].source)
        model.moveEntries(from: IndexSet(integer: 0), to: 2)
        precondition(
            model.entries(in: .texts)[1].value == originalTexts[0].value,
            "dragging changes the JSON array order")
        precondition(
            model.selectedEntry?.value == originalTexts[0].value, "selection follows the moved item"
        )
        model.moveEntries(from: IndexSet(integer: 1), to: 0)
        precondition(model.entries(in: .texts).map(\.value) == originalTexts.map(\.value))
        model.addText("HELLO {x}")
        precondition(
            model.isDirty && model.selectedEntry?.value == "HELLO x",
            "added text must be sanitized and selected")
        precondition(!model.canSave, "saving must wait for the preview of the latest change")
        let addedName = model.title(of: model.selectedEntry!)
        model.setText(model.selectedEntry!.source, text: "HELLO AGAIN")
        precondition(
            model.title(of: model.selectedEntry!) == addedName,
            "a text's name is independent of its value")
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
        precondition(
            model.saveError != nil && model.isDirty,
            "a file changed on disk must not be overwritten")
        let untouched = try Data(contentsOf: layoutFile)
        precondition(untouched == external)
        model.tab = .images
        let image = model.availableImages[0]
        model.addImage(image)
        model.addImage(image)
        precondition(model.entries(in: .images).count == 2, "decorations may be reused")
        try await waitUntil { model.canSave }
        precondition(
            model.entries(in: .images).allSatisfy {
                LayoutDraft.fileName(forImage: $0.value) == image
            })
        try FileManager.default.copyItem(
            at: tile, to: decorations.appendingPathComponent("frame3.png"))
        model.refreshImages()
        precondition(model.availableImages.count == 2, "refresh discovers newly copied files")
        try FileManager.default.createSymbolicLink(
            at: decorations.appendingPathComponent("outside.png"), withDestinationURL: tile)
        model.refreshImages()
        precondition(model.availableImages.count == 2, "external symlinks are not offered")
        let fallback = try WorkshopImageCatalog.load(
            workspace: workspace, profile: "snes-super-metroid",
            layoutFile: workspace.appendingPathComponent("unused-draft/layout.json"))
        precondition(
            fallback == ["images/decorations/border.png"],
            "external drafts use the registered game package")
        print("PASS: Workshop editor edit, preview and save")
    }

    @MainActor static func waitUntil(_ condition: () -> Bool) async throws {
        for _ in 0..<200 where !condition() { try await Task.sleep(for: .milliseconds(50)) }
        precondition(condition(), "timed out waiting for the preview")
    }
}
