import Foundation

@main struct LayoutProjectsTests {
    static func main() throws {
        let workspace = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        let binary = URL(fileURLWithPath: CommandLine.arguments[2])
        let temporary = FileManager.default.temporaryDirectory.appendingPathComponent("retro-canvas-project-tests-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: temporary) }
        let store = LayoutProjectStore(directory: temporary)
        let index = try JSONSerialization.jsonObject(with: Data(contentsOf: workspace.appendingPathComponent("profile/index.json"))) as! [String: Any]
        let games = index["profiles"] as! [String: String]
        for (game, path) in games {
            let source = workspace.appendingPathComponent("profile/\(path)").deletingLastPathComponent()
            let project = try store.create(name: "My layout", game: game, gameFolder: source)
            let preview = Process(); preview.executableURL = binary; preview.currentDirectoryURL = workspace
            preview.arguments = ["--workshop", game, "--layout", store.layout(project).path, "--headless", "--samples", "1"]
            preview.standardOutput = FileHandle.nullDevice; preview.standardError = FileHandle.standardError
            try preview.run(); preview.waitUntilExit(); precondition(preview.terminationStatus == 0, "Project preview failed for \(game)")
            let validation = Process(); validation.executableURL = URL(fileURLWithPath: "/bin/bash"); validation.currentDirectoryURL = workspace
            validation.arguments = ["scripts/validate-layouts.sh", store.layout(project).path]
            validation.standardOutput = FileHandle.nullDevice; validation.standardError = FileHandle.standardError
            try validation.run(); validation.waitUntilExit(); precondition(validation.terminationStatus == 0, "Project validation failed for \(game)")
            let before = try Data(contentsOf: store.layout(project))
            var copy = try store.create(name: "Copy", game: game, gameFolder: source, copying: project)
            if let enumerator = FileManager.default.enumerator(at: store.folder(copy.id), includingPropertiesForKeys: nil),
               let image = enumerator.allObjects.compactMap({ $0 as? URL }).first(where: { $0.pathExtension == "png" }) {
                let relative = String(image.resolvingSymlinksInPath().path.dropFirst(store.folder(copy.id).resolvingSymlinksInPath().path.count + 1))
                let originalImage = store.folder(project.id).appendingPathComponent(relative)
                let originalData = try Data(contentsOf: originalImage)
                try Data("modified image".utf8).write(to: image)
                let unchanged = try Data(contentsOf: originalImage)
                precondition(unchanged == originalData, "Duplicate changed original image")
            }
            try Data("test change".utf8).write(to: store.layout(copy))
            let after = try Data(contentsOf: store.layout(project))
            precondition(after == before, "Duplicate changed original")
            copy = try store.rename(copy, to: "Renamed")
            let listed = try store.list(game: game)
            precondition(listed.contains(copy))
            do { _ = try store.create(name: "renamed", game: game, gameFolder: source); fatalError("Duplicate name accepted") } catch ProjectError.duplicateName {}
            print("\(game): project creation, preview, duplication, rename and isolation passed")
        }
    }
}
