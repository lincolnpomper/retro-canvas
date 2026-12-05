import SwiftUI

struct GameCatalogList: View {
    @ObservedObject var model: Center
    let editingProfile: String?

    var body: some View {
        let gamesBySystem = Dictionary(grouping: model.filteredGames, by: \.system)
        return List(selection: $model.selected) {
            if model.systemFilter == "All Systems" {
                ForEach(gamesBySystem.keys.sorted(), id: \.self) { system in
                    Section {
                        ForEach(gamesBySystem[system, default: []], content: gameRow)
                    } header: {
                        Text(verbatim: system)
                    }
                }
            } else {
                ForEach(model.filteredGames, content: gameRow)
            }
        }.listStyle(.sidebar)
    }

    private func gameRow(_ game: Game) -> some View {
        let warnings = model.catalogWarnings(for: game)
        let editing = editingProfile == game.id
        let locked = editingProfile != nil && !editing
        return HStack(spacing: 10) {
            GameBadge(initials: game.initials)
            Text(verbatim: game.name)
                .fontWeight(.medium)
                .lineLimit(2)
                .truncationMode(.tail)
                .fixedSize(horizontal: false, vertical: true)
            if !warnings.isEmpty {
                Image(systemName: "exclamationmark.triangle.fill")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(.black)
                    .frame(width: 20, height: 20)
                    .background(Color(red: 1, green: 0.76, blue: 0.23), in: Circle())
                    .accessibilityHidden(true)
            }
            if editing {
                Spacer(minLength: 0)
                Image(systemName: "pencil")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(Color(nsColor: .labelColor))
                    .help(L("workshop.editing"))
                    .accessibilityHidden(true)
            }
        }
        .padding(.vertical, 3)
        .frame(maxWidth: .infinity, alignment: .leading)
        .opacity(locked ? 0.4 : 1)
        .animation(.easeInOut(duration: 0.2), value: locked)
        .help(locked ? L("workshop.close_to_switch_games") : game.name)
        .accessibilityElement(children: .combine)
        .accessibilityLabel(Text(verbatim: game.name))
        .accessibilityValue(Text(editing ? L("workshop.editing") : ""))
        .accessibilityHint(Text(warnings.isEmpty ? "" : L("catalog.warning_title")))
        .tag(game)
    }

}
