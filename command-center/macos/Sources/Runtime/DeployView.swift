import SwiftUI

struct DeployView: View {
    @ObservedObject var model: Center

    var body: some View {
        VStack(alignment: .leading, spacing: 15) {
            Text(L("ui.deploy_to_console_2")).font(.title2.bold())
            Text(L("ui.deploys_a_separate_test_port_for_the_selected_game_the_rom_m"))
                .foregroundStyle(.secondary)
            if !model.consoleBinariesBundled {
                Label(
                    L("ui.deploy_console_binaries_missing"), systemImage: "exclamationmark.triangle"
                ).foregroundStyle(.orange)
            }
            Picker(L("settings.consoles"), selection: $model.selectedConsoleHost) {
                ForEach(model.settings.consoles, id: \.host) { console in
                    Text("\(console.name) (\(console.host))").tag(console.host)
                }
            }
            .onChange(of: model.selectedConsoleHost) {
                if let game = model.selected { model.loadConsoleDeployPreference(game: game.id) }
            }
            TextField(L("ui.rom_path_on_console"), text: $model.remoteROM)
            TextField(L("ui.save_path_on_console_optional"), text: $model.remoteSave)
            if !model.deploySettingsError.isEmpty {
                Text(verbatim: model.deploySettingsError).foregroundStyle(.red)
            }
            HStack {
                Spacer()
                Button(L("ui.cancel")) { model.deploySheet = false }
                Button(L("ui.deploy")) { model.deploy() }.disabled(
                    model.remoteROM.isEmpty || model.selectedConsoleHost.isEmpty
                        || !model.consoleBinariesBundled)
            }
        }.padding(24).frame(width: 500)
    }
}
