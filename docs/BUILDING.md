# Building and releasing Retro Canvas

Development and packaging reference for macOS and Windows. Run build commands
from the repository root unless otherwise noted.

## Release candidates

Release candidates are built manually by the **Build release candidate**
GitHub Actions workflow from `main`. Enter a version such as `0.2.0-rc.1`;
after both platform builds succeed, the workflow publishes a GitHub pre-release
with the macOS Apple Silicon package and Windows x64 Full and Lite installers.
The macOS package is unsigned and not notarized. The Windows Full installer
includes the Windows App SDK runtime; Lite requires it separately. The release
workflow caches the verified runtime installer between builds when the cache is
available. Build artifacts are retained for seven days. All installers use the
final application version, without the candidate suffix.
The About screen shows the Actions workflow run number and attempt as the build
number (for example, `3.1`). Both installers from the same run show the same
number, which remains unchanged when promoted. Local builds show `Local`.

Candidate release notes include the subjects and descriptions of commits on
`main` since the most recent published stable release on its first-parent
history. If there is no previous stable release on that history, they include
the full first-parent history. Review and edit the changes in the candidate's
notes before promotion. Leave the candidate metadata comment markers intact;
the enclosed candidate-only notice and build number are removed on promotion.

After testing a candidate, run **Promote release candidate** from `main` and
enter its tag, such as `v0.2.0-rc.1`. The workflow verifies its checksums and
creates the stable `v0.2.0` release at the same commit, using the same files
without rebuilding. Choose a new candidate if the files need changes.
The stable release retains the reviewed candidate notes outside the metadata
markers and adds the stable release and installer information.
Candidates built before the Full installer was included cannot be promoted by
the updated workflow; build a new candidate containing all three installers.

## Build and install on macOS

Building the installer from a checkout requires an Apple Silicon Mac running macOS 26 or newer, Xcode Command Line Tools, CMake, SDL2, Lua and Docker Desktop with Linux containers, to build the console binaries. The installed app does not require Docker. The build uses Homebrew's standard Apple Silicon location (`/opt/homebrew`). Run:

```sh
./command-center/macos/build.sh
open "build/command-center/Retro Canvas Command Center.pkg"
```

For development, `build.sh` can skip stages (see `build.sh --help`):

```sh
./command-center/macos/build.sh --tests-only     # native tools + Swift tests; no Docker, app or installer
./command-center/macos/build.sh --app-only       # app bundle without tests or installer
./command-center/macos/build.sh --skip-console   # reuse console binaries already in build/rocknix
./command-center/macos/build.sh --skip-console --app-only # quick app build; no Docker, tests or installer
```

`--skip-tests` and `--skip-package` skip single stages. Signed builds must run every stage.

`--clean` deletes `build/command-center` (app, installer and native tools) before building; `--clean-only` deletes it and exits. Neither touches `build/rocknix`, whose console binaries need Docker to rebuild.

The console stage builds only the three Linux ARM64 executables bundled for
deployment; the Linux CLI is optional. Its Docker build reuses an incremental
named volume isolated by checkout path and build image ID. Temporary containers
are removed, but the cache volume remains and is not affected by `--clean`.
Concurrent use of the same cache fails explicitly rather than corrupting it.
No existing services, ports, Docker settings or host bind mounts are changed.
To build the console artifacts independently:

```sh
./scripts/build-rocknix-local.sh --jobs 2
./scripts/build-rocknix-local.sh --with-cli
./scripts/build-rocknix-local.sh --no-cache
```

The default is four jobs; `--jobs 1` reduces resource use further. The container's
CPU quota matches the job count. `--no-cache` uses a temporary build directory
without changing the existing cache. Custom build images must provide `flock`
(util-linux). If Docker Buildx reports permission errors in its local activity
files, `DOCKER_BUILDKIT=0 ./command-center/macos/build.sh` can use the classic
builder where supported, without changing permissions or Docker configuration.

The minimum macOS defaults to 26.0. Homebrew libraries take the deployment target of the Mac that built them, so on macOS 27 the checks reject a 26.0 build: pass `--minimum-macos 27.2` there (that build then requires macOS 27.2). Build releases on macOS 26 to support both. When Homebrew's SDL2 is `sdl2-compat`, the build also bundles SDL3 (`brew install sdl3`).

The installer places **Retro Canvas Command Center.app** in `/Applications`, where Spotlight and the Applications view can find it. This initial build targets **Apple Silicon and macOS 26 or later**; Intel Macs and older macOS versions are not supported. The installer checks these requirements. `macos/BuildTools/BuildChecks.swift` checks that every included executable and library is arm64, its minimum macOS version does not exceed the app minimum, and it has no unbundled Homebrew dependencies. The build and its native checks do not require Python. The build also expands the final package and runs all bundled Workshop profiles with simulated data. Only tracked project files are included in the initial workspace.

The ordinary build is for local development: the app has an ad-hoc signature, and the installer is unsigned and not notarized. This is not a release-ready package and may be blocked by Gatekeeper on another Mac. For direct distribution, obtain both **Developer ID Application** and **Developer ID Installer** signing identities, then build with:

```sh
./command-center/macos/build.sh \
  --application-identity 'Developer ID Application: NAME (TEAMID)' \
  --installer-identity 'Developer ID Installer: NAME (TEAMID)'
```

Submit the resulting `.pkg` to Apple's notary service with `xcrun notarytool`, wait for acceptance, and staple the ticket with `xcrun stapler` before distributing. Signing and notarization require an Apple Developer account and credentials; the build does not submit anything automatically. The signed/notarized flow and installation on another Mac have not yet been verified.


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
Run `winapp restore` manually in `command-center/windows` after changing `winapp.yaml`,
or set `WINAPP_SDK_DIR` to an existing separately managed SDK.

## Build and test

From PowerShell at the repository root, build the core, CLI, panel and WinUI app:

```powershell
.\scripts\build-windows.ps1
```

Native C++ and WinUI tests run by default (Python tests are excluded).
Use `-SkipTests` to skip building and running them; `-Test` remains accepted for existing commands
and cannot be combined with `-SkipTests`.
The script checks formatting once in the core build and disables the duplicate
check in its WinUI build directories. A separate WinUI configuration enables the
check by default; when reusing one of those directories, pass
`-DRETRO_CANVAS_CHECK_FORMAT=ON` to CMake to enable it again.
Use `-Jobs 8` to change build parallelism, or `-UcrtBin` for a nonstandard
MSYS2 UCRT64 installation. The script finds Visual Studio with `vswhere` and
sets up MSVC separately from UCRT64. Close the app before rebuilding its
executable. The first UI configuration may restore the Windows App SDK as
explained above.

The app loads the shared `command-center/localization/en.json` catalog before
starting WinUI. A missing or invalid catalog stops startup with a fallback
error. Native error defaults used by standalone tools are generated from the
same catalog at CMake configure time; the localization test checks referenced
keys and generated defaults.

The Windows build also runs `scripts/check-localization.ps1`, including when
tests are skipped. It warns about duplicate or empty entries, missing literal
references and possibly unused keys across Windows, macOS and shared sources.
The latter are candidates for review, since some keys are constructed at
runtime. Run it independently with:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\check-localization.ps1
```

The macOS Command Center build
runs the same check when PowerShell (`pwsh`) is installed; otherwise it warns
that the check was skipped. These advisory warnings do not block the build.

Use `-Clean` to remove `build/native` before building, or `-CleanOnly` to
remove it and exit without requiring the toolchains. Close the app and any
running tests first. This removes native and WinUI builds, development packages,
installers and the downloaded runtime cache, but never `build/rocknix` or user
workspaces. `-CleanOnly` cannot be combined with `-Package`, `-Test` or
`-SkipTests`, or `-Installer`. For a fresh package build:

```powershell
.\scripts\build-windows.ps1 -Clean -Package
```

Keep the two build directories separate because they use different compilers.
Incremental builds reuse them; if a cache was configured for the wrong compiler,
use a fresh directory for that build. The preview locates
`build/native/retro-canvas-cli.exe` relative to the development repository and
adds the standard UCRT64 runtime directory to its own PATH when it finds the
CLI. Nonstandard MSYS2 runtime locations must already be on PATH.

## Build the console binaries

`powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-rocknix.ps1`
builds the three ROCKNIX Linux ARM64 binaries needed for deployment in
`build/rocknix` without Python, using the same Docker image as the Mac build.
Use `-WithCli` to additionally build the optional Linux command-line tool.
The Docker CLI needs a running Linux container engine (local or remote) with
ARM64 emulation; the CLI alone is insufficient. `-Jobs` controls parallelism
(default 2),
`-Image` selects an existing image and `-Output` selects another output folder.
Use `-Wsl` to call Docker inside the Ubuntu WSL distribution directly, without
Docker Desktop. `-WslDistribution` selects another WSL distribution. That
distribution needs Docker Engine, Docker Buildx and ARM64 binfmt emulation.
Windows packages include the binaries and integration script when all three
binaries are present in `build/rocknix`. Packaging rejects a partial set; if none
are present, the package omits the console files.

Incremental Linux build objects remain in a Docker volume keyed by checkout
path and image ID; changing the toolchain image selects a new cache. Sources
are copied into each temporary container, with no host bind mounts or exposed
ports. `-NoCache` builds without reusing or deleting the existing cache. A busy
cache fails explicitly; retry after the other build or use `-NoCache`.
The default remains two jobs for lower-resource PCs, and the container CPU quota
matches `-Jobs`. Use `-Jobs 1` to reduce resource use further. Custom images must
provide `flock` (util-linux). Cache volumes persist after the temporary container
is removed and are not deleted by the Windows build's `-Clean`/`-CleanOnly`.

## Prepare the two development packages

Run `.\scripts\build-windows.ps1 -Package` after building the tools. It creates
`build/native/package-full` and `build/native/package-lite`; neither is an
installer or a release. The script refuses to overwrite an existing package.
Use `-Clean -Package` to rebuild from scratch rather than deleting output manually.

Both contain the same native application, CLI, panel, `workspace-template.zip`, and
UCRT libraries. The full package additionally includes the Microsoft-signed
Windows App SDK 1.8.6 x64 runtime installer, downloaded from Microsoft and
verified by SHA-256 and Authenticode. The lite package requires a compatible
shared Windows App SDK runtime already installed. Its bootstrapper checks for
a matching runtime at launch. The two packages do not require .NET.

The runtime installer is included but is not run by these development folders.
For offline
packaging, run `scripts/package-windows.ps1` with `-RuntimeInstaller` pointing
to the verified official installer and select `-Variant Full`.

Each package is checked automatically before packaging reports success and
again before creating an installer. `scripts/test-windows-package.ps1` checks
required files, localization, artwork and profile discovery, then runs the
packaged CLI's layout validation and JSON preview and both headless Workshop
entry points for every bundled game. Its tool processes use a minimal Windows
PATH so an MSYS2 installation cannot hide missing bundled DLLs. These checks
remain enabled with `-SkipTests`, which only skips build-time unit tests.
To repeat the checks independently:

```powershell
.\scripts\test-windows-package.ps1 -PackageRoot .\build\native\package-lite
```

This is not a GUI launch test or a substitute for installing on a clean Windows
machine and checking runtime installation, upgrades and uninstall.

## Build Windows installers

Install Inno Setup 6 or 7, then build the app, both packages and both installers
in one command:

```powershell
.\scripts\build-windows.ps1 -Installer -Version 0.0.0-dev
```

`-Installer` implies `-Package`; `-Version` defaults to `0.0.0-dev` and
`-InnoCompiler <path>` selects a nonstandard ISCC.exe. Existing package folders
and installers are not overwritten. To rebuild everything from scratch, use
`-Clean -Installer`; like any `-Clean` build, this removes all of `build/native`,
including previous installers and the downloaded runtime cache. Close the app
before rebuilding it.

To build only the Lite installer, without downloading the runtime installer:

```powershell
.\scripts\build-windows.ps1 -Installer -PackageVariant Lite
```

`-PackageVariant` also accepts `Full` or `All` (the default), and works with
`-Package` when an installer is not needed. The standalone installer script
accepts the equivalent `-Variant Lite`, `-Variant Full`, or `-Variant All`.

Alternatively, after preparing both package folders, run
`.\scripts\build-installer-windows.ps1 -Version 0.0.0-dev`. The resulting
full and lite x64 installers are in `build/native/installers`. Use
`-InnoCompiler <path>` if ISCC.exe is not in a standard location or on PATH.
Existing installers are not overwritten. The package build needs to be repeated
after changing application files; the installer script uses the existing folders.

Both variants install per user and share an application identity, so either can
update the other. The full installer includes the Microsoft runtime installer and
runs it when the compatible runtime is absent. Lite checks the same minimum
runtime version as the application and directs users to Full if it is missing.
Neither removes the shared runtime on uninstall. Windows 11 x64 is the current
target. These development installers are unsigned and require clean-machine,
licensing, upgrade and signing validation before release. First-run workspace
creation uses the Windows local application data folder, normally outside
OneDrive. If no settings exist, the installed app creates `Retro-Canvas` there
from its template, including directories for test sessions and screenshots. An existing valid workspace is
reused without changing its files; an unrelated existing folder is left alone
and the app asks the user to choose a workspace in Settings. Existing settings
are respected. Each new workspace has a content marker. When the bundled
template changes, the app offers to update the workspace; choose No to defer.
Packaging computes `WorkspaceContentID.txt` from the template before archiving.
The installed app extracts `workspace-template.zip` into a temporary folder when
creating or updating a workspace, verifies the extracted content identifier, and
removes the temporary files afterwards. Development builds use the checkout
directly and do not offer workspace updates at startup. Choosing No in the
installed app suppresses the same offer until the bundled content changes.
Use Settings > Advanced > Update Workspace to check again without waiting for
another version. The action updates the active workspace, not an unsaved path
in Settings. An old profile without platform metadata also offers this action
in its attention card. Development builds use the checkout directly and cannot
apply an installed workspace template.
An existing workspace without a marker is also offered an update. Updating
replaces `profile` and `sample-data`, including edits within those folders, and
moves their previous contents into a uniquely named folder under
`.retro-canvas-backups`. Sample data from an older `workshop/sample-data` folder
is also backed up when updating; other files in `workshop` remain untouched.
Older workspaces continue to use their old sample data until updated.
Sessions, screenshots and unrelated
files remain in place. Close Workshop and game tests before updating. If an
update fails, an alert identifies any backup containing moved files and warns
when the workspace may be incomplete. Changes are not automatically undone;
inspect the backup before retrying. Failures are recorded as JSON lines in
`%APPDATA%\Retro Canvas\logs\workspace.log`; the alert also reports log-write
failures. Interrupted updates created by older versions are still recovered from
their existing recovery journal before the workspace is opened.
