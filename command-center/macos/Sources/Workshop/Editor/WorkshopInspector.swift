import SwiftUI

/// Edits the selected entry: its text or image name, and its position in pixels.
struct WorkshopInspector: View {
    @ObservedObject var model: WorkshopEditorModel

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            if let entry = model.selectedEntry {
                Text(verbatim: model.title(of: entry)).font(.title3.bold()).lineLimit(2)
                content(for: entry)
                Divider()
                Text(L("workshop.position")).font(.subheadline.weight(.semibold))
                positionFields(for: entry)
                if !entry.editsX || !entry.editsY {
                    Text(L("workshop.aligned_help")).font(.caption).foregroundStyle(.secondary)
                }
                Spacer(minLength: 0)
                Button(role: .destructive) {
                    model.remove(entry.source)
                } label: {
                    Label(L("workshop.remove"), systemImage: "trash")
                }
            } else {
                Text(L("workshop.nothing_selected")).foregroundStyle(.secondary)
                Spacer(minLength: 0)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
    }

    @ViewBuilder private func positionFields(for entry: LayoutDraft.Entry) -> some View {
        PixelStepperField(
            title: L("workshop.x"), value: entry.x, range: LayoutDraft.xRange,
            isEnabled: entry.editsX
        ) {
            model.setPosition(entry.source, x: $0, y: entry.y)
        }
        PixelStepperField(
            title: L("workshop.y"), value: entry.y, range: LayoutDraft.yRange,
            isEnabled: entry.editsY
        ) {
            model.setPosition(entry.source, x: entry.x, y: $0)
        }
    }

    @ViewBuilder private func content(for entry: LayoutDraft.Entry) -> some View {
        switch entry.source.list {
        case .components:
            EmptyView()
        case .texts:
            TextField(
                L("workshop.text"),
                text: Binding(get: { entry.value }, set: { model.setText(entry.source, text: $0) }))
            Text(L("workshop.text_help")).font(.caption).foregroundStyle(.secondary)
        case .images:
            let current = LayoutDraft.fileName(forImage: entry.value)
            Picker(
                L("workshop.image"),
                selection: Binding(
                    get: { current },
                    set: {
                        model.setImageName(entry.source, name: $0)
                    })
            ) {
                if !model.availableImages.contains(current) {
                    Text(verbatim: WorkshopImageCatalog.filename(current)).tag(current)
                }
                ForEach(model.availableImages, id: \.self) {
                    Text(verbatim: WorkshopImageCatalog.filename($0)).tag($0)
                }
            }
        }
    }
}
