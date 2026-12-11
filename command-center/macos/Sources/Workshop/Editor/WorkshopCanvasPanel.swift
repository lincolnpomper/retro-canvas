import SwiftUI

private final class PreviewGeometry: ObservableObject {
    @Published var size: CGSize = .zero
}

/// Native canvas preview with the selected entry outlined. Keeps the last good image when a preview fails.
struct WorkshopCanvasPanel: View {
    @ObservedObject var model: WorkshopEditorModel
    @StateObject private var geometry = PreviewGeometry()

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text(L("workshop.canvas_preview")).font(.headline)
                if let canvas = model.document?.canvas {
                    Text(verbatim: "\(canvas.width)×\(canvas.height)").font(
                        .caption.monospacedDigit()
                    ).foregroundStyle(.secondary)
                }
                if let image = model.preview, geometry.size.width > 0, geometry.size.height > 0 {
                    Text(
                        verbatim:
                            "\(LayoutPreviewView.integerScale(for: image, in: geometry.size))x"
                    )
                    .font(.caption.monospacedDigit()).foregroundStyle(.secondary)
                }
                Spacer()
                Text(L("workshop.simulated_data")).font(.caption).padding(.horizontal, 8).padding(
                    .vertical, 3
                )
                .background(.quaternary, in: Capsule())
            }
            LayoutPreviewView(image: model.preview, highlight: model.selectionFrame)
                .aspectRatio(4.0 / 3.0, contentMode: .fit)
                .onGeometryChange(for: CGSize.self) {
                    $0.size
                } action: {
                    geometry.size = $0
                }
                .clipShape(RoundedRectangle(cornerRadius: 6))
                .overlay {
                    if model.preview == nil && model.previewError == nil && model.loadError == nil {
                        ProgressView()
                    }
                }
            if let error = model.previewError {
                Label {
                    Text(L("workshop.preview_failed", ["error": error])).textSelection(.enabled)
                } icon: {
                    Image(systemName: "exclamationmark.triangle.fill").foregroundStyle(.orange)
                }
                .font(.caption)
            }
        }
    }
}
