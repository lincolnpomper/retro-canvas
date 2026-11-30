# Windows

See [Windows progress](../WINDOWS_PROGRESS.md) for the parity matrix and priorities.

An early C++/WinUI development preview is present. It is not an installer or a release build. It lists workspace games, filters by system, opens selected game files, starts one Workshop at a time, and validates layouts on selection, manually, and after relevant file changes. Windows directory notifications are debounced for one second. The preview loads the selected workspace or finds a development repository, and expects the MSYS2 CLI at `build/native/retro-canvas-cli.exe` in that repository. Supported profiles can also start an experimental isolated game test from the UI.

The preview uses a programmatic WinUI bootstrap adapted from the MIT-licensed [Microsoft winappCli C++ WinUI sample](https://github.com/microsoft/winappCli/tree/main/samples/cpp-app-winui). It registers the WinUI metadata provider and `XamlControlsResources` for the standard control templates. The native `NavigationView` supports a collapsible game list and a Settings item in its footer; a WinUI title bar is used where title-bar customization is supported. Settings uses WinUI `ContentDialog` and `TextBox` controls with native file and folder pickers. Artwork is generated from the editable shared SVGs at build time. Broader checks across themes, scaling, window sizes and accessibility, complete use of the shared localization catalog, workspace updates, game sessions, capture and packaging remain to be implemented. Workshop exit status is reported, but diagnostic output is not yet captured. Do not distribute this preview.

To build the preview for development, install Visual Studio C++ Build Tools, the Windows SDK, CMake, Ninja and [WinApp CLI](https://github.com/microsoft/WinAppCli), and make `winapp` available on PATH. Install `rsvg-convert` (MSYS2 package `mingw-w64-ucrt-x86_64-librsvg`) to rasterize the artwork. On the first CMake configuration, the build runs `winapp restore` automatically if `.winapp` is missing. This downloads the versions in `winapp.yaml`, can update the user NuGet cache and may install the Windows App SDK runtime. An existing `.winapp` is reused; run `winapp restore` manually in this directory after changing `winapp.yaml`. For a separately managed SDK, set `WINAPP_SDK_DIR` to its existing directory. The preview adds the standard `C:\msys64\ucrt64\bin` development path to its own process PATH when it finds the locally built CLI; other MSYS2 locations must be on PATH already. A runtime installation is currently required; a self-contained installer remains pending.

For a new Windows development machine:

1. Install Visual Studio Build Tools with the C++ desktop workload, an x64 MSVC toolset and a Windows SDK, plus Git, CMake, Ninja and MSYS2. Use an x64 Visual Studio developer command prompt for the WinUI build.
2. Install WinApp CLI with `winget install --id Microsoft.WinAppCli --exact --source winget`, or follow its official installation instructions. Open a new developer command prompt if needed, then run `where winapp` and `winapp --version` to verify that it is on that prompt's PATH. Internet access is needed for the first restore.
3. In an MSYS2 UCRT64 terminal, install the dependencies used by the separate core, CLI and panel build and the artwork converter:

   ```sh
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-sdl2-compat mingw-w64-ucrt-x86_64-lua mingw-w64-ucrt-x86_64-librsvg
   ```

Build the core, CLI and panel with the UCRT64 commands below, then build the UI using the separate MSVC prompt. Do not put the UCRT64 compiler or linker ahead of MSVC on the UI build's PATH. If CMake was configured with the wrong compiler, use a fresh build directory. Python is optional for the build; when detected, it enables additional tests, some of which currently fail on Windows because of path and encoding assumptions.

The normal development builds reuse two ignored directories: `build/native` for the core, CLI and panel, and `build/windows-ui` for the WinUI app. They are separate because the supported Windows setup uses different compilers (UCRT64 and MSVC). Re-running the commands updates these directories incrementally; a clean build is normally unnecessary. If a build cache is broken or was configured with the wrong compiler, remove only its corresponding build directory and configure it again. Neither directory needs to be copied between machines.

From the repository root in an x64 Visual Studio developer command prompt, use:

```bat
cmake -S command-center/windows -B build/windows-ui -G Ninja -DBUILD_TESTING=ON
cmake --build build/windows-ui
ctest --test-dir build/windows-ui --output-on-failure
```

Build the separate MSYS2 UCRT CLI and panel using the commands below before launching the preview. The restored shared collector and Windows-only verified-session path need a fresh Windows build, native tests and live GBA session validation; the historical results below predate that change. Check both normal shutdown and an unresponsive process when testing sessions.

The preview has been compiled with MSVC and launched on this machine. Game selection, validation status, the native Open files dialog and a Workshop window with simulated Fire Emblem data were checked interactively. The layout includes compact-width rules, but manual verification across window sizes and scaling remains pending. `workspace-watch-tests` checks native notifications, ignores unrelated changes and verifies debounce in a temporary workspace. This is only an initial integration check.

The per-game preference storage code validates the shared ROM/save/scale format, preserves other games and rejects malformed existing files before writing. The development UI selects an extracted ROM and verifies its identity before storing its path; it can also select or clear a save and change the scale. Temporary UI tests verified matching and non-matching ROMs, save selection and scale persistence without changing the user's settings. No Windows game capability is inferred from the macOS capability.

The preview has a native Windows settings dialog for the workspace, layout projects, test sessions, screenshots, RetroArch executable and cores, and console SSH host. It writes settings atomically, preserves unknown fields and refuses malformed existing files. The selected workspace is checked before saving and loaded on startup; the development CLI remains located relative to the executable's repository. To create a designer workspace, enter a new folder path outside the repository in Settings and confirm creation. Its parent must already exist; profiles and Workshop data are copied from the development repository through a temporary staging folder. Existing destinations and source links are rejected. A running Workshop or game test must be closed before switching workspaces. The UI creation, validation and Workshop were checked using temporary settings. If saving settings fails after the workspace is created, the new folder remains available for a later retry. This development workflow is not an installed workspace template; safe updates, backups and recovery are pending. The experimental game-test action uses the configured RetroArch, cores and session paths.

When neither RetroArch path is saved, the Windows preview looks for `retroarch.exe` and a sibling `cores` directory in the user's AppData RetroArch and Programs/RetroArch folders, `Games/RetroArch` and `RetroArch` on the system drive, and Steam's default installation under Program Files. The first match is suggested in Settings and used for a game test; nothing is saved until the user saves Settings. Explicit settings, including a partially configured pair, are preserved. Discovery does not search custom Steam libraries or arbitrary portable folders and does not verify the required core or session compatibility; choose paths manually when necessary. In particular, the installed Steam build described below is still rejected by the experimental launcher.

On this development machine, Steam's RetroArch is at `C:\Program Files (x86)\Steam\steamapps\common\RetroArch\retroarch.exe`; its `cores` folder contains `mgba_libretro.dll` and `snes9x_libretro.dll`. Their presence is not proof of a working isolated session. The preview does not yet configure or launch this installation.

An experimental Windows session supports three GBA profiles, gated by `--experimental`, an explicit game ID and a bounded duration. It checks ROM SHA-1, copies ROM and optional save into a retained session, checks the copies, isolates RetroArch's session paths and manages only the two child processes it launches. Windows UDP requests are paced after live testing showed that immediately consecutive requests could time out. Earlier tests with Steam RetroArch and mGBA read the ROM header and live memory, but those tests did not verify an active unit. The development UI can launch the same bounded session and displays its status; a user-confirmed Zero Mission test succeeded through that UI. Starting the Steam client was necessary in the earlier Steam test environment.

Early live tests, before history and core-option paths were explicitly redirected, caused RetroArch to write its global history and mGBA core-options files. Later tests redirected these files into the session and confirmed the two global files' hashes remained unchanged. The original test save was also checked and remained unchanged. RetroArch's network command interface listened on all IPv4 interfaces during these tests; network exposure must be addressed before this is offered as a normal user feature.

The experimental launcher requires RetroArch to support `network_cmd_bind_address`, requests `127.0.0.1`, and checks the launched process's UDP endpoint before starting the panel. The installed Steam build lacks that setting and is rejected; the official Windows nightly in `C:\Games\RetroArch` bound successfully to loopback. For controlled GBA sessions (Fire Emblem: The Sacred Stones, Metroid Fusion and Metroid Zero Mission), when `GET_STATUS` omits CRC32, the panel checks the session ROM's SHA-1 against the profile and compares the entire loaded GBA ROM memory with that file before accepting its identity. It rechecks random ROM regions during subsequent samples. This detects accidental content changes with high probability but is not protection against a malicious local process, nor a guarantee against a change that preserves the status and happens to evade sampling. Initial verification took about 18 seconds for Fire Emblem on the development machine. Live tests displayed Seth with 13/30 HP, updated to a second unit, and displayed Metroid Zero Mission from an existing save. A shorter Windows request interval in these controlled sessions brought Zero Mission samples to roughly 0.27 seconds. Other games and general-purpose connections still require CRC32; normal support and Steam compatibility remain pending.

The session identity adapter receives its core identifiers, ROM address, file extension and core filename from `windows_retroarch_session` in each enabled profile. The shared collector retains its existing GBA and SNES memory and identity checks; no new `runtime` profile configuration is required. Missing CRC is accepted only for the explicitly verified experimental Windows session. Current Lua interpreters transform already-collected values rather than issuing memory requests directly.

## Initial Windows toolchain check

On 2026-11-29, the C++ core, panel, CLI and native test targets were built on Windows using MSYS2 UCRT64 (GCC 16.2.0, CMake 4.5.1, Ninja, SDL2 compatibility layer and Lua 5.5.1). CMake accepts Lua 5.5.1 as satisfying its 5.4 minimum; this is an initial check, not a final dependency selection for distribution. Visual Studio 2022 Build Tools 17.14.45, MSVC 14.44.35207 and Windows SDK 10.0.26100.0 were also installed; MSVC successfully compiled `src/cli/sha1.cpp`, but a full MSVC build and Windows App SDK UI/packaging validation remain pending.

A separate Microsoft C++ WinUI sample (`winappCli/samples/cpp-app-winui`) was built with MSVC and Windows App SDK 1.8.260317003 and launched successfully with a window. This sample builds controls programmatically and explicitly lacks normal XAML resource styling; it is a toolchain smoke test, not a chosen UI architecture or a test of the Command Center. Its restore installed the Windows App SDK runtime on this development machine. XAML, native dialogs, SVG rendering and self-contained distribution remain to be validated.

For this MSYS2 setup, from PowerShell at the repository root:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cmake -S . -B build/native -G Ninja -DBUILD_TESTING=ON
cmake --build build/native -j 4
ctest --test-dir build/native --output-on-failure -j 4
```

The initial run passed 21 of 22 native tests, including headless CLI Workshop and Workshop reload. `layout-tests` initially failed because `profile/snes/super-metroid/images/border.png` was missing; after commit `aaf8aa2` added it, the test passed on rerun. Python tests were not configured because a working Python interpreter was not found. Console deployment is explicitly unavailable on Windows. These results do not validate a packaged application, a real ROM or RetroArch session, console integration, or the Windows App SDK.


The session manager lists the selected game's sessions and lets the user select inactive sessions. Before moving each one, it rechecks its identity, profile and process status. Missing or inaccessible PIDs block selection; PID reuse may block an inactive session. The Shell is asked to use the Recycle Bin and warn before permanent deletion if recycling is unavailable. Temporary fixtures validated the dialog and a local-volume backend operation reached the Recycle Bin; the unavailable-bin warning and final UI operation remain unverified.
