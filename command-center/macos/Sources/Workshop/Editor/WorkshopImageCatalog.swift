import Foundation

enum WorkshopImageCatalog {
    private struct CatalogError: Error, CustomStringConvertible {
        let description: String
    }
    static let directory = "images/decorations"

    static func load(workspace: URL, profile: String, layoutFile: URL) throws -> [String] {
        let fm = FileManager.default
        let package: URL
        if fm.fileExists(
            atPath: layoutFile.deletingLastPathComponent().appendingPathComponent("components.json")
                .path)
        {
            package = layoutFile.deletingLastPathComponent()
        } else {
            let assets = workspace.appendingPathComponent("profile").resolvingSymlinksInPath()
            let index =
                try JSONSerialization.jsonObject(
                    with: Data(contentsOf: assets.appendingPathComponent("index.json")))
                as? [String: Any]
            guard let relative = (index?["profiles"] as? [String: String])?[profile] else {
                throw CatalogError(description: L("catalog.unavailable"))
            }
            let file = assets.appendingPathComponent(relative).resolvingSymlinksInPath()
            guard file.path.hasPrefix(assets.path + "/") else {
                throw CatalogError(description: L("catalog.unavailable"))
            }
            package = file.deletingLastPathComponent()
        }
        let folder = package.appendingPathComponent(directory)
        guard fm.fileExists(atPath: folder.path) else { return [] }
        guard
            folder.resolvingSymlinksInPath().path.hasPrefix(
                package.resolvingSymlinksInPath().path + "/")
        else {
            throw CatalogError(description: L("workshop.images_outside_package"))
        }
        return try fm.contentsOfDirectory(
            at: folder, includingPropertiesForKeys: [.isRegularFileKey],
            options: [.skipsHiddenFiles]
        )
        .filter {
            guard $0.pathExtension == "png",
                $0.resolvingSymlinksInPath().deletingLastPathComponent()
                    == folder.resolvingSymlinksInPath()
            else { return false }
            return try $0.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile == true
        }
        .map { directory + "/" + $0.lastPathComponent }
        .sorted { $0.localizedStandardCompare($1) == .orderedAscending }
    }

    static func filename(_ path: String) -> String { (path as NSString).lastPathComponent }
}
