import Foundation

/// Render list produced by `retro-canvas-cli preview --json`.
/// See "Layout preview" in command-center/shared/CONTRACTS.md.
struct LayoutPreviewDocument: Decodable, Equatable {
    struct Size: Decodable, Equatable {
        let width: Int
        let height: Int
    }

    struct Canvas: Decodable, Equatable {
        let x: Int
        let y: Int
        let width: Int
        let height: Int
        let backgroundColor: String
        let backgroundImage: String?
    }

    struct Font: Decodable, Equatable {
        let file: String
        let alphabet: String
        let cellWidth: Int
        let glyphWidth: Int
        let glyphHeight: Int
    }

    struct CatalogEntry: Decodable, Equatable, Identifiable {
        let name: String
        let type: String
        let label: String
        var id: String { name }
    }

    /// Locates the layout file entry an element came from. Editors edit by source, never by id.
    struct Source: Decodable, Equatable, Hashable {
        enum List: String, Decodable { case images, components, texts }
        let list: List
        let index: Int
        let container: Int?
    }

    struct Element: Decodable, Equatable {
        enum Kind: String, Decodable {
            case text, image
            case imageBar = "image_bar"
            case stateImage = "state_image"
        }
        let id: String
        let type: Kind
        let x: Int
        let y: Int
        let visible: Bool
        let source: Source
        let text: String?
        let color: String?
        let scale: Int?
        let width: Int?
        let height: Int?
        let file: String?
        let emptyFile: String?
        let tileWidth: Int?
        let fillWidth: Int?
    }

    static let supportedVersion = 1

    let version: Int
    let profile: String
    let layoutFile: String
    let sampleDataFile: String?
    let screen: Size
    let canvas: Canvas
    let font: Font
    let catalog: [CatalogEntry]
    let elements: [Element]

    static func decode(_ data: Data) throws -> LayoutPreviewDocument {
        let decoder = JSONDecoder()
        decoder.keyDecodingStrategy = .convertFromSnakeCase
        let document = try decoder.decode(LayoutPreviewDocument.self, from: data)
        guard document.version == supportedVersion else {
            throw LayoutPreviewError.unsupportedVersion(document.version)
        }
        return document
    }
}

enum LayoutPreviewError: Error, Equatable, CustomStringConvertible {
    case missingExecutable
    case unsupportedVersion(Int)
    case commandFailed(String)
    case unreadableImage(String)

    var description: String {
        switch self {
        case .missingExecutable: return "retro-canvas-cli was not found"
        case .unsupportedVersion(let version):
            return "Unsupported layout preview version \(version)"
        case .commandFailed(let message): return message
        case .unreadableImage(let path): return "Could not read image \(path)"
        }
    }
}
