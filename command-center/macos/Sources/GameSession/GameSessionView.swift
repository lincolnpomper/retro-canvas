import SwiftUI

struct GameSessionView: View {
    @ObservedObject var model: Center

    var body: some View {
        VStack(alignment: .leading, spacing: 15) {
            Text(L("ui.test_with_game")).font(.title2.bold())
            Text(L("ui.choose_a_rom_for_the_selected_game_the_original_save_is_not_"))
                .foregroundStyle(.secondary)
            HStack {
                Button(L("ui.choose_rom")) { model.chooseFile(L("ui.choose_a_supported_rom")) }
                Text(model.rom?.lastPathComponent ?? L("message.no_rom_selected")).lineLimit(1)
            }
            if !model.romStatus.isEmpty {
                Label(
                    model.romStatus,
                    systemImage: model.romValid
                        ? "checkmark.circle"
                        : (model.romChecking ? "hourglass" : "exclamationmark.triangle.fill")
                )
                .foregroundStyle(
                    model.romValid
                        ? Color.green : (model.romChecking ? Color.secondary : Color.orange)
                )
                .fixedSize(horizontal: false, vertical: true)
            }
            HStack {
                Button(L("ui.choose_save")) {
                    model.chooseFile(L("ui.choose_a_save"), intoSave: true)
                }
                Text(model.save?.lastPathComponent ?? L("message.optional")).lineLimit(1)
                if model.save != nil {
                    Button(L("ui.clear")) {
                        model.save = nil
                        model.gameSettingsError = ""
                    }
                }
            }
            if !model.gameSettingsError.isEmpty {
                Label(model.gameSettingsError, systemImage: "exclamationmark.triangle.fill")
                    .foregroundStyle(.orange).fixedSize(horizontal: false, vertical: true)
            }
            Picker(L("ui.game_scale"), selection: $model.testScale) {
                ForEach(1...6, id: \.self) { Text("\($0)×").tag($0) }
            }
            HStack {
                Spacer()
                Button(L("ui.cancel")) { model.gameSheet = false }
                Button(L("ui.ok")) { model.confirmGameSettings() }.keyboardShortcut(.defaultAction)
                    .disabled(!model.romValid || model.romChecking)
            }
        }.padding(24).frame(width: 500)
    }
}
