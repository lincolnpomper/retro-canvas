import SwiftUI

/// "In this layout" panel: one tab per entry kind, the entries of that kind, and a way to add more.
struct WorkshopLayoutList: View {
    @ObservedObject var model: WorkshopEditorModel

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text(L("workshop.in_this_layout")).font(.headline)
            Picker(L("workshop.in_this_layout"), selection: $model.tab) {
                ForEach(WorkshopTab.allCases) { tab in
                    Text(verbatim: "\(tab.title) \(model.entries(in: tab).count)").tag(tab)
                }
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
            VStack(alignment: .leading, spacing: 2) {
                Text(verbatim: model.title(of: entry).isEmpty ? " " : model.title(of: entry)).lineLimit(1)
                Text(verbatim: position(of: entry)).font(.caption.monospacedDigit()).foregroundStyle(.secondary)
            }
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

    private func position(of entry: LayoutDraft.Entry) -> String {
        let base = "x \(entry.editsX ? String(entry.x) : "–")  y \(entry.editsY ? String(entry.y) : "–")"
        guard let container = entry.source.container else { return base }
        return base + " · " + L("workshop.in_group", ["index": String(container + 1)])
    }

    @ViewBuilder private var addControls: some View {
        switch model.tab {
        case .components:
            HStack {
                Picker(L("workshop.add_component"), selection: $model.newComponentName) {
                    Text(L("workshop.choose_component")).tag("")
                    ForEach(model.catalog) { Text(verbatim: $0.label).tag($0.name) }
                }
                .labelsHidden()
                Button(L("workshop.add")) { model.addComponent(model.newComponentName); model.newComponentName = "" }
                    .disabled(model.newComponentName.isEmpty)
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
                TextField(L("workshop.new_image_placeholder"), text: $model.newImageName)
                    .onSubmit(addImage)
                Button(L("workshop.add"), action: addImage)
                    .disabled(!WorkshopInputRules.isValidImageName(model.newImageName))
            }
        }
    }

    private func addText() {
        guard !model.newText.isEmpty else { return }
        model.addText(model.newText)
        model.newText = ""
    }

    private func addImage() {
        guard WorkshopInputRules.isValidImageName(model.newImageName) else { return }
        model.addImage(model.newImageName)
        model.newImageName = ""
    }
}
