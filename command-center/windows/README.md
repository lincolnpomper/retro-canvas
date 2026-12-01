# Windows Command Center

The C++/WinUI development preview can browse workspace games, validate layouts,
and launch the [Workshop](../../docs/WORKSHOP.md). Use a development checkout;
there is no release installer. See [Windows progress](../WINDOWS_PROGRESS.md)
for the feature matrix, verification history, and remaining work.

## Set up the toolchains

1. Install Visual Studio Build Tools with the C++ desktop workload, an x64 MSVC
   toolset and a Windows SDK, plus Git, CMake, Ninja, and MSYS2.
2. Install [WinApp CLI](https://github.com/microsoft/WinAppCli) with
   `winget install --id Microsoft.WinAppCli --exact --source winget`.
   In a new x64 Visual Studio developer command prompt, check `where winapp`
   and `winapp --version`.
3. In an MSYS2 UCRT64 terminal, install the core, CLI, panel, and artwork tools:

   ```sh
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-sdl2-compat mingw-w64-ucrt-x86_64-lua mingw-w64-ucrt-x86_64-librsvg
   ```

`rsvg-convert` rasterizes the shared SVG artwork during the UI build. Make it
available to the UI build without putting UCRT64's compiler or linker ahead
of MSVC on PATH. Python is optional; when found it enables additional tests,
some of which have Windows path and encoding limitations.

The first UI configuration runs `winapp restore` if `.winapp` is missing.
It requires internet access, restores the versions in `winapp.yaml`, and may
update the NuGet cache and install the required Windows App SDK runtime.
Run `winapp restore` manually in this directory after changing `winapp.yaml`,
or set `WINAPP_SDK_DIR` to an existing separately managed SDK.

## Build and test

Build the core, CLI, and panel first. From PowerShell at the repository root,
assuming the standard MSYS2 installation:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cmake -S . -B build/native -G Ninja -DBUILD_TESTING=ON
cmake --build build/native -j 4
ctest --test-dir build/native --output-on-failure -j 4
```

In a separate x64 Visual Studio developer command prompt at the repository root:

```bat
cmake -S command-center/windows -B build/windows-ui -G Ninja -DBUILD_TESTING=ON
cmake --build build/windows-ui
ctest --test-dir build/windows-ui --output-on-failure
```

Keep the two build directories separate because they use different compilers.
Incremental builds reuse them; if a cache was configured for the wrong compiler,
use a fresh directory for that build. The preview locates
`build/native/retro-canvas-cli.exe` relative to the development repository and
adds the standard UCRT64 runtime directory to its own PATH when it finds the
CLI. Nonstandard MSYS2 runtime locations must already be on PATH.

## Use the preview

Run `build/windows-ui/RetroCanvasCommandCenter.exe` from the development checkout.

- **Workspace:** Use Settings to select an existing workspace. To create one,
  enter a new folder outside the checkout whose parent already exists, then
  confirm. The preview stages profiles and sample data from the checkout before
  creating the folder. Close Workshop and any game test before switching.
  If saving Settings fails after creation, the folder remains available to select.
- **Workshop:** Select a game and open Workshop to preview its layout. Only one
  Workshop can run at a time. Open the game files from the app and use its layout
  validation status to check the selected layout.
- **Game test:** Choose an extracted ROM, an optional save, and a scale in the
  game's settings. See the [feature matrix](../WINDOWS_PROGRESS.md#comparison-with-macos)
  for supported profiles and limits. The CLI requires `--experimental`, an
  explicit game ID, and a bounded duration. Sessions retain copies of the game
  files; they do not play against the original save.
- **Sessions:** The session manager rechecks identity, profile, and process
  status before requesting the Recycle Bin. Missing or inaccessible PIDs and
  reused PIDs can block an inactive session. If recycling is unavailable,
  Windows is asked to warn before permanent deletion.

If neither RetroArch path is configured, the preview suggests the first
`retroarch.exe` with an adjacent `cores` directory it finds in the user's AppData
`RetroArch` or `Programs/RetroArch` folders, `Games/RetroArch` or `RetroArch` on
the system drive, or Steam's default Program Files location. It does not save
the suggestion automatically or override explicit paths. For a custom Steam
library or portable install, choose paths manually. Discovery does not establish
compatibility: the experimental launcher requires a RetroArch build supporting
`network_cmd_bind_address` and checks that the session UDP endpoint binds to
`127.0.0.1`. The tested Steam build is not compatible.
