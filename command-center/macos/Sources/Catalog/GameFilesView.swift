import SwiftUI

struct GameFilesView: View {
    @ObservedObject var model: Center
    let game: Game

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text(L("ui.open_files")).font(.title2.bold())
            Text(game.name).font(.headline)
            Text(L("ui.open_files_in_your_preferred_editor_or_show_the_game_folder_"))
                .foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)
            VStack(spacing: 8) {
                Button {
                    model.reveal("profile/\(game.folder)")
                } label: {
                    fileAction(
                        L("ui.game_folder"), L("ui.layouts_images_and_other_game_files"), "folder")
                }
                Button {
                    model.openFile("profile/\(game.layout)")
                } label: {
                    fileAction(L("ui.layout"), L("ui.open_layout_json"), "rectangle.on.rectangle")
                }
                Button {
                    model.openFile("profile/\(game.folder)/components.json")
                } label: {
                    fileAction(
                        L("ui.components"), L("ui.open_components_json"), "square.stack.3d.up")
                }
                let sample =
                    model.checkedGame?.id == game.id ? model.checkedGame?.sample : game.sample
                Button {
                    if let sample { model.openFile(sample) }
                } label: {
                    fileAction(L("ui.sample_data"), L("ui.open_workshop_sample_data"), "doc.text")
                }.disabled(sample == nil)
            }.buttonStyle(.plain)
            HStack {
                Spacer()
                Button(L("ui.done")) { model.filesGame = nil }.keyboardShortcut(.defaultAction)
            }
        }.padding(24).frame(width: 530)
    }

    private func fileAction(_ title: String, _ subtitle: String, _ icon: String) -> some View {
        HStack(spacing: 12) {
            Image(systemName: icon).foregroundStyle(.tint).frame(width: 26)
            VStack(alignment: .leading, spacing: 2) {
                Text(title).fontWeight(.medium)
                Text(subtitle).font(.caption).foregroundStyle(.secondary)
            }
            Spacer()
            Image(systemName: "arrow.up.right").foregroundStyle(.secondary)
        }.padding(10).frame(maxWidth: .infinity, alignment: .leading).contentShape(Rectangle())
            .background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 7))
    }
}
