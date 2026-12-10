import Foundation

/// Screen-space boxes of the preview elements that came from one layout entry,
/// used to outline the selection on the canvas preview.
enum WorkshopSelectionFrame {
    static func frame(of source: LayoutDraft.Source, in document: LayoutPreviewDocument)
        -> PixelRect?
    {
        let boxes = document.elements.filter { $0.source == source && $0.visible }.compactMap {
            box(of: $0, in: document)
        }
        guard var union = boxes.first else { return nil }
        for box in boxes.dropFirst() {
            let right = max(union.x + union.width, box.x + box.width)
            let bottom = max(union.y + union.height, box.y + box.height)
            union.x = min(union.x, box.x)
            union.y = min(union.y, box.y)
            union.width = right - union.x
            union.height = bottom - union.y
        }
        return union
    }

    private static func box(
        of element: LayoutPreviewDocument.Element, in document: LayoutPreviewDocument
    ) -> PixelRect? {
        let width: Int
        let height: Int
        switch element.type {
        case .text:
            let scale = element.scale ?? 1
            let characters = (element.text ?? "").count
            guard characters > 0 else { return nil }
            width = characters * document.font.cellWidth * scale
            height = document.font.glyphHeight * scale
        case .image, .imageBar, .stateImage:
            guard let elementWidth = element.width, let elementHeight = element.height else {
                return nil
            }
            width = elementWidth
            height = elementHeight
        }
        return PixelRect(
            x: document.canvas.x + element.x, y: document.canvas.y + element.y, width: width,
            height: height)
    }
}
