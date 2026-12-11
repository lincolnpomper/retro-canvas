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
            Text(L("ui.console_host", ["host": model.settings.console_host]))
            TextField(L("ui.rom_path_on_console"), text: $model.remoteROM)
            TextField(L("ui.save_path_on_console_optional"), text: $model.remoteSave)
            if !model.deploySettingsError.isEmpty {
                Text(verbatim: model.deploySettingsError).foregroundStyle(.red)
            }
            HStack {
                Spacer()
                Button(L("ui.cancel")) { model.deploySheet = false }
                Button(L("ui.deploy")) { model.deploy() }.disabled(
                    model.remoteROM.isEmpty || !model.consoleBinariesBundled)
            }
        }.padding(24).frame(width: 500)
    }
}
