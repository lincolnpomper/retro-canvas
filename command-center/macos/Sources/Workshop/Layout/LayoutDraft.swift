import Foundation

/// Editable copy of a `layout.json`. Entries are addressed by `Source` (list, index, container),
/// the same locator the preview reports, and unknown keys and key order are kept on save.
struct LayoutDraft: Equatable {
    typealias Source = LayoutPreviewDocument.Source
    typealias List = Source.List

    struct Entry: Identifiable, Equatable {
        let source: Source
        /// Component name, fixed text, or image name without the `.png` extension.
        let value: String
        let name: String
        let x: Int
        let y: Int
        let editsX: Bool
        let editsY: Bool
        var id: Source { source }
    }

    enum DraftError: Error, Equatable, CustomStringConvertible {
        case notAnObject
        case listFull
        case duplicateComponent(String)

        var description: String {
            switch self {
            case .notAnObject: return "layout.json must contain a JSON object"
            case .listFull: return "This list already has \(LayoutDraft.maximumItems) entries"
            case .duplicateComponent(let name):
                return L("workshop.component_already_added", ["name": name])
            }
        }
    }

    static let maximumItems = 256
    static let xRange = 0...319
    static let yRange = 0...239
    static let imageExtension = ".png"

    private(set) var root: LayoutJSON

    init(data: Data) throws {
        root = try LayoutJSONParser.parse(data)
        guard case .object = root else { throw DraftError.notAnObject }
    }

    var data: Data { LayoutJSONWriter.data(root) }

    /// Root entries first, then each container in file order.
    func entries(in list: List) -> [Entry] {
        var result = entries(in: root[list.rawValue], list: list, container: nil)
        for (index, container) in (root["containers"]?.arrayValue ?? []).enumerated() {
            result += entries(in: container[list.rawValue], list: list, container: index)
        }
        return result
    }

    func entry(at source: Source) -> Entry? {
        entries(in: source.list).first { $0.source == source }
    }

    @discardableResult
    mutating func addComponent(_ name: String) throws -> Source {
        guard !entries(in: .components).contains(where: { $0.value == name }) else {
            throw DraftError.duplicateComponent(name)
        }
        return try append(
            .object([
                .init(key: "name", value: .string(name)), .init(key: "x", value: .integer(0)),
                .init(key: "y", value: .integer(0)),
            ]), to: .components)
    }

    @discardableResult
    mutating func addText(_ text: String) throws -> Source {
        try append(
            .object([
                .init(key: "name", value: .string(nextName(in: .texts))),
                .init(key: "text", value: .string(text)), .init(key: "x", value: .integer(0)),
                .init(key: "y", value: .integer(0)),
            ]), to: .texts)
    }

    @discardableResult
    mutating func addImage(_ name: String) throws -> Source {
        try append(
            .object([
                .init(key: "name", value: .string(nextName(in: .images))),
                .init(key: "image", value: .string(Self.fileName(forImage: name))),
                .init(key: "x", value: .integer(0)), .init(key: "y", value: .integer(0)),
            ]), to: .images)
    }

    mutating func remove(_ source: Source) {
        updateList(source) { items in
            if items.indices.contains(source.index) { items.remove(at: source.index) }
        }
    }

    /// Reorders within the same root or container array, without changing coordinates.
    mutating func move(_ source: Source, to index: Int) {
        updateList(source) { items in
            guard items.indices.contains(source.index), items.indices.contains(index),
                source.index != index
            else { return }
            let item = items.remove(at: source.index)
            items.insert(item, at: index)
        }
    }

    /// Clamps to the schema range; an axis fixed by image `align` is left untouched.
    mutating func setPosition(_ source: Source, x: Int, y: Int) {
        guard let entry = entry(at: source) else { return }
        updateItem(source) { item in
            if entry.editsX {
                item["x"] = .integer(min(max(x, Self.xRange.lowerBound), Self.xRange.upperBound))
            }
            if entry.editsY {
                item["y"] = .integer(min(max(y, Self.yRange.lowerBound), Self.yRange.upperBound))
            }
        }
    }

    mutating func setText(_ source: Source, text: String) {
        guard source.list == .texts else { return }
        updateItem(source) { $0["text"] = .string(text) }
    }

    mutating func setImageName(_ source: Source, name: String) {
        guard source.list == .images else { return }
        updateItem(source) { $0["image"] = .string(Self.fileName(forImage: name)) }
    }

    static func fileName(forImage name: String) -> String {
        name.lowercased().hasSuffix(imageExtension) ? name : name + imageExtension
    }

    static func imageName(forFile file: String) -> String {
        file.lowercased().hasSuffix(imageExtension)
            ? String(file.dropLast(imageExtension.count)) : file
    }

    // MARK: - Private

    private func entries(in value: LayoutJSON?, list: List, container: Int?) -> [Entry] {
        (value?.arrayValue ?? []).enumerated().map { index, item in
            let align = item["align"]?.stringValue
            let label: String
            switch list {
            case .components: label = item["name"]?.stringValue ?? ""
            case .texts: label = item["text"]?.stringValue ?? ""
            case .images: label = Self.imageName(forFile: item["image"]?.stringValue ?? "")
            }
            let prefix = list == .texts ? "text" : "image"
            let fallback = prefix + (container.map { "Group\($0 + 1)Item" } ?? "") + "\(index + 1)"
            return Entry(
                source: Source(list: list, index: index, container: container), value: label,
                name: list == .components ? label : (item["name"]?.stringValue ?? fallback),
                x: item["x"]?.intValue ?? 0, y: item["y"]?.intValue ?? 0,
                editsX: align != "horizontal" && align != "both",
                editsY: align != "vertical" && align != "both")
        }
    }

    private func nextName(in list: List) -> String {
        let used = Set(entries(in: list).map(\.name))
        let prefix = list == .texts ? "text" : "image"
        var index = 1
        while used.contains("\(prefix)\(index)") { index += 1 }
        return "\(prefix)\(index)"
    }

    private mutating func append(_ item: LayoutJSON, to list: List) throws -> Source {
        var items = root[list.rawValue]?.arrayValue ?? []
        guard items.count < Self.maximumItems else { throw DraftError.listFull }
        items.append(item)
        root[list.rawValue] = .array(items)
        return Source(list: list, index: items.count - 1, container: nil)
    }

    private mutating func updateItem(_ source: Source, _ change: (inout LayoutJSON) -> Void) {
        updateList(source) { items in
            guard items.indices.contains(source.index) else { return }
            change(&items[source.index])
        }
    }

    private mutating func updateList(_ source: Source, _ change: (inout [LayoutJSON]) -> Void) {
        let key = source.list.rawValue
        guard let container = source.container else {
            guard var items = root[key]?.arrayValue else { return }
            change(&items)
            root[key] = .array(items)
            return
        }
        guard var containers = root["containers"]?.arrayValue,
            containers.indices.contains(container),
            var items = containers[container][key]?.arrayValue
        else { return }
        change(&items)
        containers[container][key] = .array(items)
        root["containers"] = .array(containers)
    }
}
