import CoreGraphics
import Foundation

/// State of the inline Workshop editor for one game layout.
/// Edits change an in-memory `LayoutDraft`; each change writes the draft to a private
/// temporary file and asks the CLI for a new preview. Failed previews keep the last good one.
@MainActor
final class WorkshopEditorModel: ObservableObject {
    let gameName: String
    let profile: String
    let layoutFile: URL
    let workspace: URL

    @Published private(set) var draft: LayoutDraft?
    @Published private(set) var preview: CGImage?
    @Published private(set) var document: LayoutPreviewDocument?
    @Published private(set) var previewError: String?
    @Published private(set) var loadError: String?
    @Published private(set) var editError: String?
    @Published private(set) var saveError: String?
    @Published var tab: WorkshopTab = .components
    @Published private var selections: [WorkshopTab: LayoutDraft.Source] = [:]

    // Transient form input, kept here because the views cannot use `@State` (see WorkshopEditorHost).
    @Published var newComponentName = ""
    @Published var newText = ""
    @Published var newImageName = ""
    @Published private(set) var availableImages: [String] = []
    @Published private(set) var imageCatalogError: String?
    @Published var confirmingClose = false

    private let worker: WorkshopPreviewWorker
    private let draftDirectory: URL
    @Published private var savedData: Data?
    /// Parsed saved content, independent of whitespace and JSON formatting.
    private var savedRoot: LayoutJSON?
    /// Bytes of the draft whose preview last rendered; the CLI rejected anything else.
    @Published private var previewedData: Data?
    private var generation = 0
    private var pendingPreview: Task<Void, Never>?

    init(
        gameName: String, workspace: URL, profile: String, layoutFile: URL,
        loader: LayoutPreviewLoader = LayoutPreviewLoader()
    ) {
        self.gameName = gameName
        self.workspace = workspace
        self.profile = profile
        self.layoutFile = layoutFile
        worker = WorkshopPreviewWorker(loader: loader)
        draftDirectory = FileManager.default.temporaryDirectory.appendingPathComponent(
            "RetroCanvasWorkshop-\(UUID().uuidString)", isDirectory: true)
    }

    // MARK: - Lifecycle

    /// Reads the layout once; reappearing views keep the current draft.
    func open() async {
        guard draft == nil, loadError == nil else { return }
        do {
            let data = try Data(contentsOf: layoutFile)
            let loaded = try LayoutDraft(data: data)
            draft = loaded
            savedRoot = loaded.root
            savedData = data
        } catch {
            loadError = L("workshop.load_failed", ["error": String(describing: error)])
            return
        }
        await refreshPreview(using: nil)
        refreshImages()
    }

    func close() {
        pendingPreview?.cancel()
        try? FileManager.default.removeItem(at: draftDirectory)
    }

    var isDirty: Bool { draft.map { $0.root != savedRoot } ?? false }

    /// Only drafts the CLI has accepted and rendered can be saved.
    var canSave: Bool { isDirty && draft?.data == previewedData }

    // MARK: - Saving

    /// Writes the draft over the layout file. Refuses if the file changed on disk since it was opened,
    /// so edits made in a text editor or by a workspace update are never silently overwritten.
    func save() {
        guard canSave, let data = draft?.data else { return }
        do {
            let current = try Data(contentsOf: layoutFile)
            guard current == savedData else {
                saveError = L("workshop.changed_on_disk")
                return
            }
            try data.write(to: layoutFile, options: .atomic)
            savedData = data
            savedRoot = draft?.root
            saveError = nil
        } catch {
            saveError = L("workshop.save_failed", ["error": error.localizedDescription])
        }
    }

    // MARK: - Lists and selection

    func refreshImages() {
        do {
            availableImages = try WorkshopImageCatalog.load(
                workspace: workspace, profile: profile, layoutFile: layoutFile)
            imageCatalogError = nil
            if !availableImages.contains(newImageName) { newImageName = "" }
        } catch {
            availableImages = []
            newImageName = ""
            imageCatalogError = L(
                "workshop.images_load_failed", ["error": String(describing: error)])
        }
    }

    var catalog: [LayoutPreviewDocument.CatalogEntry] {
        (document?.catalog ?? []).sorted {
            $0.name.localizedStandardCompare($1.name) == .orderedAscending
        }
    }

    func canAddComponent(_ name: String) -> Bool {
        draft != nil && !name.isEmpty && !entries(in: .components).contains { $0.value == name }
    }

    func entries(in tab: WorkshopTab) -> [LayoutDraft.Entry] {
        draft?.entries(in: tab.list) ?? []
    }

    /// Compact names identify entries independently of their editable content.
    func title(of entry: LayoutDraft.Entry) -> String {
        entry.source.list == .components ? WorkshopItemName.compact(entry.name) : entry.name
    }

    var selectedEntry: LayoutDraft.Entry? {
        selections[tab].flatMap { draft?.entry(at: $0) }
    }

    func select(_ source: LayoutDraft.Source?) {
        selections[tab] = source
    }

    var selectionFrame: PixelRect? {
        guard let source = selectedEntry?.source, let document else { return nil }
        return WorkshopSelectionFrame.frame(of: source, in: document)
    }

    // MARK: - Edits

    func addComponent(_ name: String) { add { try $0.addComponent(name) } }

    func addText(_ text: String) { add { try $0.addText(WorkshopInputRules.sanitizedText(text)) } }

    func addImage(_ name: String) {
        guard availableImages.contains(name) else {
            editError = L("workshop.image_not_available")
            return
        }
        add { try $0.addImage(name) }
    }

    func remove(_ source: LayoutDraft.Source) {
        edit { $0.remove(source) }
        if selections[tab] == source { selections[tab] = nil }
    }

    /// The visible list combines root and container arrays. Keep moves within the
    /// original array so dragging never changes an item's coordinate system.
    func moveEntries(from offsets: IndexSet, to destination: Int) {
        let items = entries(in: tab)
        guard offsets.count == 1, let from = offsets.first, items.indices.contains(from) else {
            return
        }
        let source = items[from].source
        let group = items.indices.filter { items[$0].source.container == source.container }
        guard let first = group.first, let last = group.last,
            destination >= first, destination <= last + 1
        else { return }
        let target = destination - first - (destination > from ? 1 : 0)
        guard target != source.index else { return }

        func remap(_ old: LayoutDraft.Source?) -> LayoutDraft.Source? {
            guard let old, old.list == source.list, old.container == source.container else {
                return old
            }
            var index = old.index
            if index == source.index {
                index = target
            } else if source.index < target && index > source.index && index <= target {
                index -= 1
            } else if source.index > target && index >= target && index < source.index {
                index += 1
            }
            return LayoutDraft.Source(list: old.list, index: index, container: old.container)
        }
        selections[tab] = remap(selections[tab])
        edit { $0.move(source, to: target) }
    }

    func setPosition(_ source: LayoutDraft.Source, x: Int, y: Int) {
        edit { $0.setPosition(source, x: x, y: y) }
    }

    func setText(_ source: LayoutDraft.Source, text: String) {
        edit { $0.setText(source, text: WorkshopInputRules.sanitizedText(text)) }
    }

    func setImageName(_ source: LayoutDraft.Source, name: String) {
        guard availableImages.contains(name) else {
            editError = L("workshop.image_not_available")
            return
        }
        edit { $0.setImageName(source, name: name) }
    }

    private func add(_ change: (inout LayoutDraft) throws -> LayoutDraft.Source) {
        guard var updated = draft else { return }
        do {
            let source = try change(&updated)
            draft = updated
            selections[tab] = source
            draftChanged()
        } catch {
            editError = String(describing: error)
        }
    }

    private func edit(_ change: (inout LayoutDraft) -> Void) {
        guard var updated = draft else { return }
        change(&updated)
        guard updated != draft else { return }
        draft = updated
        draftChanged()
    }

    // MARK: - Preview

    private func draftChanged() {
        editError = nil
        pendingPreview?.cancel()
        pendingPreview = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(120))
            guard !Task.isCancelled, let self, let draft = self.draft else { return }
            await self.refreshPreview(using: draft)
        }
    }

    private func refreshPreview(using draft: LayoutDraft?) async {
        generation += 1
        let current = generation
        let data = draft?.data ?? savedData
        do {
            var layout: URL?
            if let draft {
                try FileManager.default.createDirectory(
                    at: draftDirectory, withIntermediateDirectories: true)
                let file = draftDirectory.appendingPathComponent("layout.json")
                try draft.data.write(to: file, options: .atomic)
                layout = file
            }
            let result = try await worker.preview(
                workspace: workspace, profile: profile, layout: layout)
            guard current == generation else { return }
            document = result.document
            preview = result.image
            previewError = nil
            previewedData = data
        } catch {
            guard current == generation else { return }
            previewError = String(describing: error)
        }
    }
}
