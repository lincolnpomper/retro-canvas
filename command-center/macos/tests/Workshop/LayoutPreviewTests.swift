import Foundation
import ImageIO
import UniformTypeIdentifiers

@main struct LayoutPreviewTests {
    static func main() throws {
        let cli = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
        let workspace = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
            .standardizedFileURL
        try testColorParsing()
        try testCanvasBlendingAndClip()
        try testMetroidFusionPreview(cli: cli, workspace: workspace)
        try testCommandFailure(cli: cli, workspace: workspace)
        print("PASS: workshop layout preview loader and renderer")
    }

    static func testColorParsing() throws {
        precondition(
            PixelColor(hex: "#090E16FF") == PixelColor(red: 9, green: 14, blue: 22, alpha: 255))
        precondition(
            PixelColor(hex: "#102030") == PixelColor(red: 16, green: 32, blue: 48, alpha: 255))
        precondition(PixelColor(hex: "nope") == nil)
    }

    static func testCanvasBlendingAndClip() throws {
        let canvas = PixelCanvas(width: 4, height: 4)
        canvas.clip = PixelRect(x: 0, y: 0, width: 2, height: 4)
        canvas.fill(canvas.bounds, color: PixelColor(red: 255, green: 0, blue: 0, alpha: 128))
        precondition(
            canvas.pixel(x: 0, y: 0) == PixelColor(red: 128, green: 0, blue: 0, alpha: 255))
        precondition(canvas.pixel(x: 3, y: 0) == .black, "fill must respect the clip")
    }

    static func testMetroidFusionPreview(cli: URL, workspace: URL) throws {
        let document = try LayoutPreviewLoader(executable: cli).load(
            workspace: workspace, profile: "gba-metroid-fusion")
        precondition(document.profile == "gba-metroid-fusion")
        precondition(document.catalog.contains { $0.label == "Energy bar" })
        guard let bar = document.elements.first(where: { $0.id == "energy_bar" }) else {
            preconditionFailure("energy_bar missing")
        }
        precondition(bar.type == .imageBar && bar.source.list == .components)

        let image = try LayoutPreviewRenderer().render(document)
        precondition(image.width == document.screen.width && image.height == document.screen.height)
        let pixels = try readPixels(image)
        let canvas = document.canvas
        let background = PixelColor(hex: canvas.backgroundColor)!
        func pixel(_ x: Int, _ y: Int) -> PixelColor {
            let offset = ((canvas.y + y) * image.width + canvas.x + x) * 4
            return PixelColor(
                red: pixels[offset], green: pixels[offset + 1], blue: pixels[offset + 2], alpha: 255
            )
        }
        precondition(
            pixel(canvas.width - 1, canvas.height - 1) == background,
            "corner should show the background")
        let barPixels = (0..<bar.width!).map { pixel(bar.x + $0, bar.y + bar.height! / 2) }
        precondition(barPixels.contains { $0 != background }, "energy bar should be drawn")
        guard
            let text = document.elements.first(where: {
                $0.type == .text && $0.visible && !($0.text ?? "").isEmpty
            })
        else {
            preconditionFailure("visible text missing")
        }
        let textPixels = (0..<(5 * (text.scale ?? 1))).flatMap { dy in
            (0..<24).map { pixel(text.x + $0, text.y + dy) }
        }
        precondition(textPixels.contains { $0 != background }, "text should be drawn")

        if let output = ProcessInfo.processInfo.environment["RETRO_PREVIEW_PNG"] {
            try writePNG(image, to: URL(fileURLWithPath: output))
        }
    }

    static func testCommandFailure(cli: URL, workspace: URL) throws {
        do {
            _ = try LayoutPreviewLoader(executable: cli).load(
                workspace: workspace, profile: "missing-profile")
            preconditionFailure("an unknown profile must fail")
        } catch LayoutPreviewError.commandFailed(let message) {
            precondition(!message.isEmpty)
        }
        do {
            _ = try LayoutPreviewLoader(executable: workspace.appendingPathComponent("no-such-cli"))
                .load(workspace: workspace, profile: "x")
            preconditionFailure("a missing CLI must fail")
        } catch LayoutPreviewError.missingExecutable {}
    }

    static func readPixels(_ image: CGImage) throws -> [UInt8] {
        var bytes = [UInt8](repeating: 0, count: image.width * image.height * 4)
        bytes.withUnsafeMutableBytes { buffer in
            let context = CGContext(
                data: buffer.baseAddress, width: image.width, height: image.height,
                bitsPerComponent: 8,
                bytesPerRow: image.width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
            context.draw(image, in: CGRect(x: 0, y: 0, width: image.width, height: image.height))
        }
        return bytes
    }

    static func writePNG(_ image: CGImage, to url: URL) throws {
        guard
            let destination = CGImageDestinationCreateWithURL(
                url as CFURL, UTType.png.identifier as CFString, 1, nil)
        else { return }
        CGImageDestinationAddImage(destination, image, nil)
        precondition(CGImageDestinationFinalize(destination))
    }
}
