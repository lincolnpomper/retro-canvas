import CoreGraphics
import Foundation

/// Draws a `LayoutPreviewDocument` following the drawing rules in CONTRACTS.md.
/// Close to the Canvas SDL panel but not pixel-exact; the separate Workshop window stays the exact reference.
final class LayoutPreviewRenderer {
    private struct CachedImage {
        let modified: Date?
        let image: PixelImage
    }

    private var cache: [String: CachedImage] = [:]

    func render(_ document: LayoutPreviewDocument) throws -> CGImage {
        let target = PixelCanvas(width: document.screen.width, height: document.screen.height)
        let canvas = document.canvas
        let canvasRect = PixelRect(
            x: canvas.x, y: canvas.y, width: canvas.width, height: canvas.height)
        target.clip = canvasRect
        if let color = PixelColor(hex: canvas.backgroundColor) {
            target.fill(canvasRect, color: color)
        }
        if let background = canvas.backgroundImage {
            let image = try image(at: background)
            target.draw(image, source: image.bounds, destination: canvasRect)
        }

        for element in document.elements where element.visible {
            switch element.type {
            case .text:
                try drawText(element, document: document, on: target)
            case .image, .stateImage:
                try drawImage(element, canvas: canvas, on: target)
            case .imageBar:
                try drawBar(element, canvas: canvas, on: target)
                target.clip = canvasRect
            }
        }

        guard let image = target.makeImage() else {
            throw LayoutPreviewError.unreadableImage("preview")
        }
        return image
    }

    private func drawText(
        _ element: LayoutPreviewDocument.Element, document: LayoutPreviewDocument,
        on target: PixelCanvas
    ) throws {
        guard let text = element.text, !text.isEmpty else { return }
        let font = document.font
        let canvas = document.canvas
        let glyphs = try image(at: font.file)
        let alphabet = Array(font.alphabet)
        let scale = max(1, element.scale ?? 1)
        let tint = element.color.flatMap(PixelColor.init(hex:)) ?? .white
        var x = element.x
        for character in text.uppercased() {
            if x + font.glyphWidth * scale > canvas.width { break }
            if let index = alphabet.firstIndex(of: character) {
                let glyph = PixelRect(
                    x: index * font.cellWidth, y: 0, width: font.glyphWidth,
                    height: font.glyphHeight)
                let destination = PixelRect(
                    x: canvas.x + x, y: canvas.y + element.y,
                    width: font.glyphWidth * scale, height: font.glyphHeight * scale)
                target.draw(glyphs, source: glyph, destination: destination, tint: tint)
            }
            x += font.cellWidth * scale
        }
    }

    private func drawImage(
        _ element: LayoutPreviewDocument.Element, canvas: LayoutPreviewDocument.Canvas,
        on target: PixelCanvas
    ) throws {
        guard let file = element.file, let width = element.width, let height = element.height else {
            return
        }
        let image = try image(at: file)
        target.draw(
            image, source: image.bounds,
            destination: PixelRect(
                x: canvas.x + element.x, y: canvas.y + element.y, width: width, height: height))
    }

    /// Tiles the empty layer across the bar, then the full layer clipped to the filled width.
    private func drawBar(
        _ element: LayoutPreviewDocument.Element, canvas: LayoutPreviewDocument.Canvas,
        on target: PixelCanvas
    ) throws {
        guard let width = element.width, let height = element.height,
            let full = element.file, let empty = element.emptyFile
        else { return }
        let x = canvas.x + element.x
        let y = canvas.y + element.y
        let step = max(1, element.tileWidth ?? width)
        let layers = [
            (file: empty, visibleWidth: width),
            (file: full, visibleWidth: min(width, element.fillWidth ?? 0)),
        ]
        for layer in layers where layer.visibleWidth > 0 {
            let image = try image(at: layer.file)
            target.clip = PixelRect(x: x, y: y, width: layer.visibleWidth, height: height)
            for offset in stride(from: 0, to: width, by: step) {
                target.draw(
                    image, source: image.bounds,
                    destination: PixelRect(x: x + offset, y: y, width: step, height: height))
            }
        }
    }

    /// Images are cached per path and reloaded when the file changes on disk.
    private func image(at path: String) throws -> PixelImage {
        let modified =
            (try? FileManager.default.attributesOfItem(atPath: path))?[.modificationDate] as? Date
        if let cached = cache[path], cached.modified == modified { return cached.image }
        let image = try PixelImage(contentsOf: URL(fileURLWithPath: path))
        cache[path] = CachedImage(modified: modified, image: image)
        return image
    }
}
