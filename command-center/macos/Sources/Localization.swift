import Foundation

// The same catalog is packaged for each native interface.
enum Localization {
    private static let catalog: [String: String] = {
        let development = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent(
                "localization/en.json")
        let candidates = [
            Bundle.main.resourceURL?.appendingPathComponent("Localization/en.json"), development,
        ].compactMap { $0 }
        for url in candidates {
            if let data = try? Data(contentsOf: url),
                let values = try? JSONDecoder().decode([String: String].self, from: data)
            {
                return values
            }
        }
        return [:]
    }()
    static func text(_ key: String) -> String { catalog[key] ?? key }
}
func L(_ key: String) -> String { Localization.text(key) }
func L(_ key: String, _ values: [String: String]) -> String {
    let template = Localization.text(key)
    guard let regex = try? NSRegularExpression(pattern: #"\{([a-zA-Z0-9_]+)\}"#) else {
        return template
    }
    var output = ""
    var cursor = template.startIndex
    for match in regex.matches(in: template, range: NSRange(template.startIndex..., in: template)) {
        guard let whole = Range(match.range(at: 0), in: template),
            let name = Range(match.range(at: 1), in: template)
        else { continue }
        output += template[cursor..<whole.lowerBound]
        output += values[String(template[name])] ?? String(template[whole])
        cursor = whole.upperBound
    }
    output += template[cursor...]
    return output
}
