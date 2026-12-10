import AppKit
import SwiftUI

// The shared SVG files are the source of the decorative illustrations.
struct GameArtwork: View {
    let gameID: String
    private var artwork: NSImage? {
        let bundle = Bundle.main
        let resource =
            bundle.url(forResource: gameID, withExtension: "svg", subdirectory: "Artwork")
            ?? bundle.url(forResource: "default", withExtension: "svg", subdirectory: "Artwork")
        return resource.flatMap { NSImage(contentsOf: $0) }
    }
    var body: some View {
        Group {
            if let artwork {
                Image(nsImage: artwork).resizable().aspectRatio(contentMode: .fit)
            } else {
                Image(systemName: "macwindow.on.rectangle").resizable().aspectRatio(
                    contentMode: .fit
                ).padding(30).foregroundStyle(.tint)
            }
        }
        .aspectRatio(160 / 110, contentMode: .fit)
        .accessibilityLabel(L("artwork.accessibility", ["game": gameID]))
    }
}

struct GameBadge: View {
    let initials: String
    var body: some View {
        Text(initials).font(.system(size: 11, weight: .semibold, design: .rounded))
            .foregroundStyle(.tint).frame(width: 34, height: 34)
            .background(
                Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 8)
            )
            .accessibilityHidden(true)
    }
}
