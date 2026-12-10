import Foundation

struct RuntimeIssue: Identifiable, Equatable {
    let id: String
    let message: String
}

struct RuntimeChecks: Equatable {
    var workshop: [RuntimeIssue] = []
    var live: [RuntimeIssue] = []
    var validation: [RuntimeIssue] = []
    var captureMac: [RuntimeIssue] = []
    var captureConsole: [RuntimeIssue] = []
    var workshopOnly: Bool { live.contains { $0.id == "live-profile" } }

    static func evaluate(
        game: Game, workspace: URL, settings: AppSettings,
        resources: URL, ssh: Bool,
        fileManager: FileManager = .default
    ) -> RuntimeChecks {
        var checks = RuntimeChecks()
        func exists(_ url: URL) -> Bool { fileManager.fileExists(atPath: url.path) }
        func regularFile(_ url: URL) -> Bool {
            (try? url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true
        }
        func executable(_ url: URL) -> Bool {
            regularFile(url) && fileManager.isExecutableFile(atPath: url.path)
        }
        func issue(_ id: String, _ message: String) -> RuntimeIssue {
            RuntimeIssue(id: id, message: message)
        }
        let gameFolder = workspace.appendingPathComponent("profile/\(game.folder)")
        let layout = workspace.appendingPathComponent("profile/\(game.layout)")
        let currentSamples = workspace.appendingPathComponent("sample-data")
        let legacySamples = workspace.appendingPathComponent("workshop/sample-data")
        let sampleRoot =
            exists(currentSamples) || !exists(legacySamples) ? currentSamples : legacySamples
        let sample =
            game.sample.map { workspace.appendingPathComponent($0) }
            ?? sampleRoot.appendingPathComponent("\(game.system.lowercased())/\(game.id).json")
        let binary = resources.appendingPathComponent("bin/retro-canvas")
        let cli = resources.appendingPathComponent("bin/retro-canvas-cli")
        if !executable(cli) {
            checks.workshop.append(
                issue(
                    "workshop-binary",
                    L("requirements.workshop_is_missing_from_the_app_reinstall_the_app")))
        }
        if !exists(layout) {
            checks.workshop.append(
                issue("layout", L("requirements.the_game_s_layout_is_missing_from_the_workspace")))
        }
        if !exists(gameFolder.appendingPathComponent("components.json")) {
            checks.workshop.append(
                issue("catalog", L("requirements.the_game_s_component_catalog_is_missing")))
        }
        if !regularFile(workspace.appendingPathComponent("profile/shared/font.png")) {
            checks.workshop.append(
                issue("font", L("requirements.the_shared_panel_font_is_missing_from_the_workspace"))
            )
        }
        if !exists(sample) {
            checks.workshop.append(
                issue("sample", L("requirements.the_game_s_workshop_sample_data_is_missing")))
        }

        if !executable(cli) {
            checks.validation.append(
                issue(
                    "validator",
                    L("requirements.layout_validation_is_missing_from_the_app_reinstall_it")))
        }
        if !exists(layout) {
            checks.validation.append(
                issue("layout", L("requirements.the_game_s_layout_is_missing_from_the_workspace")))
        }
        if !exists(layout) {
            checks.live.append(
                issue("layout", L("requirements.the_game_s_layout_is_missing_from_the_workspace")))
        }
        if !exists(gameFolder.appendingPathComponent("components.json")) {
            checks.live.append(
                issue("catalog", L("requirements.the_game_s_component_catalog_is_missing")))
        }
        if !regularFile(workspace.appendingPathComponent("profile/shared/font.png")) {
            checks.live.append(
                issue("font", L("requirements.the_shared_panel_font_is_missing_from_the_workspace"))
            )
        }
        let profile = gameFolder.appendingPathComponent("profile.json")
        let object =
            (try? Data(contentsOf: profile)).flatMap { try? JSONSerialization.jsonObject(with: $0) }
            as? [String: Any]
        let capabilities = object?["capabilities"] as? [String: Any]
        let macos = capabilities?["macos"] as? [String: Any]
        let gameTest = macos?["game_test"] as? Bool == true
        if capabilities == nil && object != nil {
            checks.live.append(issue("outdated-profile", L("workspace.profile_incompatible")))
        }
        if !gameTest {
            checks.live.append(
                issue(
                    "live-profile",
                    L("requirements.live_testing_is_not_available_for_this_game_yet")))
        } else {
            let interpreter = object?["interpreter"] as? String
            if object?["id"] as? String != game.id || interpreter == nil
                || interpreter != URL(fileURLWithPath: interpreter ?? "").lastPathComponent
                || !exists(gameFolder.appendingPathComponent(interpreter ?? ""))
            {
                checks.live.append(
                    issue(
                        "profile",
                        L(
                            "requirements.the_game_s_live_profile_or_interpreter_is_missing_or_invalid"
                        )))
            }
            let core = game.system == "SNES" ? "snes9x" : "mgba"
            if !regularFile(
                URL(fileURLWithPath: settings.retroarch_cores).appendingPathComponent(
                    "\(core)_libretro.dylib"))
            {
                checks.live.append(issue("core", L("requirements.core_missing", ["core": core])))
            }
        }
        if !executable(URL(fileURLWithPath: settings.retroarch)) {
            let missing = issue(
                "retroarch",
                L("requirements.retroarch_was_not_found_install_it_or_choose_its_executable_"))
            checks.live.append(missing)
            checks.captureMac.append(missing)
        }
        if !executable(binary) {
            checks.live.append(
                issue(
                    "live-binary",
                    L("requirements.retro_canvas_is_missing_from_the_app_reinstall_the_app")))
            checks.captureMac.append(
                issue(
                    "capture-binary",
                    L("requirements.retro_canvas_is_missing_from_the_app_reinstall_the_app")))
        }
        if !executable(cli) {
            checks.live.append(
                issue(
                    "launcher",
                    L("requirements.the_game_launcher_is_missing_from_the_app_reinstall_it")))
        }
        if !executable(resources.appendingPathComponent("bin/screenshot-logical-size")) {
            checks.captureMac.append(
                issue(
                    "capture-helper",
                    L("requirements.the_mac_capture_helper_is_missing_from_the_app_reinstall_it")))
        }
        if !executable(cli) {
            checks.captureMac.append(
                issue(
                    "capture-cli",
                    L("requirements.the_mac_capture_tool_is_missing_from_the_app_reinstall_it")))
        }
        if !ssh {
            checks.captureConsole.append(
                issue("ssh", L("requirements.console_capture_requires_the_ssh_command")))
        }
        if !executable(cli) {
            checks.captureConsole.append(
                issue(
                    "capture-console-cli",
                    L("requirements.the_console_capture_tool_is_missing_from_the_app_reinstall_i")))
        }
        return checks
    }
}

enum DevelopmentCheckout {
    static func containsBuildTools(at root: URL, fileManager: FileManager = .default) -> Bool {
        [".git", "CMakeLists.txt", "scripts/build-macos.sh", "scripts/build-rocknix-local.sh"]
            .allSatisfy {
                fileManager.fileExists(atPath: root.appendingPathComponent($0).path)
            }
    }
}

struct GameAttention {
    struct Item: Hashable {
        let message: String
        var detail: String? = nil
    }

    let items: [Item]
    let showsSettings: Bool

    init(
        game: Game, warnings: [CatalogWarning], missingFiles: [String] = [], catalogError: String?,
        checks: RuntimeChecks
    ) {
        let issues =
            checks.workshop + checks.live + checks.validation + checks.captureMac
            + checks.captureConsole
        showsSettings = issues.contains { $0.id == "retroarch" || $0.id == "core" }

        var items: [Item] = []
        if let catalogError { items.append(Item(message: catalogError)) }
        if !missingFiles.isEmpty {
            items.append(
                Item(
                    message: L("catalog.missing_files") + "\n"
                        + missingFiles.joined(separator: "\n")))
        }
        var coveredIssues = Set<String>()
        let folder = "profile/\(game.folder)"
        for warning in warnings {
            if warning.path == "\(folder)/profile.json",
                let impact = checks.live.first(where: {
                    $0.id == "live-profile" || $0.id == "profile"
                })
            {
                items.append(
                    Item(
                        message: impact.message,
                        detail: warning.code == "missing_file" ? nil : warning.message))
                coveredIssues.insert(impact.id)
            } else if warning.code != "missing_file" {
                items.append(Item(message: warning.message))
            }
            if warning.code == "missing_file" || warning.code == "outside_workspace" {
                switch warning.path {
                case "profile/\(game.layout)": coveredIssues.insert("layout")
                case "\(folder)/components.json": coveredIssues.insert("catalog")
                case "profile/shared/font.png": coveredIssues.insert("font")
                default: break
                }
            }
            if warning.code == "sample_unavailable" || warning.path == "sample-data"
                || warning.path == "workshop/sample-data"
            {
                coveredIssues.insert("sample")
            }
        }
        items += issues.filter { coveredIssues.insert($0.id).inserted }.map {
            Item(message: $0.message)
        }
        var seen = Set<Item>()
        self.items = items.filter { seen.insert($0).inserted }
    }
}

enum CommandAvailability {
    // The system's python3 and swift are developer-tool shims: don't invoke them
    // when no toolchain is selected, because macOS may offer to install one.
    static func hasCommand(_ name: String) -> Bool {
        let fm = FileManager.default
        let inherited = ProcessInfo.processInfo.environment["PATH"] ?? ""
        let path = "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:" + inherited
        for dir in path.split(separator: ":") {
            let candidate = URL(fileURLWithPath: String(dir)).appendingPathComponent(name).path
            guard fm.isExecutableFile(atPath: candidate) else { continue }
            if candidate == "/usr/bin/python3" || candidate == "/usr/bin/swift" {
                let process = Process()
                process.executableURL = URL(fileURLWithPath: "/usr/bin/xcode-select")
                process.arguments = ["-p"]
                process.standardError = FileHandle.nullDevice
                let output = Pipe()
                process.standardOutput = output
                do {
                    try process.run()
                    process.waitUntilExit()
                    guard process.terminationStatus == 0,
                        let directory = String(
                            data: output.fileHandleForReading.readDataToEndOfFile(), encoding: .utf8
                        )?.trimmingCharacters(in: .whitespacesAndNewlines),
                        fm.isExecutableFile(
                            atPath: URL(fileURLWithPath: directory).appendingPathComponent(
                                "usr/bin/\(name)"
                            ).path)
                    else { continue }
                } catch { continue }
            }
            return true
        }
        return false
    }
}
