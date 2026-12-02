import SwiftUI

/// Inline Workshop editor shown inside the Command Center: entry list, canvas preview and inspector.
/// `status` shows the workspace validation result for the saved layout, owned by the host app.
struct WorkshopEditorView<Status: View>: View {
    @ObservedObject var model: WorkshopEditorModel
    let availableWidth: CGFloat
    let onOpenWindow: () -> Void
    let onClose: () -> Void
    @ViewBuilder let status: () -> Status

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            header
            if let error = model.loadError {
                Label(error, systemImage: "exclamationmark.triangle.fill").foregroundStyle(.orange)
            } else {
                if let error = model.saveError {
                    Label(error, systemImage: "exclamationmark.triangle.fill").foregroundStyle(.orange)
                }
                status()
                ScrollView(.horizontal) {
                    HStack(alignment: .top, spacing: 16) {
                        WorkshopLayoutList(model: model).frame(width: listWidth, alignment: .leading).frame(minHeight: 360)
                        WorkshopCanvasPanel(model: model).frame(width: canvasWidth)
                        WorkshopInspector(model: model).frame(width: inspectorWidth).frame(minHeight: 360)
                    }
                }
            }
        }
        .padding(20)
        .frame(width: availableWidth, alignment: .leading)
        .background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 12))
        .task { await model.open() }
        .onDisappear { model.close() }
        .confirmationDialog(L("workshop.discard_title"), isPresented: $model.confirmingClose) {
            Button(L("workshop.discard"), role: .destructive, action: onClose)
            Button(L("ui.cancel"), role: .cancel) {}
        } message: {
            Text(L("workshop.discard_message"))
        }
    }

    // Leave enough room for the segmented picker and inspector controls. When the
    // window is narrower, the horizontal scroll view exposes the remaining columns.
    private var contentWidth: CGFloat { max(availableWidth - 40, 360 + 320 + 220 + 32) }
    private var listWidth: CGFloat { min(400, max(360, contentWidth * 0.30)) }
    private var inspectorWidth: CGFloat { min(260, max(220, contentWidth * 0.24)) }
    private var canvasWidth: CGFloat { contentWidth - listWidth - inspectorWidth - 32 }

    private var header: some View {
        HStack(alignment: .firstTextBaseline, spacing: 12) {
            VStack(alignment: .leading, spacing: 3) {
                Text(L("ui.workshop")).font(.caption.weight(.semibold)).foregroundStyle(.secondary)
                Text(verbatim: model.gameName).font(.title3.bold())
                Text(verbatim: model.layoutFile.lastPathComponent + (model.isDirty ? " · " + L("workshop.unsaved") : ""))
                    .font(.caption).foregroundStyle(.secondary)
            }
            Spacer()
            Button(L("workshop.run_sample_data"), action: onOpenWindow)
                .help(L("workshop.run_sample_data_help"))
            Button(L("ui.save"), action: model.save)
                .keyboardShortcut("s", modifiers: .command)
                .buttonStyle(.borderedProminent)
                .disabled(!model.canSave)
                .help(L("workshop.save_help"))
            Button(L("workshop.close")) {
                if model.isDirty { model.confirmingClose = true } else { onClose() }
            }
            .keyboardShortcut(.cancelAction)
        }
    }
}
