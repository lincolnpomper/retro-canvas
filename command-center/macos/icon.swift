import AppKit

let destination = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
try FileManager.default.createDirectory(at: destination, withIntermediateDirectories: true)
for size in [16, 32, 128, 256, 512] {
    for scale in [1, 2] {
        let pixels = size * scale
        let bitmap = NSBitmapImageRep(
            bitmapDataPlanes: nil, pixelsWide: pixels, pixelsHigh: pixels, bitsPerSample: 8,
            samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB,
            bytesPerRow: 0, bitsPerPixel: 0)!
        bitmap.size = NSSize(width: 1024, height: 1024)
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: bitmap)
        NSColor(calibratedRed: 0.27, green: 0.22, blue: 0.43, alpha: 1).setFill()
        NSBezierPath(
            roundedRect: NSRect(x: 45, y: 45, width: 934, height: 934), xRadius: 210, yRadius: 210
        ).fill()
        NSColor(calibratedRed: 0.83, green: 0.78, blue: 0.96, alpha: 1).setFill()
        NSBezierPath(
            roundedRect: NSRect(x: 177, y: 202, width: 670, height: 620), xRadius: 75, yRadius: 75
        ).fill()
        NSColor(calibratedRed: 0.18, green: 0.16, blue: 0.28, alpha: 1).setFill()
        NSBezierPath(
            roundedRect: NSRect(x: 215, y: 326, width: 594, height: 460), xRadius: 38, yRadius: 38
        ).fill()
        NSColor(calibratedRed: 0.50, green: 0.86, blue: 0.77, alpha: 1).setFill()
        for rect in [
            NSRect(x: 285, y: 656, width: 270, height: 37),
            NSRect(x: 285, y: 573, width: 450, height: 37),
            NSRect(x: 285, y: 490, width: 340, height: 37),
        ] { rect.fill() }
        NSGraphicsContext.restoreGraphicsState()
        let suffix = scale == 2 ? "@2x" : ""
        try bitmap.representation(using: .png, properties: [:])!.write(
            to: destination.appendingPathComponent("icon_\(size)x\(size)\(suffix).png"))
    }
}
