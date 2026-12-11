import Foundation

@main struct BuildChecksTests {
    static func main() throws {
        guard CommandLine.arguments.count == 3 else {
            fatalError("Expected build checker and app paths")
        }
        let checker = URL(fileURLWithPath: CommandLine.arguments[1])
        let app = URL(fileURLWithPath: CommandLine.arguments[2])
        func check(_ value: Bool, _ message: String = "Build check test failed") {
            precondition(value, message)
        }
        let fm = FileManager.default
        let temp = fm.temporaryDirectory.appendingPathComponent(
            "retro-build-tests-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: temp) }
        let workspace = temp.appendingPathComponent("Workspace")
        let layout = workspace.appendingPathComponent("profile/snes/super-metroid/layout.json")
        try fm.createDirectory(
            at: layout.deletingLastPathComponent(), withIntermediateDirectories: true)
        let value: [String: Any] = [
            "images": [["image": "images/decorations/border.png"], ["image": "images/other.png"]]
        ]
        try JSONSerialization.data(withJSONObject: value).write(to: layout)
        let id = temp.appendingPathComponent("id.txt")
        func run(_ args: [String]) throws -> Int32 {
            let task = Process()
            task.executableURL = checker
            task.arguments = args
            task.standardOutput = FileHandle.nullDevice
            task.standardError = FileHandle.nullDevice
            try task.run()
            task.waitUntilExit()
            return task.terminationStatus
        }
        check(try run(["template", workspace.path, id.path]) == 0)
        let first = try String(contentsOf: id, encoding: .utf8)
        let rewritten =
            try JSONSerialization.jsonObject(with: Data(contentsOf: layout)) as? [String: Any]
        let images = rewritten?["images"] as? [[String: Any]]
        check(images?.count == 1 && images?.first?["image"] as? String == "images/other.png")
        check(try run(["template", workspace.path, id.path]) == 0)
        check(try String(contentsOf: id, encoding: .utf8) == first, "Template hash must be stable")
        try Data("changed".utf8).write(to: workspace.appendingPathComponent("new.txt"))
        check(try run(["template", workspace.path, id.path]) == 0)
        check(
            try String(contentsOf: id, encoding: .utf8) != first,
            "Template hash must detect file changes")
        try Data("{}".utf8).write(to: layout)
        check(
            try run(["template", workspace.path, id.path]) != 0, "Invalid template must be rejected"
        )
        let packagedWorkspace = temp.appendingPathComponent("PackagedWorkspace")
        try fm.createDirectory(at: packagedWorkspace, withIntermediateDirectories: true)
        let unzip = Process()
        unzip.executableURL = URL(fileURLWithPath: "/usr/bin/ditto")
        unzip.arguments = [
            "-x", "-k",
            app.appendingPathComponent("Contents/Resources/workspace-template.zip").path,
            packagedWorkspace.path,
        ]
        try unzip.run()
        unzip.waitUntilExit()
        check(unzip.terminationStatus == 0)
        check(
            Set(try fm.contentsOfDirectory(atPath: packagedWorkspace.path))
                == Set(["profile", "sample-data"]),
            "Packaged workspace must not include source or development tools")
        let copy = temp.appendingPathComponent("Invalid.app")
        try fm.copyItem(at: app, to: copy)
        let plist = copy.appendingPathComponent("Contents/Info.plist")
        guard
            var info = try PropertyListSerialization.propertyList(
                from: Data(contentsOf: plist), format: nil) as? [String: Any]
        else { fatalError("Invalid Info.plist") }
        info["LSMinimumSystemVersion"] = "99.0"
        try PropertyListSerialization.data(fromPropertyList: info, format: .xml, options: 0).write(
            to: plist, options: .atomic)
        check(try run(["bundle", copy.path]) != 0, "Unsupported macOS version must be rejected")
        print("PASS: native build checks, template identity and invalid bundle")
    }
}
