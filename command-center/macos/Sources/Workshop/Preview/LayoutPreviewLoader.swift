import Foundation

/// Runs the one-shot `preview` CLI command so layout rules stay in the shared C++ core.
struct LayoutPreviewLoader {
    let executable: URL?

    init(executable: URL? = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli"))
    {
        self.executable = executable
    }

    /// Blocking; call off the main thread. `layout` overrides the profile layout, e.g. an unsaved draft.
    func load(workspace: URL, profile: String, layout: URL? = nil) throws -> LayoutPreviewDocument {
        guard let executable, FileManager.default.isExecutableFile(atPath: executable.path) else {
            throw LayoutPreviewError.missingExecutable
        }
        var arguments = ["--workspace", workspace.standardizedFileURL.path, "preview", profile]
        if let layout { arguments += ["--layout", layout.standardizedFileURL.path] }
        arguments.append("--json")

        let result = try Self.run(executable, arguments: arguments, directory: workspace)
        guard result.status == 0 else {
            let message = String(decoding: result.error, as: UTF8.self).trimmingCharacters(
                in: .whitespacesAndNewlines)
            throw LayoutPreviewError.commandFailed(
                message.isEmpty ? "preview exited with status \(result.status)" : message)
        }
        return try LayoutPreviewDocument.decode(result.output)
    }

    private static func run(_ executable: URL, arguments: [String], directory: URL) throws -> (
        status: Int32, output: Data, error: Data
    ) {
        let process = Process()
        process.executableURL = executable
        process.arguments = arguments
        process.currentDirectoryURL = directory
        var environment = ProcessInfo.processInfo.environment
        environment["PATH"] = "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin"
        process.environment = environment
        let output = Pipe()
        let error = Pipe()
        process.standardOutput = output
        process.standardError = error
        try process.run()

        // Drain both pipes concurrently so a large render list cannot block the child.
        let errorReader = PipeReader(error)
        let outputData = output.fileHandleForReading.readDataToEndOfFile()
        let errorData = errorReader.wait()
        process.waitUntilExit()
        return (process.terminationStatus, outputData, errorData)
    }
}

private final class PipeReader: @unchecked Sendable {
    private let group = DispatchGroup()
    private var data = Data()

    init(_ pipe: Pipe) {
        group.enter()
        DispatchQueue.global().async { [self] in
            data = pipe.fileHandleForReading.readDataToEndOfFile()
            group.leave()
        }
    }

    func wait() -> Data {
        group.wait()
        return data
    }
}
