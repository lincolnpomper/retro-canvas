import Foundation

/// Owns the inline editor shown by the Command Center; nil means the Workshop card is shown.
/// An ObservableObject is used instead of `@State` because the Command Line Tools toolchain lacks the SwiftUI macro plugin.
@MainActor
final class WorkshopEditorHost: ObservableObject {
    @Published var editor: WorkshopEditorModel?
}
