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
                PixelStepperField(title: L("workshop.x"), value: entry.x, range: LayoutDraft.xRange, isEnabled: entry.editsX) {
                    model.setPosition(entry.source, x: $0, y: entry.y)
                }
                PixelStepperField(title: L("workshop.y"), value: entry.y, range: LayoutDraft.yRange, isEnabled: entry.editsY) {
                    model.setPosition(entry.source, x: entry.x, y: $0)
                }
                if !entry.editsX || !entry.editsY {
                    Text(L("workshop.aligned_help")).font(.caption).foregroundStyle(.secondary)
                }
                Spacer(minLength: 0)
                Button(role: .destructive) { model.remove(entry.source) } label: { Label(L("workshop.remove"), systemImage: "trash") }
            } else {
                Text(L("workshop.nothing_selected")).foregroundStyle(.secondary)
                Spacer(minLength: 0)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
    }

    @ViewBuilder private func content(for entry: LayoutDraft.Entry) -> some View {
        switch entry.source.list {
        case .components:
            EmptyView()
        case .texts:
            TextField(L("workshop.text"), text: Binding(get: { entry.value }, set: { model.setText(entry.source, text: $0) }))
            Text(L("workshop.text_help")).font(.caption).foregroundStyle(.secondary)
        case .images:
            TextField(L("workshop.image"), text: $model.imageNameInput)
                .onAppear { model.imageNameInput = entry.value }
                .onChange(of: entry.source) { model.imageNameInput = entry.value }
                .onChange(of: model.imageNameInput) { model.setImageName(entry.source, name: model.imageNameInput) }
            if WorkshopInputRules.isValidImageName(model.imageNameInput) {
                Text(L("workshop.image_help")).font(.caption).foregroundStyle(.secondary)
            } else {
                Text(L("workshop.image_name_invalid")).font(.caption).foregroundStyle(.red)
            }
        }
    }
}
