// Downsample a rendered PNG to logical display pixels without smoothing.
import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers

let args = CommandLine.arguments
if args.count != 5 || Int(args[3]) == nil || Int(args[4]) == nil {
    fputs("Usage: screenshot-logical-size.swift INPUT OUTPUT WIDTH HEIGHT\n", stderr)
    exit(2)
}
let input = URL(fileURLWithPath: args[1])
let output = URL(fileURLWithPath: args[2])
let width = Int(args[3])!, height = Int(args[4])!
guard width > 0, height > 0,
      let source = CGImageSourceCreateWithURL(input as CFURL, nil),
      let image = CGImageSourceCreateImageAtIndex(source, 0, nil),
      let space = CGColorSpace(name: CGColorSpace.sRGB),
      let context = CGContext(data: nil, width: width, height: height,
                              bitsPerComponent: 8, bytesPerRow: 0, space: space,
                              bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else {
    fputs("Could not read or resize PNG: \(input.path)\n", stderr)
    exit(1)
}
context.interpolationQuality = .none
context.draw(image, in: CGRect(x: 0, y: 0, width: width, height: height))
guard let resized = context.makeImage(),
      let destination = CGImageDestinationCreateWithURL(output as CFURL, UTType.png.identifier as CFString, 1, nil) else {
    fputs("Could not create PNG: \(output.path)\n", stderr)
    exit(1)
}
CGImageDestinationAddImage(destination, resized, nil)
if !CGImageDestinationFinalize(destination) {
    fputs("Could not write PNG: \(output.path)\n", stderr)
    exit(1)
}
