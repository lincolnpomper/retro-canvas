import Foundation

@main struct LocalizationTests {
    static func main() throws {
        let root = URL(fileURLWithPath: FileManager.default.currentDirectoryPath)
        let source = root.appendingPathComponent("command-center/macos/Sources")
        let catalog = root.appendingPathComponent("command-center/localization/en.json")
        let values = try JSONDecoder().decode(
            [String: String].self, from: Data(contentsOf: catalog))
        let regex = try NSRegularExpression(pattern: #"\bL\("([^"]+)"(?:\)|,)"#)
        let files =
            FileManager.default.enumerator(at: source, includingPropertiesForKeys: nil)?.compactMap
        { $0 as? URL } ?? []
        for file in files where file.pathExtension == "swift" {
            let text = try String(contentsOf: file, encoding: .utf8)
            for match in regex.matches(in: text, range: NSRange(text.startIndex..., in: text)) {
                guard let range = Range(match.range(at: 1), in: text) else {
                    fatalError("invalid range")
                }
                let key = String(text[range])
                if key.contains("\\(") { continue }
                precondition(values[key]?.isEmpty == false, "Missing localization: \(key)")
            }
        }
        for code in [
            "invalid_entry", "invalid_profile", "missing_file", "outside_workspace",
            "sample_unavailable",
        ] {
            precondition(
                values["catalog.\(code)"]?.isEmpty == false, "Missing catalog localization: \(code)"
            )
        }
        precondition(
            L("sessions.error.active")
                == "A game test is still starting or running. Close it before deleting sessions.")
        precondition(
            L("status.failed", ["title": "{code}", "code": "7"]) == "{code} failed (exit 7).",
            "placeholder values must not be interpreted as templates")
        print("PASS: shared English localization catalog and keys")
    }
}
