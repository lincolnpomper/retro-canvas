import Foundation

/// JSON value that keeps object key order and number literals, so saving an edited
/// layout only changes what the designer touched.
indirect enum LayoutJSON: Equatable {
    struct Member: Equatable {
        var key: String
        var value: LayoutJSON
    }

    case null
    case bool(Bool)
    case number(String)
    case string(String)
    case array([LayoutJSON])
    case object([Member])

    static func integer(_ value: Int) -> LayoutJSON { .number(String(value)) }

    var intValue: Int? {
        if case .number(let literal) = self { return Int(literal) }
        return nil
    }

    var stringValue: String? {
        if case .string(let value) = self { return value }
        return nil
    }

    var arrayValue: [LayoutJSON]? {
        if case .array(let values) = self { return values }
        return nil
    }

    subscript(key: String) -> LayoutJSON? {
        get {
            guard case .object(let members) = self else { return nil }
            return members.first { $0.key == key }?.value
        }
        set {
            guard case .object(var members) = self else { return }
            if let index = members.firstIndex(where: { $0.key == key }) {
                if let newValue {
                    members[index].value = newValue
                } else {
                    members.remove(at: index)
                }
            } else if let newValue {
                members.append(Member(key: key, value: newValue))
            }
            self = .object(members)
        }
    }
}
