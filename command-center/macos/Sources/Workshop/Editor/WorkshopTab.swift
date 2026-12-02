import Foundation

/// The three kinds of layout entries a designer manages, one tab each.
enum WorkshopTab: String, CaseIterable, Identifiable {
    case components, texts, images

    var id: String { rawValue }

    var list: LayoutDraft.List {
        switch self {
        case .components: return .components
        case .texts: return .texts
        case .images: return .images
        }
    }

    var title: String {
        switch self {
        case .components: return L("workshop.tab.components")
        case .texts: return L("workshop.tab.texts")
        case .images: return L("workshop.tab.images")
        }
    }
}
