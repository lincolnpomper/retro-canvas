import CryptoKit
import Foundation

struct BuildError: LocalizedError {
    let message: String
    var errorDescription: String? { message }
}
func require(_ condition: @autoclosure () -> Bool, _ message: String) throws {
    if !condition() { throw BuildError(message: message) }
}
@discardableResult func run(
    _ executable: String, _ arguments: [String], directory: URL? = nil, quiet: Bool = false
) throws -> Data {
    let task = Process()
    task.executableURL = URL(fileURLWithPath: executable)
    task.arguments = arguments
    task.currentDirectoryURL = directory
    var environment = ProcessInfo.processInfo.environment
    for key in Array(environment.keys) where key.hasPrefix("DYLD_") {
        environment.removeValue(forKey: key)
    }
    task.environment = environment
    let output = Pipe()
    task.standardOutput = output
    task.standardError = FileHandle.nullDevice
    try task.run()
    let timeout = DispatchWorkItem { if task.isRunning { task.terminate() } }
    DispatchQueue.global().asyncAfter(deadline: .now() + 30, execute: timeout)
    let data = output.fileHandleForReading.readDataToEndOfFile()
    task.waitUntilExit()
    timeout.cancel()
    guard task.terminationReason == .exit && task.terminationStatus == 0 else {
        throw BuildError(
            message:
                "\(executable) failed (exit \(task.terminationStatus)): \(arguments.joined(separator: " "))"
        )
    }
    if !quiet && data.count > 32_000_000 {
        throw BuildError(message: "Unexpectedly large command output.")
    }
    return data
}
func text(_ data: Data) throws -> String {
    guard let value = String(data: data, encoding: .utf8) else {
        throw BuildError(message: "Invalid UTF-8 output.")
    }
    return value
}
func json(_ url: URL) throws -> [String: Any] {
    guard
        let value = try JSONSerialization.jsonObject(with: Data(contentsOf: url)) as? [String: Any]
    else { throw BuildError(message: "Invalid JSON object: \(url.path)") }
    return value
}
func template(_ root: URL, _ output: URL, normalize: Bool = true) throws {
    if normalize {
        let layout = root.appendingPathComponent("profile/snes/super-metroid/layout.json")
        var object = try json(layout)
        guard let images = object["images"] as? [[String: Any]] else {
            throw BuildError(message: "Super Metroid layout has no images array.")
        }
        object["images"] = images.filter {
            $0["image"] as? String != "images/decorations/border.png"
        }
        let layoutData = try JSONSerialization.data(
            withJSONObject: object, options: [.prettyPrinted, .sortedKeys, .withoutEscapingSlashes])
        try (layoutData + Data("\n".utf8)).write(to: layout, options: .atomic)
    }
    let fm = FileManager.default
    guard
        let enumerator = fm.enumerator(
            at: root, includingPropertiesForKeys: [.isRegularFileKey], options: [])
    else { throw BuildError(message: "Cannot enumerate workspace template.") }
    var files: [URL] = []
    for case let url as URL in enumerator {
        if try url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile == true {
            files.append(url)
        }
    }
    let base = root.standardizedFileURL.path + "/"
    files.sort { $0.path < $1.path }
    var digest = SHA256()
    for file in files {
        let path = file.standardizedFileURL.path
        guard path.hasPrefix(base) else {
            throw BuildError(message: "Workspace template path escaped its root.")
        }
        digest.update(data: Data(path.dropFirst(base.count).utf8))
        digest.update(data: Data([0]))
        var contents = SHA256()
        do {
            let handle = try FileHandle(forReadingFrom: file)
            defer { try? handle.close() }
            while let chunk = try handle.read(upToCount: 64 * 1024), !chunk.isEmpty {
                contents.update(data: chunk)
            }
        }
        digest.update(data: Data(contents.finalize()))
    }
    let id = digest.finalize().map { String(format: "%02x", $0) }.joined()
    try (id + "\n").write(to: output, atomically: true, encoding: .utf8)
}
func version(_ value: String) throws -> [Int] {
    let parts = value.split(separator: ".", omittingEmptySubsequences: false)
    guard (1...3).contains(parts.count),
        parts.allSatisfy({ !$0.isEmpty && $0.allSatisfy(\.isNumber) }),
        let numbers = Optional(parts.compactMap { Int($0) }), numbers.count == parts.count
    else { throw BuildError(message: "Invalid macOS version: \(value)") }
    return numbers + Array(repeating: 0, count: 3 - numbers.count)
}
let requiredMinimumMacOS =
    ProcessInfo.processInfo.environment["RETRO_CANVAS_MINIMUM_MACOS"] ?? "26.0"
func bundle(_ app: URL, requiredVersion: String = requiredMinimumMacOS) throws {
    let catalog = app.appendingPathComponent("Contents/Resources/Localization/en.json")
    guard let data = try? Data(contentsOf: catalog),
        let values = try? JSONDecoder().decode([String: String].self, from: data),
        !values.isEmpty, values["sessions.error.active"] != nil
    else { throw BuildError(message: "The English localization catalog is missing or invalid.") }
    let contents = app.appendingPathComponent("Contents")
    guard
        let info = NSDictionary(contentsOf: contents.appendingPathComponent("Info.plist"))
            as? [String: Any], let declared = info["LSMinimumSystemVersion"] as? String,
        let executable = info["CFBundleExecutable"] as? String
    else { throw BuildError(message: "Invalid application Info.plist.") }
    let declaredVersion = try version(declared)
    let required = try version(requiredVersion)
    try require(declaredVersion == required, "Unexpected minimum macOS version.")
    let main = contents.appendingPathComponent("MacOS/\(executable)")
    let bin = contents.appendingPathComponent("Resources/bin")
    let frameworks = contents.appendingPathComponent("Frameworks")
    let libs = try FileManager.default.contentsOfDirectory(
        at: frameworks, includingPropertiesForKeys: nil
    ).filter { $0.pathExtension == "dylib" }.sorted { $0.path < $1.path }
    try require(!libs.isEmpty, "No bundled libraries found.")
    let binaries =
        [
            main, bin.appendingPathComponent("retro-canvas"),
            bin.appendingPathComponent("retro-canvas-cli"),
            bin.appendingPathComponent("screenshot-logical-size"),
        ] + libs
    let pattern = try NSRegularExpression(pattern: #"\bminos\s+(\d+(?:\.\d+){0,2})"#)
    for binary in binaries {
        try require(
            FileManager.default.fileExists(atPath: binary.path), "Missing binary: \(binary.path)")
        let arch = try text(run("/usr/bin/lipo", ["-archs", binary.path])).split(
            whereSeparator: \.isWhitespace
        ).map(String.init)
        try require(arch == ["arm64"], "\(binary.lastPathComponent): expected arm64.")
        let commands = try text(run("/usr/bin/otool", ["-l", binary.path]))
        let range = NSRange(commands.startIndex..., in: commands)
        guard let match = pattern.firstMatch(in: commands, range: range),
            let matchRange = Range(match.range(at: 1), in: commands)
        else { throw BuildError(message: "Missing deployment target: \(binary.path)") }
        let minimum = String(commands[matchRange])
        let binaryVersion = try version(minimum)
        let appVersion = try version(declared)
        try require(
            !appVersion.lexicographicallyPrecedes(binaryVersion),
            "\(binary.lastPathComponent) requires a newer macOS.")
        let lines = try text(run("/usr/bin/otool", ["-L", binary.path])).split(separator: "\n")
            .dropFirst()
        var deps = lines.compactMap { line -> String? in
            let s = line.trimmingCharacters(in: .whitespaces)
            guard let marker = s.range(of: " (compatibility version ") else { return nil }
            return String(s[..<marker.lowerBound])
        }
        if libs.contains(binary) && !deps.isEmpty { deps.removeFirst() }
        for dep in deps {
            if dep.hasPrefix("/usr/lib/") || dep.hasPrefix("/System/Library/") { continue }
            let prefix = "@executable_path/../../Frameworks/"
            if binary != main && dep.hasPrefix(prefix) {
                let name = String(dep.dropFirst(prefix.count))
                if name == URL(fileURLWithPath: name).lastPathComponent
                    && FileManager.default.fileExists(
                        atPath: frameworks.appendingPathComponent(name).path)
                {
                    continue
                }
            }
            throw BuildError(message: "\(binary.lastPathComponent): unresolved dependency: \(dep)")
        }
        print("\(binary.lastPathComponent): arm64, macOS \(minimum), dependencies OK")
    }
    try run("/usr/bin/codesign", ["--verify", "--deep", "--strict", app.path], quiet: true)
}
func package(_ pkg: URL) throws {
    let fm = FileManager.default
    let temp = fm.temporaryDirectory.appendingPathComponent("retro-package-\(UUID().uuidString)")
    defer { try? fm.removeItem(at: temp) }
    try fm.createDirectory(at: temp, withIntermediateDirectories: true)
    let expanded = temp.appendingPathComponent("expanded")
    try run("/usr/sbin/pkgutil", ["--expand-full", pkg.path, expanded.path], quiet: true)
    let xml = try XMLDocument(
        contentsOf: expanded.appendingPathComponent("Distribution"), options: [])
    let architectures = try xml.nodes(forXPath: "/installer-gui-script/options/@hostArchitectures")
        .first?.stringValue
    let minimum = try xml.nodes(
        forXPath: "/installer-gui-script/volume-check/allowed-os-versions/os-version/@min"
    ).first?.stringValue
    let requiredInstallerVersion = try version(requiredMinimumMacOS)
    try require(
        architectures == "arm64" && (try? version(minimum ?? "")) == requiredInstallerVersion,
        "Installer requirements do not match arm64 and macOS \(requiredMinimumMacOS).")
    let children = try fm.contentsOfDirectory(at: expanded, includingPropertiesForKeys: nil)
    let apps = children.filter { $0.pathExtension == "pkg" }.map {
        $0.appendingPathComponent("Payload/Retro Canvas Command Center.app")
    }.filter { fm.fileExists(atPath: $0.path) }
    try require(apps.count == 1, "Installer must contain exactly one application.")
    let app = apps[0]
    try bundle(app)
    let resources = app.appendingPathComponent("Contents/Resources")
    let workspace = temp.appendingPathComponent("workspace")
    try fm.createDirectory(at: workspace, withIntermediateDirectories: true)
    try run(
        "/usr/bin/ditto",
        [
            "-x", "-k", resources.appendingPathComponent("workspace-template.zip").path,
            workspace.path,
        ], quiet: true)
    let entries = try Set(fm.contentsOfDirectory(atPath: workspace.path))
    try require(
        entries == Set(["profile", "sample-data"]),
        "Installer workspace template must contain only profile and sample-data.")
    let expected = try String(
        contentsOf: resources.appendingPathComponent("WorkspaceContentID.txt"), encoding: .utf8
    ).trimmingCharacters(in: .whitespacesAndNewlines)
    let checkedID = temp.appendingPathComponent("checked-id")
    try template(workspace, checkedID, normalize: false)
    let actual = try String(contentsOf: checkedID, encoding: .utf8).trimmingCharacters(
        in: .whitespacesAndNewlines)
    try require(actual == expected, "Installer workspace template identifier does not match.")
    let bin = resources.appendingPathComponent("bin/retro-canvas")
    let cli = resources.appendingPathComponent("bin/retro-canvas-cli")
    guard
        let profiles = try json(workspace.appendingPathComponent("profile/index.json"))["profiles"]
            as? [String: String], !profiles.isEmpty
    else { throw BuildError(message: "Installer contains no game profiles.") }
    let listedData = try run(
        cli.path, ["--workspace", workspace.path, "list", "--json"], directory: workspace,
        quiet: true)
    guard let listed = try JSONSerialization.jsonObject(with: listedData) as? [String: String],
        listed == profiles
    else { throw BuildError(message: "Packaged CLI returned an incorrect game list.") }
    let validationData = try run(
        cli.path, ["--workspace", workspace.path, "validate", "--json"], directory: workspace,
        quiet: true)
    guard let validation = try JSONSerialization.jsonObject(with: validationData) as? [String: Any],
        validation["ok"] as? Bool == true, let reports = validation["layouts"] as? [[String: Any]],
        reports.count == profiles.count
    else { throw BuildError(message: "Packaged CLI validation failed.") }
    for game in profiles.keys.sorted() {
        try run(
            bin.path, ["--workshop", game, "--headless", "--samples", "1"], directory: workspace,
            quiet: true)
        try run(
            cli.path,
            ["--workspace", workspace.path, "workshop", game, "--headless", "--seconds", "1"],
            directory: workspace, quiet: true)
        let previewData = try run(
            cli.path, ["--workspace", workspace.path, "preview", game, "--json"],
            directory: workspace, quiet: true)
        guard let preview = try JSONSerialization.jsonObject(with: previewData) as? [String: Any],
            preview["profile"] as? String == game,
            let sample = preview["sample_data_file"] as? String,
            sample.hasPrefix(workspace.appendingPathComponent("sample-data").path + "/")
        else {
            throw BuildError(
                message: "\(game): packaged layout preview did not use workspace sample data.")
        }
        print("\(game): packaged Workshop and CLI preview OK")
    }
    let data = try run(
        "/usr/sbin/installer", ["-showChoicesXML", "-pkg", pkg.path, "-target", "/"], quiet: true)
    guard
        let choices = try PropertyListSerialization.propertyList(from: data, format: nil)
            as? [[String: Any]]
    else { throw BuildError(message: "Invalid installer choices.") }
    func flatten(_ values: [[String: Any]]) -> [[String: Any]] {
        values.flatMap { [$0] + flatten($0["childItems"] as? [[String: Any]] ?? []) }
    }
    let selected = flatten(choices).filter {
        $0["choiceIdentifier"] as? String == "org.retrocanvas.commandcenter"
    }
    try require(
        selected.count == 1 && selected[0]["choiceIsEnabled"] as? Bool == true
            && selected[0]["choiceIsSelected"] as? Bool == true,
        "Installer does not permit installation on this Mac.")
    print("Installer requirements and local compatibility check OK")
}
let args = CommandLine.arguments
do {
    guard args.count >= 3 else {
        throw BuildError(
            message: "Usage: BuildChecks template DIR ID_FILE | bundle APP | package PKG")
    }
    switch args[1] {
    case "template":
        guard args.count == 4 else { throw BuildError(message: "template needs DIR and ID_FILE") }
        try template(URL(fileURLWithPath: args[2]), URL(fileURLWithPath: args[3]))
    case "bundle":
        guard args.count == 3 else { throw BuildError(message: "bundle needs APP") }
        try bundle(URL(fileURLWithPath: args[2]))
    case "package":
        guard args.count == 3 else { throw BuildError(message: "package needs PKG") }
        try package(URL(fileURLWithPath: args[2]))
    default: throw BuildError(message: "Unknown build check: \(args[1])")
    }
} catch {
    fputs("Build verification failed: \(error.localizedDescription)\n", stderr)
    exit(1)
}
