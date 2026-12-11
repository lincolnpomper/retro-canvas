import CoreGraphics
import Foundation
import ImageIO

struct PixelRect: Equatable {
    var x: Int, y: Int, width: Int, height: Int

    var isEmpty: Bool { width <= 0 || height <= 0 }

    func intersection(_ other: PixelRect) -> PixelRect {
        let left = max(x, other.x)
        let top = max(y, other.y)
        let right = min(x + width, other.x + other.width)
        let bottom = min(y + height, other.y + other.height)
        return PixelRect(x: left, y: top, width: max(0, right - left), height: max(0, bottom - top))
    }
}

struct PixelColor: Equatable {
    var red: UInt8, green: UInt8, blue: UInt8, alpha: UInt8

    static let white = PixelColor(red: 255, green: 255, blue: 255, alpha: 255)
    static let black = PixelColor(red: 0, green: 0, blue: 0, alpha: 255)

    init(red: UInt8, green: UInt8, blue: UInt8, alpha: UInt8) {
        self.red = red
        self.green = green
        self.blue = blue
        self.alpha = alpha
    }

    /// Parses `#RRGGBB` or `#RRGGBBAA`.
    init?(hex: String) {
        var digits = Substring(hex)
        if digits.hasPrefix("#") { digits = digits.dropFirst() }
        guard digits.count == 6 || digits.count == 8, var value = UInt32(digits, radix: 16) else {
            return nil
        }
        if digits.count == 6 { value = value << 8 | 0xFF }
        self.init(
            red: UInt8(value >> 24 & 0xFF), green: UInt8(value >> 16 & 0xFF),
            blue: UInt8(value >> 8 & 0xFF), alpha: UInt8(value & 0xFF))
    }
}

/// Decoded PNG stored as top-down, premultiplied RGBA bytes.
struct PixelImage {
    let width: Int
    let height: Int
    let pixels: [UInt8]

    var bounds: PixelRect { PixelRect(x: 0, y: 0, width: width, height: height) }

    init(contentsOf url: URL) throws {
        guard let source = CGImageSourceCreateWithURL(url as CFURL, nil),
            let image = CGImageSourceCreateImageAtIndex(source, 0, nil)
        else {
            throw LayoutPreviewError.unreadableImage(url.path)
        }
        let width = image.width
        let height = image.height
        var bytes = [UInt8](repeating: 0, count: width * height * 4)
        let drawn = bytes.withUnsafeMutableBytes { buffer -> Bool in
            guard
                let context = CGContext(
                    data: buffer.baseAddress, width: width, height: height, bitsPerComponent: 8,
                    bytesPerRow: width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
            else { return false }
            context.interpolationQuality = .none
            context.draw(image, in: CGRect(x: 0, y: 0, width: width, height: height))
            return true
        }
        guard drawn else { throw LayoutPreviewError.unreadableImage(url.path) }
        self.width = width
        self.height = height
        pixels = bytes
    }
}

/// Small software raster that mirrors the SDL panel: opaque target, alpha blending,
/// colour and alpha modulation, nearest sampling and a rectangular clip.
final class PixelCanvas {
    let width: Int
    let height: Int
    private(set) var pixels: [UInt8]
    var clip: PixelRect

    var bounds: PixelRect { PixelRect(x: 0, y: 0, width: width, height: height) }

    init(width: Int, height: Int, clearColor: PixelColor = .black) {
        self.width = width
        self.height = height
        pixels = [UInt8](repeating: 255, count: width * height * 4)
        clip = PixelRect(x: 0, y: 0, width: width, height: height)
        for offset in stride(from: 0, to: pixels.count, by: 4) {
            pixels[offset] = clearColor.red
            pixels[offset + 1] = clearColor.green
            pixels[offset + 2] = clearColor.blue
        }
    }

    func pixel(x: Int, y: Int) -> PixelColor {
        let offset = (y * width + x) * 4
        return PixelColor(
            red: pixels[offset], green: pixels[offset + 1], blue: pixels[offset + 2],
            alpha: pixels[offset + 3])
    }

    func fill(_ rect: PixelRect, color: PixelColor) {
        let area = visibleArea(rect)
        guard !area.isEmpty else { return }
        let alpha = Int(color.alpha)
        for y in area.y..<(area.y + area.height) {
            for x in area.x..<(area.x + area.width) {
                blend(
                    at: (y * width + x) * 4, red: Int(color.red) * alpha / 255,
                    green: Int(color.green) * alpha / 255,
                    blue: Int(color.blue) * alpha / 255, alpha: alpha)
            }
        }
    }

    /// Draws `source` of `image` stretched into `destination`, tinted like SDL colour and alpha modulation.
    func draw(
        _ image: PixelImage, source: PixelRect, destination: PixelRect, tint: PixelColor = .white
    ) {
        let area = visibleArea(destination)
        guard !area.isEmpty, !source.isEmpty else { return }
        let tintAlpha = Int(tint.alpha)
        for y in area.y..<(area.y + area.height) {
            let sourceY =
                source.y + ((y - destination.y) * 2 + 1) * source.height / (2 * destination.height)
            guard sourceY >= 0, sourceY < image.height else { continue }
            for x in area.x..<(area.x + area.width) {
                let sourceX =
                    source.x + ((x - destination.x) * 2 + 1) * source.width
                    / (2 * destination.width)
                guard sourceX >= 0, sourceX < image.width else { continue }
                let offset = (sourceY * image.width + sourceX) * 4
                let alpha = Int(image.pixels[offset + 3]) * tintAlpha / 255
                guard alpha > 0 else { continue }
                blend(
                    at: (y * width + x) * 4,
                    red: Int(image.pixels[offset]) * Int(tint.red) / 255 * tintAlpha / 255,
                    green: Int(image.pixels[offset + 1]) * Int(tint.green) / 255 * tintAlpha / 255,
                    blue: Int(image.pixels[offset + 2]) * Int(tint.blue) / 255 * tintAlpha / 255,
                    alpha: alpha)
            }
        }
    }

    func makeImage() -> CGImage? {
        guard let provider = CGDataProvider(data: Data(pixels) as CFData) else { return nil }
        return CGImage(
            width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32,
            bytesPerRow: width * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue),
            provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
    }

    private func visibleArea(_ rect: PixelRect) -> PixelRect {
        rect.intersection(clip).intersection(bounds)
    }

    /// Source-over with premultiplied source components onto the opaque target.
    private func blend(at offset: Int, red: Int, green: Int, blue: Int, alpha: Int) {
        let keep = 255 - alpha
        pixels[offset] = UInt8(min(255, red + Int(pixels[offset]) * keep / 255))
        pixels[offset + 1] = UInt8(min(255, green + Int(pixels[offset + 1]) * keep / 255))
        pixels[offset + 2] = UInt8(min(255, blue + Int(pixels[offset + 2]) * keep / 255))
    }
}
