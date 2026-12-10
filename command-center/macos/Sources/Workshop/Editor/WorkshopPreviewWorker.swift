import CoreGraphics
import Foundation

/// Serially loads and renders previews off the main thread. The renderer's image cache
/// is only touched from this queue.
final class WorkshopPreviewWorker: @unchecked Sendable {
    struct Result {
        let document: LayoutPreviewDocument
        let image: CGImage
    }

    private let loader: LayoutPreviewLoader
    private let renderer = LayoutPreviewRenderer()
    private let queue = DispatchQueue(label: "RetroCanvas.WorkshopPreview")

    init(loader: LayoutPreviewLoader) {
        self.loader = loader
    }

    /// `layout` is a draft file; nil previews the saved profile layout.
    func preview(workspace: URL, profile: String, layout: URL?) async throws -> Result {
        try await withCheckedThrowingContinuation { continuation in
            queue.async { [self] in
                continuation.resume(
                    with: Swift.Result {
                        let document = try loader.load(
                            workspace: workspace, profile: profile, layout: layout)
                        return Result(document: document, image: try renderer.render(document))
                    })
            }
        }
    }
}
