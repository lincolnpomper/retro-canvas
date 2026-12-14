import AppKit
import SwiftUI

struct CaptureView: View {
    @ObservedObject var model: Center

    var body: some View {
        VStack(alignment: .leading, spacing: 15) {
            Text(L("ui.capture_screens")).font(.title2.bold())
            Text(L("ui.capture_a_game_test_on_this_mac_or_both_screens_of_the_conne"))
                .foregroundStyle(.secondary)
            if !model.gameRunning || model.gameSessionPath == nil {
                Label(
                    L("ui.no_game_test_started_by_command_center_is_active_use_test_wi"),
                    systemImage: "info.circle"
                )
                .foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            } else if !model.checks.captureMac.isEmpty {
                Label(model.checks.captureMac[0].message, systemImage: "exclamationmark.triangle")
                    .foregroundStyle(.orange).fixedSize(horizontal: false, vertical: true)
            }
            if model.settings.consoles.isEmpty {
                Text(L("settings.no_consoles")).foregroundStyle(.secondary)
            }
            Picker(L("settings.consoles"), selection: $model.captureConsoleHost) {
                ForEach(model.settings.consoles, id: \.host) { console in
                    Text("\(console.name) (\(console.host))").tag(console.host)
                }
            }
            Text(L("ui.save_to", ["path": model.settings.screenshots])).font(.caption)
                .textSelection(.enabled)
            HStack {
                Button(L("ui.capture_mac")) { model.captureMac() }.disabled(!model.canCaptureMac)
                Button(L("ui.capture_console")) {
                    model.captureSheet = false
                    if let executable = Bundle.main.resourceURL?.appendingPathComponent(
                        "bin/retro-canvas-cli"
                    ).path, let root = model.root {
                        model.run(
                            L("message.capture_console_screens"), executable,
                            [
                                "--workspace", root.path, "capture", "console", "--host",
                                model.captureConsoleHost, "--json",
                            ],
                            kind: .capture)
                    }
                }.disabled(
                    model.captureConsoleHost.isEmpty || !model.canCapture
                        || !model.checks.captureConsole.isEmpty
                )
                Spacer()
                Button(L("ui.cancel")) { model.captureSheet = false }
            }
        }.padding(24).frame(width: 540)
            .onAppear {
                model.captureConsoleHost =
                    model.settings.consoles.contains(where: {
                        $0.host == model.settings.console_host
                    })
                    ? model.settings.console_host : (model.settings.consoles.first?.host ?? "")
            }
    }
}

struct CaptureResultView: View {
    @ObservedObject var model: Center
    let result: CaptureResult

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text(L("ui.screens_captured")).font(.title2.bold())
            Text(L("ui.saved_to", ["path": result.top.deletingLastPathComponent().path]))
                .foregroundStyle(.secondary).textSelection(.enabled)
            HStack(alignment: .top, spacing: 16) {
                captureThumbnail(L("ui.top_screen"), result.top)
                captureThumbnail(L("ui.bottom_screen"), result.bottom)
            }
            HStack {
                Button(L("ui.show_in_finder")) {
                    NSWorkspace.shared.activateFileViewerSelecting([result.top, result.bottom])
                }
                Spacer()
                Button(L("ui.close")) { model.captureResult = nil }.keyboardShortcut(.defaultAction)
            }
        }.padding(24).frame(width: 720)
    }

    private func captureThumbnail(_ title: String, _ url: URL) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(title).font(.headline)
            if let image = NSImage(contentsOf: url) {
                Image(nsImage: image).resizable().interpolation(.none).aspectRatio(
                    contentMode: .fit
                )
                .frame(maxWidth: .infinity, maxHeight: 250).background(
                    .black, in: RoundedRectangle(cornerRadius: 6))
            }
            Button(L("ui.open_image")) { NSWorkspace.shared.open(url) }.buttonStyle(.link)
        }.frame(maxWidth: .infinity, alignment: .leading)
    }
}
