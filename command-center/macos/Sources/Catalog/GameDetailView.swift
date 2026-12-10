import SwiftUI

struct GameDetailView: View {
    @ObservedObject var model: Center
    @ObservedObject var validation: LayoutValidation
    @ObservedObject var workshop: WorkshopEditorHost
    let game: Game
    let detailWidth: CGFloat
    let showsWorkshopArtwork: Bool

    var body: some View {
        gameView(game, detailWidth: detailWidth, showsWorkshopArtwork: showsWorkshopArtwork)
    }

    func gameView(_ game: Game, detailWidth: CGFloat, showsWorkshopArtwork: Bool) -> some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 22) {
                attentionCard(game)
                if !game.layout.isEmpty && model.catalogCheckError == nil {
                    if let editor = workshop.editor, editor.profile == game.id {
                        WorkshopEditorView(
                            model: editor, availableWidth: max(0, detailWidth - 56),
                            onClose: { workshop.editor = nil }
                        ) {
                            workshopValidationStatus
                        }
                        .transition(.move(edge: .trailing).combined(with: .opacity))
                    } else {
                        workshopCard(game, showsArtwork: showsWorkshopArtwork)
                    }
                    if model.workshopRunning {
                        Label(
                            L("ui.workshop_open", ["game": model.workshopGameName ?? L("ui.game")]),
                            systemImage: "macwindow"
                        ).font(.caption).foregroundStyle(.secondary)
                    }
                    if model.checks.live.contains(where: { $0.id == "outdated-profile" }) {
                        HStack {
                            Text(L("workspace.profile_incompatible")).foregroundStyle(.secondary)
                            Spacer()
                            Button(L("message.update_workspace")) { model.updateWorkspace() }
                                .disabled(model.busy || model.workshopRunning || model.gameRunning)
                        }.padding(12).background(
                            .quaternary.opacity(0.35), in: RoundedRectangle(cornerRadius: 8))
                    }
                    Text(L("ui.game_tools")).font(.headline)
                    LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 10)
                    {
                        Button {
                            model.filesGame = game
                        } label: {
                            tile(L("ui.open_files"), L("ui.layout_components_and_images"), "folder")
                        }.buttonStyle(.plain)
                        HStack(spacing: 8) {
                            Button {
                                if model.savedTestPreference == nil {
                                    model.openGameSettings()
                                } else {
                                    model.playGame()
                                }
                            } label: {
                                HStack(spacing: 12) {
                                    Image(systemName: "play.circle").font(.title3).foregroundStyle(
                                        .tint
                                    ).frame(width: 34, height: 34).background(
                                        .quaternary, in: RoundedRectangle(cornerRadius: 7))
                                    VStack(alignment: .leading, spacing: 3) {
                                        Text(L("ui.test_with_game")).fontWeight(.semibold)
                                        Text(
                                            model.romChecking
                                                ? L("ui.checking_rom")
                                                : (model.savedTestPreference.map {
                                                    L(
                                                        "ui.saved_rom_scale",
                                                        [
                                                            "name": URL(fileURLWithPath: $0.rom)
                                                                .lastPathComponent,
                                                            "scale": String($0.scale),
                                                        ])
                                                } ?? L("ui.choose_rom_save"))
                                        )
                                        .font(.caption).foregroundStyle(.secondary).lineLimit(1)
                                    }
                                    Spacer(minLength: 0)
                                }.contentShape(Rectangle())
                            }.buttonStyle(.plain).disabled(
                                model.busy || !model.liveReady || model.romChecking)
                            if model.savedTestPreference != nil {
                                Button(L("ui.settings")) { model.openGameSettings() }.buttonStyle(
                                    .borderless
                                ).disabled(model.busy || model.romChecking)
                            } else {
                                Image(systemName: "chevron.right").foregroundStyle(.secondary)
                            }
                        }.padding(12).frame(maxWidth: .infinity, minHeight: 66).background(
                            .quaternary.opacity(0.35), in: RoundedRectangle(cornerRadius: 8))
                        Button {
                            model.captureSheet = true
                        } label: {
                            tile(
                                L("ui.capture_screens"), L("ui.capture_a_running_session"), "camera"
                            )
                        }.buttonStyle(.plain).disabled(
                            !model.canCapture
                                || (!model.checks.captureMac.isEmpty
                                    && !model.checks.captureConsole.isEmpty)
                        )
                        Button {
                            model.sessionsGame = game
                        } label: {
                            tile(
                                L("ui.manage_test_sessions"), L("ui.review_saved_test_sessions"),
                                "clock.arrow.circlepath")
                        }.buttonStyle(.plain)
                    }
                    DisclosureGroup(L("ui.developer_tools")) {
                        VStack(alignment: .leading, spacing: 10) {
                            if let root = model.root,
                                DevelopmentCheckout.containsBuildTools(at: root)
                            {
                                HStack {
                                    Button(L("ui.build_mac")) {
                                        model.run(
                                            L("ui.build_mac"), "/bin/bash",
                                            ["scripts/build-macos.sh"])
                                    }
                                    Button(L("ui.build_app_only")) {
                                        model.run(
                                            L("message.build_app"), "/bin/bash",
                                            ["scripts/build-macos.sh", "--app-only"])
                                    }
                                    Button(L("ui.run_tests")) {
                                        model.run(
                                            L("message.tests"), "/usr/bin/env",
                                            [
                                                "ctest", "--test-dir", "build/native",
                                                "--output-on-failure",
                                            ])
                                    }
                                    Button(L("ui.build_console")) {
                                        model.run(
                                            L("ui.build_console"), "/bin/bash",
                                            ["scripts/build-rocknix-local.sh"])
                                    }
                                }
                            }
                            HStack {
                                Button(L("ui.validate_all_layouts")) {
                                    if let executable = Bundle.main.resourceURL?
                                        .appendingPathComponent("bin/retro-canvas-cli").path,
                                        let root = model.root
                                    {
                                        model.run(
                                            L("ui.validate_all_layouts"), executable,
                                            ["--workspace", root.path, "validate"])
                                    }
                                }
                                Button(L("ui.deploy_to_console")) { model.openDeploySheet() }
                                Button(L("ui.list_old_sessions")) {
                                    if let executable = Bundle.main.resourceURL?
                                        .appendingPathComponent("bin/retro-canvas-cli").path
                                    {
                                        model.run(
                                            L("message.list_sessions"), executable,
                                            ["sessions", "list"])
                                    }
                                }
                            }
                        }.padding(.top, 10).disabled(model.busy)
                    }
                }
                Divider()
                HStack {
                    if model.busy { ProgressView().controlSize(.small) }
                    Text(model.status).font(.caption).foregroundStyle(.secondary)
                    Spacer()
                    Button(model.showOutput ? L("ui.hide_output") : L("ui.show_output")) {
                        model.showOutput.toggle()
                    }
                }
                if model.showOutput {
                    ScrollView {
                        Text(model.output.isEmpty ? L("ui.no_output_yet") : model.output).font(
                            .system(.caption, design: .monospaced)
                        ).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading)
                    }.frame(minHeight: 100, maxHeight: 230).padding(10).background(
                        .quaternary.opacity(0.5), in: RoundedRectangle(cornerRadius: 8))
                }
            }.padding(28)
        }
        .safeAreaInset(edge: .top, spacing: 0) {
            VStack(alignment: .leading, spacing: 5) {
                HStack(alignment: .firstTextBaseline, spacing: 12) {
                    Text(game.name).font(.title2.bold()).lineLimit(1)
                        .help(game.name).accessibilityAddTraits(.isHeader)
                    Text(game.system).font(.caption.weight(.semibold)).foregroundStyle(.secondary)
                        .fixedSize()
                    if workshop.editor?.profile != game.id && model.checks.workshopOnly {
                        Text(L("ui.workshop_only")).font(.caption).foregroundStyle(.white).padding(
                            8
                        )
                        .background(Color(red: 0.38, green: 0.37, blue: 0.31), in: Capsule())
                    }
                    Spacer(minLength: 0)
                    if let editor = workshop.editor, editor.profile == game.id {
                        WorkshopEditorToolbar(
                            model: editor, onOpenWindow: { model.openWorkshop(for: game) },
                            onClose: { workshop.editor = nil }
                        )
                        .fixedSize()
                    }
                }
                if workshop.editor?.profile != game.id {
                    Text(L("ui.design_preview_and_validate_this_games_panel")).foregroundStyle(
                        .secondary)
                }
            }
            .padding(.horizontal, 28)
            .padding(.vertical, 12)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(.bar)
            .overlay(alignment: .bottom) { Divider() }
        }
    }

    @ViewBuilder private func attentionCard(_ game: Game) -> some View {
        let attention = model.attention(for: game)
        if !attention.items.isEmpty {
            VStack(alignment: .leading, spacing: 8) {
                Label(
                    L("ui.some_features_need_attention"),
                    systemImage: "exclamationmark.triangle.fill"
                )
                .font(.headline)
                .accessibilityAddTraits(.isHeader)
                ForEach(attention.items, id: \.self) { item in
                    VStack(alignment: .leading, spacing: 3) {
                        Text(item.message)
                        if let detail = item.detail { Text(detail).foregroundStyle(.secondary) }
                    }.font(.callout).fixedSize(horizontal: false, vertical: true)
                }
                HStack {
                    if attention.showsSettings {
                        Button(L("ui.settings"), action: model.showSettings).disabled(model.busy)
                    }
                    if let root = model.root {
                        if game.layout.isEmpty {
                            Button(L("ui.refresh_games")) { model.load(root) }
                        } else {
                            Button(L("ui.recheck")) { model.recheckRequirements() }
                        }
                    }
                }
            }.padding(14).frame(maxWidth: .infinity, alignment: .leading)
                .background(Color.orange.opacity(0.12), in: RoundedRectangle(cornerRadius: 10))
        }
    }

    private func openInlineWorkshop(_ game: Game) {
        guard let root = model.root else { return }
        let editor = WorkshopEditorModel(
            gameName: game.name, workspace: root, profile: game.id,
            layoutFile: root.appendingPathComponent("profile/\(game.layout)"))
        withAnimation(.easeInOut(duration: 0.2)) { workshop.editor = editor }
    }

    private func workshopCard(_ game: Game, showsArtwork: Bool) -> some View {
        HStack(spacing: 24) {
            if showsArtwork {
                GameArtwork(gameID: game.id)
                    .frame(width: 160, height: 110)
            }
            VStack(alignment: .leading, spacing: 9) {
                Text(L("ui.workshop")).font(.caption.weight(.semibold)).foregroundStyle(.secondary)
                Text(L("workshop.card_title")).font(.title3.bold())
                Text(L("workshop.card_description")).foregroundStyle(.secondary)
                HStack {
                    Button(L("workshop.edit_layout")) { openInlineWorkshop(game) }
                        .buttonStyle(.borderedProminent)
                        .disabled(model.root == nil || model.busy || !model.workshopReady)
                        .fixedSize()
                    Button(L("workshop.run_sample_data")) { model.openWorkshop(for: game) }
                        .help(L("workshop.run_sample_data_help"))
                        .disabled(!model.workshopRunning && (model.busy || !model.workshopReady))
                        .fixedSize()
                    Spacer(minLength: 0)
                    Picker(L("ui.scale"), selection: $model.scale) {
                        ForEach(1...6, id: \.self) { Text("\($0)×").tag($0) }
                    }.frame(width: 115)
                }
                workshopValidationStatus
            }
        }
        .padding(20)
        .background(.quaternary.opacity(0.4), in: RoundedRectangle(cornerRadius: 12))
    }

    @ViewBuilder private var workshopValidationStatus: some View {
        switch validation.state {
        case .issues:
            workshopValidationWarning(
                L("ui.layout_issues_found"), symbol: "exclamationmark.triangle.fill")
        case .unavailable:
            workshopValidationWarning(
                L("ui.validation_unavailable"), symbol: "exclamationmark.circle.fill")
        case .waiting, .validating, .valid:
            EmptyView()
        }
    }

    private func workshopValidationWarning(_ title: String, symbol: String) -> some View {
        DisclosureGroup {
            Text(validation.details.isEmpty ? L("validation.no_report_yet") : validation.details)
                .font(.system(.caption, design: .monospaced))
                .textSelection(.enabled)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(.top, 8)
        } label: {
            Label {
                Text(title)
            } icon: {
                Image(systemName: symbol).foregroundStyle(.orange)
            }.font(.caption.weight(.medium))
        }
    }

    func tile(_ title: String, _ subtitle: String, _ icon: String) -> some View {
        HStack(spacing: 12) {
            Image(systemName: icon).font(.title3).foregroundStyle(.tint).frame(
                width: 34, height: 34
            ).background(.quaternary, in: RoundedRectangle(cornerRadius: 7))
            VStack(alignment: .leading, spacing: 3) {
                Text(title).fontWeight(.semibold)
                Text(subtitle).font(.caption).foregroundStyle(.secondary)
            }
            Spacer()
            Image(systemName: "chevron.right").foregroundStyle(.secondary)
        }.padding(12).frame(maxWidth: .infinity, minHeight: 66, alignment: .leading).background(
            .quaternary.opacity(0.35), in: RoundedRectangle(cornerRadius: 8))
    }
}
