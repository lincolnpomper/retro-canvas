import SwiftUI

/// "In this layout" panel: one tab per entry kind, the entries of that kind, and a way to add more.
struct WorkshopLayoutList: View {
    @ObservedObject var model: WorkshopEditorModel

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text(L("workshop.in_this_layout")).font(.headline)
            Picker(L("workshop.in_this_layout"), selection: $model.tab) {
                ForEach(WorkshopTab.allCases) { tab in
                    Text(verbatim: tab.title).tag(tab)
                }
                .onChange(of: model.tab) { if model.tab == .images { model.refreshImages() } }
            }
            .pickerStyle(.segmented)
            .controlSize(.small)
            .labelsHidden()

            List(selection: Binding(get: { model.selectedEntry?.source }, set: { model.select($0) })) {
                ForEach(model.entries(in: model.tab)) { entry in
                    row(entry).tag(entry.source)
                }
            }
            .listStyle(.bordered)
            .overlay {
                if model.entries(in: model.tab).isEmpty {
                    Text(L("workshop.empty_list")).foregroundStyle(.secondary)
                }
            }

            addControls
            if let error = model.editError {
                Text(verbatim: error).font(.caption).foregroundStyle(.red)
            }
        }
    }

    private func row(_ entry: LayoutDraft.Entry) -> some View {
        let showsRemove = model.hoveredSource == entry.source || model.selectedEntry?.source == entry.source
        return HStack {
            Text(verbatim: model.title(of: entry).isEmpty ? " " : model.title(of: entry)).lineLimit(1)
            Spacer(minLength: 4)
            Button { model.remove(entry.source) } label: { Image(systemName: "xmark") }
                .buttonStyle(.borderless)
                .help(L("workshop.remove"))
                .accessibilityLabel(Text(L("workshop.remove")))
                // Hidden with opacity, not removed, so rows keep their height and the button stays accessible.
                .opacity(showsRemove ? 1 : 0)
                .allowsHitTesting(showsRemove)
        }
        // Keeps the remove button clear of the overlay scroll bar.
        .padding(.trailing, 14)
        .contentShape(Rectangle())
        .onHover { inside in
            if inside { model.hoveredSource = entry.source }
            else if model.hoveredSource == entry.source { model.hoveredSource = nil }
        }
    }

    @ViewBuilder private var addControls: some View {
        switch model.tab {
        case .components:
            HStack {
                Picker(L("workshop.add_component"), selection: $model.newComponentName) {
                    Text(L("workshop.choose_component")).tag("")
                    ForEach(model.catalog) {
                        Text(verbatim: WorkshopItemName.compact($0.name)).tag($0.name)
                            .disabled(!model.canAddComponent($0.name))
                    }
                }
                .labelsHidden()
                Button(L("workshop.add")) { model.addComponent(model.newComponentName); model.newComponentName = "" }
                    .disabled(!model.canAddComponent(model.newComponentName))
            }
        case .texts:
            HStack {
                TextField(L("workshop.new_text_placeholder"), text: $model.newText)
                    .onSubmit(addText)
                Button(L("workshop.add"), action: addText)
                    .disabled(model.newText.isEmpty)
            }
        case .images:
            HStack {
                Picker(L("workshop.image"), selection: $model.newImageName) {
                    Text(L("workshop.choose_image")).tag("")
                    ForEach(model.availableImages, id: \.self) {
                        Text(verbatim: WorkshopImageCatalog.filename($0)).tag($0)
                    }
                }
                .labelsHidden()
                Button(L("workshop.add"), action: addImage)
                    .disabled(!model.availableImages.contains(model.newImageName))
                Button { model.refreshImages() } label: { Image(systemName: "arrow.clockwise") }
                    .help(L("workshop.refresh_images"))
                    .accessibilityLabel(Text(L("workshop.refresh_images")))
            }
            if let error = model.imageCatalogError {
                Text(verbatim: error).font(.caption).foregroundStyle(.red)
            } else if model.availableImages.isEmpty {
                Text(L("workshop.no_decorations")).font(.caption).foregroundStyle(.secondary)
            }
        }
    }

    private func addText() {
        guard !model.newText.isEmpty else { return }
        model.addText(model.newText)
        model.newText = ""
    }

    private func addImage() {
        guard model.availableImages.contains(model.newImageName) else { return }
        model.addImage(model.newImageName)
        model.newImageName = ""
    }
}
