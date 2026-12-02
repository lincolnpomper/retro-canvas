import Foundation

/// Input rules for values the designer types, matching profile/component-layout.schema.json.
enum WorkshopInputRules {
    static let maximumTextLength = 1024

    /// Fixed texts cannot contain `{}`, which the core reserves for data placeholders.
    static func sanitizedText(_ text: String) -> String {
        String(text.filter { $0 != "{" && $0 != "}" }.prefix(maximumTextLength))
    }

    /// Package-relative PNG name without the extension, e.g. `images/energy-bar-full`.
    static func isValidImageName(_ name: String) -> Bool {
        name.range(of: #"^[A-Za-z0-9_\-]+(/[A-Za-z0-9_\-]+)*$"#, options: .regularExpression) != nil
    }
}
