import SwiftUI

/// Shows a rendered preview at the largest integer scale that fits, without smoothing.
struct LayoutPreviewView: View {
    let image: CGImage?
    /// Optional screen-space box outlined over the preview, e.g. the selected element.
    var highlight: PixelRect? = nil

    var body: some View {
        GeometryReader { proxy in
            if let image {
                let scale = Self.integerScale(for: image, in: proxy.size)
                Image(decorative: image, scale: 1)
                    .interpolation(.none)
                    .resizable()
                    .frame(
                        width: CGFloat(image.width * scale), height: CGFloat(image.height * scale)
                    )
                    .overlay(alignment: .topLeading) {
                        if let highlight, !highlight.isEmpty {
                            Rectangle()
                                .strokeBorder(
                                    Color.accentColor,
                                    style: StrokeStyle(lineWidth: 2, dash: [4, 3])
                                )
                                .frame(
                                    width: CGFloat(highlight.width * scale) + 4,
                                    height: CGFloat(highlight.height * scale) + 4
                                )
                                .offset(
                                    x: CGFloat(highlight.x * scale) - 2,
                                    y: CGFloat(highlight.y * scale) - 2
                                )
                                .allowsHitTesting(false)
                        }
                    }
                    .frame(width: proxy.size.width, height: proxy.size.height)
            }
        }
        .background(.quaternary)
    }

    static func integerScale(for image: CGImage, in size: CGSize) -> Int {
        let fit = min(size.width / CGFloat(image.width), size.height / CGFloat(image.height))
        return max(1, Int(fit.rounded(.down)))
    }
}
