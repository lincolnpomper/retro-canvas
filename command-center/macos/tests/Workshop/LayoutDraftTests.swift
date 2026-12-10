import Foundation

@main struct LayoutDraftTests {
    static func main() throws {
        let root = URL(
            fileURLWithPath: CommandLine.arguments.count > 1
                ? CommandLine.arguments[1] : FileManager.default.currentDirectoryPath)
        try roundTripsEveryProfileLayout(root)
        try parsesStrictJSON()
        try editsRootEntries()
        try editsContainerEntries()
        try reordersEntries()
        try respectsImageAlignment()
        try keepsEditorNames()
        try preventsDuplicateComponents()
        print("PASS: Workshop layout draft")
    }

    /// Unedited drafts must save byte-for-byte, so opening the editor never rewrites a layout.
    static func roundTripsEveryProfileLayout(_ root: URL) throws {
        let profiles = root.appendingPathComponent("profile")
        let index =
            try JSONSerialization.jsonObject(
                with: Data(contentsOf: profiles.appendingPathComponent("index.json")))
            as? [String: Any]
        let paths = ((index?["profiles"] as? [String: String]) ?? [:]).values.sorted()
        precondition(!paths.isEmpty, "profile index must list layouts")
        for path in paths {
            let data = try Data(contentsOf: profiles.appendingPathComponent(path))
            let draft = try LayoutDraft(data: data)
            precondition(draft.data == data, "round trip changed \(path)")
        }
    }

    static func parsesStrictJSON() throws {
        let value = try LayoutJSONParser.parse(
            Data(#"{"b":1,"a":[true,null,-0.5e2],"s":"\u00e9\ud83d\ude00\n"}"#.utf8))
        guard case .object(let members) = value else { preconditionFailure("expected object") }
        precondition(members.map(\.key) == ["b", "a", "s"], "key order must be preserved")
        precondition(value["a"] == .array([.bool(true), .null, .number("-0.5e2")]))
        precondition(value["s"] == .string("é😀\n"))
        for invalid in [
            #"{"a":1,}"#, #"{"a":1,"a":2}"#, "[01]", #""\x""#, "{} {}", #"{"a":"\ud83d"}"#,
        ] {
            precondition(
                (try? LayoutJSONParser.parse(Data(invalid.utf8))) == nil,
                "accepted invalid JSON: \(invalid)")
        }
    }

    static func editsRootEntries() throws {
        var draft = try LayoutDraft(
            data: Data(
                #"{"profile":"p","width":320,"height":240,"components":[{"name":"a.value","x":4,"y":5}],"custom":{"keep":true}}"#
                    .utf8))
        let component = try draft.addComponent("b.value")
        precondition(component == .init(list: .components, index: 1, container: nil))
        draft.setPosition(component, x: 400, y: -3)
        precondition(
            draft.entry(at: component).map { [$0.x, $0.y] } == [319, 0],
            "positions clamp to the schema range")

        let text = try draft.addText("LIVES")
        draft.setText(text, text: "HP")
        precondition(draft.entries(in: .texts).map(\.value) == ["HP"])

        let image = try draft.addImage("images/frame")
        precondition(
            draft.root["images"]?.arrayValue?.first?["image"] == .string("images/frame.png"),
            "images are stored with .png")
        precondition(
            draft.entry(at: image)?.value == "images/frame",
            "designers see image names without .png")
        draft.setImageName(image, name: "images/decorations/border.png")
        precondition(draft.entry(at: image)?.value == "images/decorations/border")

        draft.remove(.init(list: .components, index: 0, container: nil))
        precondition(draft.entries(in: .components).map(\.value) == ["b.value"])
        precondition(
            draft.root["custom"] == .object([.init(key: "keep", value: .bool(true))]),
            "unknown keys survive")

        let saved = String(decoding: draft.data, as: UTF8.self)
        precondition(
            saved.hasPrefix("{\n  \"profile\": \"p\",\n  \"width\": 320,"),
            "saved layouts keep key order and two-space indent")
        precondition(saved.hasSuffix("}\n"))
        let reloaded = try LayoutDraft(data: draft.data)
        precondition(reloaded == draft)
    }

    static func editsContainerEntries() throws {
        var draft = try LayoutDraft(
            data: Data(
                #"{"profile":"p","width":320,"height":240,"texts":[{"text":"ROOT"}],"containers":[{"x":10,"y":20,"texts":[{"text":"A","x":1,"y":2}]}]}"#
                    .utf8))
        let entries = draft.entries(in: .texts)
        precondition(
            entries.map(\.value) == ["ROOT", "A"], "root entries come before container entries")
        let nested = LayoutDraft.Source(list: .texts, index: 0, container: 0)
        precondition(entries[1].source == nested)
        draft.setPosition(nested, x: 7, y: 8)
        precondition(
            draft.root["containers"]?.arrayValue?[0]["texts"]?.arrayValue?[0]["x"] == .integer(7))
        precondition(
            draft.root["texts"]?.arrayValue?[0]["x"] == nil,
            "editing a container entry must not touch the root list")
        draft.remove(nested)
        precondition(draft.entries(in: .texts).map(\.value) == ["ROOT"])
    }

    static func reordersEntries() throws {
        var draft = try LayoutDraft(
            data: Data(
                #"{"components":[{"name":"a","x":1},{"name":"b","x":2},{"name":"c","x":3}],"containers":[{"components":[{"name":"d"},{"name":"e"}]}]}"#
                    .utf8))
        draft.move(.init(list: .components, index: 0, container: nil), to: 2)
        precondition(draft.entries(in: .components).map(\.value) == ["b", "c", "a", "d", "e"])
        precondition(draft.entries(in: .components).map(\.x).prefix(3) == [2, 3, 1])
        draft.move(.init(list: .components, index: 1, container: 0), to: 0)
        precondition(draft.entries(in: .components).map(\.value) == ["b", "c", "a", "e", "d"])
        let reloaded = try LayoutDraft(data: draft.data)
        precondition(reloaded == draft)
    }

    static func respectsImageAlignment() throws {
        var draft = try LayoutDraft(
            data: Data(
                #"{"profile":"p","width":320,"height":240,"images":[{"image":"a.png","align":"horizontal","y":3}]}"#
                    .utf8))
        let source = LayoutDraft.Source(list: .images, index: 0, container: nil)
        let entry = try require(draft.entry(at: source))
        precondition(!entry.editsX && entry.editsY)
        draft.setPosition(source, x: 50, y: 60)
        precondition(
            draft.root["images"]?.arrayValue?[0]["x"] == nil, "an aligned axis must stay unset")
        precondition(draft.entry(at: source)?.y == 60)
    }

    static func keepsEditorNames() throws {
        var draft = try LayoutDraft(
            data: Data(
                #"{"texts":[{"name":"textDefenseBase","text":"DEFENSE BASE"},{"text":"OLD"}],"images":[{"name":"imageBorder","image":"border.png"}]}"#
                    .utf8))
        let text = draft.entries(in: .texts)[0]
        precondition(text.name == "textDefenseBase")
        draft.setText(text.source, text: "DEF")
        precondition(
            draft.entry(at: text.source)?.name == "textDefenseBase",
            "editing content must not rename the item")
        precondition(
            draft.entries(in: .texts)[1].name == "text2",
            "unnamed legacy texts have a compact fallback")
        let added = try draft.addText("NEW")
        precondition(draft.entry(at: added)?.name == "text1")
        let another = try draft.addText("NEWER")
        precondition(
            draft.entry(at: another)?.name == "text3",
            "generated names must not collide with existing names")
        let image = draft.entries(in: .images)[0]
        draft.setImageName(image.source, name: "new-border")
        precondition(draft.entry(at: image.source)?.name == "imageBorder")
        let reloaded = try LayoutDraft(data: draft.data)
        precondition(reloaded == draft, "names survive saving")
        precondition(WorkshopItemName.compact("unit.hp.value") == "unitHpValue")
        precondition(WorkshopItemName.compact("reserve.item.box") == "reserveItemBox")
    }

    static func preventsDuplicateComponents() throws {
        var draft = try LayoutDraft(
            data: Data(
                #"{"components":[{"name":"score"}],"containers":[{"components":[{"name":"lives"}]}]}"#
                    .utf8))
        for name in ["score", "lives"] {
            let before = draft
            do {
                try draft.addComponent(name)
                preconditionFailure("accepted duplicate component")
            } catch LayoutDraft.DraftError.duplicateComponent(let duplicate) {
                precondition(duplicate == name && draft == before)
            }
        }
        draft.remove(.init(list: .components, index: 0, container: 0))
        try draft.addComponent("lives")
        precondition(draft.entries(in: .components).map(\.value) == ["score", "lives"])
    }

    static func require<T>(_ value: T?) throws -> T {
        guard let value else { preconditionFailure("missing value") }
        return value
    }
}
