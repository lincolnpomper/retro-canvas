import AppKit
import SwiftUI

/// "In this layout" panel: one tab per entry kind, the entries of that kind, and a way to add more.
struct WorkshopLayoutList: View {
    @ObservedObject var model: WorkshopEditorModel

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text(L("workshop.in_this_layout")).font(.headline)
            HStack(spacing: 0) {
                ForEach(WorkshopTab.allCases) { tab in
                    Button {
                        model.tab = tab
                    } label: {
                        Text(verbatim: tab.title)
                            .fixedSize(horizontal: true, vertical: false)
                            .padding(.horizontal, 8)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 4)
                            .background {
                                if model.tab == tab {
                                    RoundedRectangle(cornerRadius: 5).fill(Color.accentColor)
                                }
                            }
                            .foregroundStyle(model.tab == tab ? Color.white : Color.primary)
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(model.tab == tab ? .isSelected : [])
                }
            }
            .background(.quaternary, in: RoundedRectangle(cornerRadius: 5))
            .onChange(of: model.tab) { if model.tab == .images { model.refreshImages() } }

            List(selection: Binding(get: { model.selectedEntry?.source }, set: { model.select($0) })) {
                ForEach(model.entries(in: model.tab)) { entry in
                    row(entry).tag(entry.source)
                }
                .onMove(perform: model.moveEntries)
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
                ComponentPicker(model: model)
                    .frame(minWidth: 0, maxWidth: .infinity)
                    .accessibilityLabel(Text(L("workshop.add_component")))
                Button {
                    model.addComponent(model.newComponentName)
                    model.newComponentName = ""
                } label: {
                    Image(systemName: "plus")
                }
                .help(L("workshop.add_component"))
                .accessibilityLabel(Text(L("workshop.add_component")))
                .fixedSize()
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

/// AppKit menu items explicitly carry their enabled state; SwiftUI's macOS
/// Picker does not consistently propagate .disabled on individual choices.
private struct ComponentPicker: NSViewRepresentable {
    @ObservedObject var model: WorkshopEditorModel

    func makeCoordinator() -> Coordinator { Coordinator(model: model) }

    func makeNSView(context: Context) -> NSPopUpButton {
        let button = NSPopUpButton(frame: .zero, pullsDown: false)
        button.target = context.coordinator
        button.action = #selector(Coordinator.select(_:))
        button.menu?.autoenablesItems = false
        button.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        return button
    }

    func sizeThatFits(_ proposal: ProposedViewSize, nsView: NSPopUpButton, context: Context) -> CGSize? {
        CGSize(width: proposal.width ?? nsView.intrinsicContentSize.width,
               height: nsView.intrinsicContentSize.height)
    }

    func updateNSView(_ button: NSPopUpButton, context: Context) {
        context.coordinator.model = model
        button.removeAllItems()
        button.addItem(withTitle: L("ui.components"))
        button.lastItem?.representedObject = ""
        for component in model.catalog {
            button.addItem(withTitle: WorkshopItemName.compact(component.name))
            button.lastItem?.representedObject = component.name
            button.lastItem?.isEnabled = model.canAddComponent(component.name)
        }
        let selected = button.itemArray.firstIndex { ($0.representedObject as? String) == model.newComponentName } ?? 0
        button.selectItem(at: selected)
    }

    final class Coordinator: NSObject {
        var model: WorkshopEditorModel
        init(model: WorkshopEditorModel) { self.model = model }

        @MainActor @objc func select(_ sender: NSPopUpButton) {
            model.newComponentName = sender.selectedItem?.representedObject as? String ?? ""
        }
    }
}
