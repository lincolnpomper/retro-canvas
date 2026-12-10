import Foundation

enum WorkshopItemName {
    static func compact(_ value: String) -> String {
        let words = value.components(separatedBy: CharacterSet.alphanumerics.inverted).filter {
            !$0.isEmpty
        }
        guard let first = words.first else { return "" }
        return first.prefix(1).lowercased() + first.dropFirst()
            + words.dropFirst().map { $0.prefix(1).uppercased() + $0.dropFirst() }.joined()
    }
}
