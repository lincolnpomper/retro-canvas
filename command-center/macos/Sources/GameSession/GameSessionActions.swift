import AppKit

@MainActor extension Center {
    func chooseFile(_ title: String, intoSave: Bool = false) {
        let panel = NSOpenPanel()
        panel.message = title
        panel.canChooseFiles = true
        panel.canChooseDirectories = false
        let directories = RecentGameDirectories()
        let kind: RecentGameDirectories.Kind = intoSave ? .save : .rom
        panel.directoryURL = directories.directory(for: kind)
        if panel.runModal() == .OK, let url = panel.url {
            directories.remember(file: url, kind: kind)
            gameSettingsError = ""
            if intoSave {
                save = url
            } else {
                rom = url
                verifyROM()
            }
        }
    }
    private func regularFile(_ url: URL) -> Bool {
        (try? url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true
            && FileManager.default.isReadableFile(atPath: url.path)
    }
    func loadGameTestPreference() {
        romCheckID = UUID()
        romChecking = false
        romValid = false
        romStatus = ""
        gameSettingsError = ""
        rom = nil
        save = nil
        testScale = 2
        savedTestPreference = nil
        guard let game = selected else { return }
        do {
            guard let preference = try testPreferences.all()[game.id],
                regularFile(URL(fileURLWithPath: preference.rom))
            else { return }
            savedTestPreference = preference
            rom = URL(fileURLWithPath: preference.rom)
            save = preference.save.map { URL(fileURLWithPath: $0) }
            testScale = preference.scale
        } catch {
            gameSettingsError = L(
                "errors.read_game_settings", ["error": error.localizedDescription])
        }
    }
    func openGameSettings() {
        loadGameTestPreference()
        gameSheet = true
        if rom != nil { verifyROM() }
    }
    func verifyROM(thenSave: Bool = false, thenPlay: Bool = false) {
        let checkID = UUID()
        romCheckID = checkID
        romValid = false
        guard let rom, let game = selected, let root else {
            romChecking = false
            romStatus = ""
            return
        }
        let executable = testPreferences.executable
        romChecking = true
        romStatus = L("message.checking_rom_hash")
        Task {
            let result = await Task.detached(priority: .userInitiated) {
                () -> Result<Bool, Error> in
                Result {
                    try ROMValidation.matches(
                        rom, workspace: root, gameID: game.id, cli: executable)
                }
            }.value
            guard romCheckID == checkID, self.rom == rom, selected == game else { return }
            romChecking = false
            switch result {
            case .success(true):
                romValid = true
                romStatus = L("rom.verified", ["game": game.name])
                if thenSave && gameSheet { self.saveGameSettings(game: game, rom: rom) }
                if thenPlay { self.launchVerifiedGame(game: game, rom: rom) }
            case .success(false):
                romStatus = L("rom.mismatch", ["game": game.name])
                if thenPlay { gameSheet = true }
            case .failure(let error):
                romStatus = L("rom.verify_error", ["error": error.localizedDescription])
                if thenPlay { gameSheet = true }
            }
        }
    }
    func confirmGameSettings() {
        gameSettingsError = ""
        verifyROM(thenSave: true)
    }
    private func saveGameSettings(game: Game, rom: URL) {
        if let save, !regularFile(save) {
            gameSettingsError = L(
                "message.the_selected_save_is_missing_or_unreadable_choose_another_sa")
            return
        }
        let preference = GameTestPreference(rom: rom.path, save: save?.path, scale: testScale)
        do {
            try testPreferences.save(preference, for: game.id)
            savedTestPreference = preference
            gameSheet = false
        } catch {
            gameSettingsError = L(
                "errors.save_game_settings", ["error": error.localizedDescription])
        }
    }
    func playGame() {
        loadGameTestPreference()
        guard let rom, regularFile(rom), savedTestPreference != nil else {
            gameSheet = true
            return
        }
        if let save, !regularFile(save) {
            gameSettingsError = L(
                "message.the_saved_test_save_is_missing_or_unreadable_choose_another_")
            gameSheet = true
            verifyROM()
            return
        }
        verifyROM(thenPlay: true)
    }
    func gameSessionArguments(game: Game, rom: URL, workspace: URL) -> [String] {
        var args = [
            "--workspace", workspace.path, "game", "mac", rom.path, "--expected", game.id,
            "--game-scale", String(testScale), "--events-json",
        ]
        if let save { args += ["--save", save.path] }
        return args
    }
    private func launchVerifiedGame(game: Game, rom: URL) {
        recheckRequirements()
        guard liveReady, !busy, selected == game else { return }
        if let save, !regularFile(save) {
            gameSettingsError = L(
                "message.the_selected_save_is_missing_or_unreadable_choose_another_sa")
            gameSheet = true
            return
        }
        guard
            let executable = Bundle.main.resourceURL?.appendingPathComponent("bin/retro-canvas-cli")
                .path, let root
        else { return }
        let args = gameSessionArguments(game: game, rom: rom, workspace: root)
        gameSheet = false
        run(L("message.game_session"), executable, args, kind: .game)
    }
}
