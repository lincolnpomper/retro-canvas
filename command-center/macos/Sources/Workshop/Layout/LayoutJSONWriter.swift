import Foundation

/// Writes `LayoutJSON` in the repository's layout style: two-space indent, one member per line.
enum LayoutJSONWriter {
    static func data(_ value: LayoutJSON) -> Data {
        var output = ""
        write(value, indent: 0, into: &output)
        output += "\n"
        return Data(output.utf8)
    }

    private static func write(_ value: LayoutJSON, indent: Int, into output: inout String) {
        switch value {
        case .null: output += "null"
        case .bool(let flag): output += flag ? "true" : "false"
        case .number(let literal): output += literal
        case .string(let text): output += quoted(text)
        case .array(let values):
            guard !values.isEmpty else {
                output += "[]"
                return
            }
            output += "[\n"
            for (index, item) in values.enumerated() {
                output += padding(indent + 1)
                write(item, indent: indent + 1, into: &output)
                output += index + 1 < values.count ? ",\n" : "\n"
            }
            output += padding(indent) + "]"
        case .object(let members):
            guard !members.isEmpty else {
                output += "{}"
                return
            }
            output += "{\n"
            for (index, member) in members.enumerated() {
                output += padding(indent + 1) + quoted(member.key) + ": "
                write(member.value, indent: indent + 1, into: &output)
                output += index + 1 < members.count ? ",\n" : "\n"
            }
            output += padding(indent) + "}"
        }
    }

    private static func padding(_ level: Int) -> String { String(repeating: "  ", count: level) }

    private static func quoted(_ text: String) -> String {
        var result = "\""
        for scalar in text.unicodeScalars {
            switch scalar {
            case "\"": result += "\\\""
            case "\\": result += "\\\\"
            case "\n": result += "\\n"
            case "\r": result += "\\r"
            case "\t": result += "\\t"
            case "\u{08}": result += "\\b"
            case "\u{0C}": result += "\\f"
            case _ where scalar.value < 0x20: result += String(format: "\\u%04X", scalar.value)
            default: result.unicodeScalars.append(scalar)
            }
        }
        return result + "\""
    }
}
