import SwiftUI

/// Inline Workshop editor shown inside the Command Center: entry list, canvas preview and inspector.
/// `status` shows the workspace validation result for the saved layout, owned by the host app.
struct WorkshopEditorView<Status: View>: View {
    @ObservedObject var model: WorkshopEditorModel
    let availableWidth: CGFloat
    let onClose: () -> Void
    @ViewBuilder let status: () -> Status

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            if let error = model.loadError {
                Label(error, systemImage: "exclamationmark.triangle.fill").foregroundStyle(.orange)
            } else {
                if let error = model.saveError {
                    Label(error, systemImage: "exclamationmark.triangle.fill").foregroundStyle(
                        .orange)
                }
                status()
                ScrollView(.horizontal) {
                    HStack(alignment: .top, spacing: 16) {
                        WorkshopLayoutList(model: model).frame(
                            width: listWidth, alignment: .leading
                        ).frame(minHeight: 360)
                        WorkshopCanvasPanel(model: model).frame(width: canvasWidth)
                        WorkshopInspector(model: model).frame(width: inspectorWidth).frame(
                            minHeight: 360)
                    }
                    // Native focus rings extend outside control bounds; keep them
                    // inside the scroll view's clipped content area.
                    .padding(4)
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

    // Leave enough room for the item list and inspector controls. When the
    // window is narrower, the horizontal scroll view exposes the remaining columns.
    private var contentWidth: CGFloat { max(availableWidth - 40, listWidth + 320 + 220 + 32) }
    private let listWidth: CGFloat = 230
    private var inspectorWidth: CGFloat { min(260, max(220, contentWidth * 0.24)) }
    private var canvasWidth: CGFloat { contentWidth - listWidth - inspectorWidth - 32 }

}

/// Hosted outside the page scroll view so editing actions remain available.
struct WorkshopEditorToolbar: View {
    @ObservedObject var model: WorkshopEditorModel
    let onOpenWindow: () -> Void
    let onClose: () -> Void

    var body: some View {
        HStack(alignment: .firstTextBaseline, spacing: 12) {
            Button(L("workshop.run_sample_data"), action: onOpenWindow)
                .help(L("workshop.run_sample_data_help"))
            Button(L("ui.save"), action: model.save)
                .keyboardShortcut("s", modifiers: .command)
                .buttonStyle(.borderedProminent)
                .disabled(!model.canSave)
                .help(L("workshop.save_help"))
            Button(L("ui.close")) {
                if model.isDirty { model.confirmingClose = true } else { onClose() }
            }
            .keyboardShortcut(.cancelAction)
        }
    }
}
