#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
minimum_macos=26.0
app_identity=-
installer_identity=
build_console=1
build_app=1
run_tests=1
build_package=1
clean=0
clean_only=0

usage() {
  cat <<'USAGE'
Usage: build.sh [options]

Stages (all run by default):
  --skip-console        Do not use Docker. Reuses build/rocknix if present; otherwise
                        the app is built without console binaries (deploy disabled).
  --skip-tests          Do not compile or run the Swift tests.
  --skip-package        Build the app but not the installer package.
  --tests-only          Build the native tools and run the Swift tests only
                        (no Docker, app bundle or installer).
  --app-only            Same as --skip-tests --skip-package.
  --minimum-macos VER   Minimum macOS version (default 26.0). Homebrew libraries built
                        on a newer macOS require a matching value, e.g. 27.2.

Cleaning (never touches build/rocknix, which needs Docker to rebuild):
  --clean               Delete build/command-center before building.
  --clean-only          Delete build/command-center and exit without building.

Signing (release builds; incompatible with skipped stages):
  --application-identity ID --installer-identity ID

Quick local app build (no Docker, tests or installer):
  ./command-center/macos/build.sh --skip-console --app-only
USAGE
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --application-identity) [ "$#" -ge 2 ] || { echo 'Missing application signing identity' >&2; exit 2; }; app_identity="$2"; shift 2;;
    --installer-identity) [ "$#" -ge 2 ] || { echo 'Missing installer signing identity' >&2; exit 2; }; installer_identity="$2"; shift 2;;
    --skip-console) build_console=0; shift;;
    --skip-tests) run_tests=0; shift;;
    --skip-package) build_package=0; shift;;
    --tests-only) build_console=0; build_app=0; build_package=0; run_tests=1; shift;;
    --app-only) run_tests=0; build_package=0; shift;;
    --minimum-macos) [ "$#" -ge 2 ] || { echo 'Missing macOS version' >&2; exit 2; }; minimum_macos="$2"; shift 2;;
    --clean) clean=1; shift;;
    --clean-only) clean=1; clean_only=1; shift;;
    -h|--help) usage; exit 0;;
    *) echo "Unknown option: $1" >&2; usage >&2; exit 2;;
  esac
done
output="$PWD/build/command-center"
if [ "$clean" = 1 ]; then
  echo "Removing $output"
  rm -rf -- "$output"
fi
if [ "$clean_only" = 1 ]; then
  echo 'Clean complete.'; exit 0
fi
if { [ "$app_identity" = - ] && [ -n "$installer_identity" ]; } || { [ "$app_identity" != - ] && [ -z "$installer_identity" ]; }; then
  echo 'Provide both Developer ID Application and Developer ID Installer identities, or neither for a local build.' >&2; exit 2
fi
if [ "$app_identity" != - ] && { [ "$build_console" = 0 ] || [ "$run_tests" = 0 ] || [ "$build_package" = 0 ] || [ "$build_app" = 0 ]; }; then
  echo 'Signed builds must run every stage.' >&2; exit 2
fi
[[ "$minimum_macos" =~ ^[0-9]+(\.[0-9]+){0,2}$ ]] || { echo "Invalid macOS version: $minimum_macos" >&2; exit 2; }
export RETRO_CANVAS_MINIMUM_MACOS="$minimum_macos"
[ "$(uname -s)" = Darwin ] && [ "$(uname -m)" = arm64 ] || { echo 'Build on an Apple Silicon Mac.' >&2; exit 1; }

app="$output/Retro Canvas Command Center.app"
native_build="$output/native-arm64-macos-$minimum_macos"
sign_args=(--force --sign "$app_identity")
if [ "$app_identity" != - ]; then sign_args+=(--options runtime --timestamp); fi
console_binaries=(build/rocknix/retro-canvas build/rocknix/retro-canvas-console-launcher build/rocknix/retro-canvas-console-installer)
sources=command-center/macos/Sources
# The Workshop module is split into Preview/, Layout/ and Editor/ subdirectories.
workshop_sources=()
while IFS= read -r file; do workshop_sources+=("$file"); done < <(find "$sources/Workshop" -name '*.swift' | sort)
app_sources=("$sources/Localization.swift" "$sources/RetroCanvasCommandCenter.swift" "$sources/GameArtwork.swift" "$sources/Catalog/GameCatalog.swift" "$sources/Catalog/CatalogActions.swift" "$sources/Catalog/GameCatalogList.swift" "$sources/Catalog/GameDetailView.swift" "$sources/Catalog/GameFilesView.swift" "$sources/Settings/AppSettings.swift" "$sources/Settings/SettingsActions.swift" "$sources/Settings/SettingsView.swift" "$sources/Workspace/WorkspaceManager.swift" "$sources/Workspace/WorkspaceActions.swift" "$sources/LayoutValidation.swift" "$sources/RuntimeChecks.swift" "$sources/Runtime/CaptureActions.swift" "$sources/Runtime/CaptureViews.swift" "$sources/Runtime/DeployActions.swift" "$sources/Runtime/DeployView.swift" "$sources/Runtime/WorkshopActions.swift" "$sources/GameSession/ROMValidation.swift" "$sources/GameSession/GameTestPreferences.swift" "$sources/GameSession/GameSessionActions.swift" "$sources/GameSession/GameSessionView.swift" "$sources/Sessions/SessionManagement.swift" "$sources/Sessions/SessionManagementView.swift" "${workshop_sources[@]}")

build_native() {
  if [ -x /opt/homebrew/bin/cmake ]; then export PATH="/opt/homebrew/bin:$PATH"; fi
  cmake -S . -B "$native_build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET="$minimum_macos" \
    -DSDL2_DIR=/opt/homebrew/opt/sdl2/lib/cmake/SDL2
  cmake --build "$native_build" --target retro-canvas retro-canvas-cli -j4
}

build_console_binaries() {
  # Console artifacts are produced at build time and bundled; app users do not need Docker.
  if [ "$build_console" = 1 ]; then
    ./scripts/build-rocknix-local.sh
    return
  fi
  local binary
  for binary in "${console_binaries[@]}"; do
    if [ ! -f "$binary" ]; then
      console_binaries=()
      echo 'No console binaries in build/rocknix: building without them; deploy to console will be disabled.'
      return
    fi
  done
  echo 'Reusing existing console binaries from build/rocknix.'
}

assemble_bundle() {
  local template="$output/workspace-template-stage"
  local resources="$app/Contents/Resources"
  mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
  rm -rf "$template" "$app/Contents/Resources/Workspace" "$app/Contents/Resources/Scripts" "$app/Contents/Frameworks"
  mkdir -p "$template" "$app/Contents/Resources/bin" "$app/Contents/Frameworks" "$app/Contents/Resources/Artwork"
  mkdir -p "$app/Contents/Resources/console"
  mkdir -p "$app/Contents/Resources/Localization"
  cp command-center/localization/en.json "$app/Contents/Resources/Localization/en.json"
  rm -f "$app/Contents/Resources/console/"*
  if [ "${#console_binaries[@]}" -gt 0 ]; then cp "${console_binaries[@]}" "$app/Contents/Resources/console/"; fi
  rm -f "$app/Contents/Resources/Artwork/"*.svg
  cp command-center/artwork/*.svg "$app/Contents/Resources/Artwork/"
  while IFS= read -r -d '' file; do
    [ -f "$file" ] || continue
    mkdir -p "$template/$(dirname "$file")"
    cp -p "$file" "$template/$file"
  done < <(git ls-files -z -- CMakeLists.txt profile workshop scripts src third_party tools tests)
  mkdir -p "$template/src/cli" "$template/src/preview" "$template/tests/fixtures"
  cp tests/fixtures/memory-catalog.md "$template/tests/fixtures/memory-catalog.md"
  cp src/cli/*.cpp src/cli/*.hpp "$template/src/cli/"
  cp src/preview/*.cpp src/preview/*.hpp "$template/src/preview/"
  cp scripts/internal/settings.py "$template/scripts/internal/settings.py"
  cp tests/test_shared_settings.py "$template/tests/test_shared_settings.py"
  cp tests/cli_console_launcher_tests.cpp tests/cli_console_transfer_tests.cpp tests/cli_console_prepare_tests.cpp tests/cli_console_install_tests.cpp tests/cli_console_rom_tests.cpp tests/cli_test_keys_tests.cpp tests/cli_console_check_tests.cpp tests/workshop_reload_tests.cpp tests/cli_placeholders_tests.cpp tests/cli_memory_import_tests.cpp tests/cli_references_tests.cpp tests/cli_format_tests.cpp tests/cli_settings_tests.cpp tests/cli_memory_catalog_tests.cpp tests/cli_validation_tests.cpp tests/layout_preview_tests.cpp tests/cli_scaffold_tests.cpp tests/cli_sessions_tests.cpp tests/cli_capture_mac_tests.cpp tests/cli_capture_console_tests.cpp tests/cli_session_mac_tests.cpp tests/cli_sha1_tests.cpp tests/cli_rom_tests.cpp tests/test_cli_validation_parity.py "$template/tests/"
  swiftc -O command-center/macos/BuildTools/BuildChecks.swift -o "$output/build-checks"
  "$output/build-checks" template "$template" "$app/Contents/Resources/WorkspaceContentID.txt"
  rm -f "$resources/workspace-template.zip"
  /usr/bin/ditto -c -k "$template" "$resources/workspace-template.zip"
  rm -rf "$template"
  mkdir -p "$resources/Scripts/internal"
  cp scripts/workshop.sh scripts/run-game-macos.sh scripts/screenshot-retroarch-and-canvas-macos.sh scripts/screenshot-rgdsplus.sh "$resources/Scripts/"
  cp scripts/internal/settings.py "$resources/Scripts/internal/"
  local executable binary library name
  for executable in retro-canvas retro-canvas-cli; do
    binary="$app/Contents/Resources/bin/$executable"
    cp "$native_build/$executable" "$binary"
    while IFS= read -r library; do
      name="$(basename "$library")"
      cp -L "$library" "$app/Contents/Frameworks/$name"
      chmod u+w "$app/Contents/Frameworks/$name"
      install_name_tool -id "@executable_path/../../Frameworks/$name" "$app/Contents/Frameworks/$name"
      install_name_tool -change "$library" "@executable_path/../../Frameworks/$name" "$binary"
      codesign "${sign_args[@]}" "$app/Contents/Frameworks/$name"
    done < <(otool -L "$binary" | awk 'NR > 1 && $1 ~ /^\/opt\/homebrew\/|^\/usr\/local\// {print $1}')
    codesign "${sign_args[@]}" "$binary"
  done
  bundle_sdl3_for_sdl2_compat
  swiftc -O -target "arm64-apple-macosx$minimum_macos" scripts/internal/screenshot-logical-size.swift -o "$app/Contents/Resources/bin/screenshot-logical-size"
  codesign "${sign_args[@]}" "$app/Contents/Resources/bin/screenshot-logical-size"
}

# Homebrew's SDL2 may be sdl2-compat, which dlopens libSDL3.dylib from its own directory at load time.
# otool cannot see that dependency, so bundle SDL3 explicitly or every bundled tool aborts on launch.
bundle_sdl3_for_sdl2_compat() {
  local sdl2="$app/Contents/Frameworks/libSDL2-2.0.0.dylib" sdl3="$app/Contents/Frameworks/libSDL3.dylib"
  [ -f "$sdl2" ] && strings "$sdl2" | grep -qx '@loader_path/libSDL3.dylib' || return 0
  local source=/opt/homebrew/opt/sdl3/lib/libSDL3.0.dylib
  [ -f "$source" ] || { echo "SDL2 is sdl2-compat but SDL3 was not found at $source (brew install sdl3)." >&2; exit 1; }
  cp -L "$source" "$sdl3"
  chmod u+w "$sdl3"
  install_name_tool -id "@executable_path/../../Frameworks/libSDL3.dylib" "$sdl3"
  codesign "${sign_args[@]}" "$sdl3"
}

compile_app() {
  swiftc -O -parse-as-library -target "arm64-apple-macosx$minimum_macos" "${app_sources[@]}" -o "$app/Contents/MacOS/Retro Canvas Command Center"
}

# $1 is the CLI the tests run: the bundled one for app builds, the native one for --tests-only.
run_swift_tests() {
  local cli="$1" test
  mkdir -p "$output"
  swiftc "$sources/Localization.swift" "$sources/Settings/AppSettings.swift" "$sources/Workspace/WorkspaceManager.swift" command-center/macos/tests/WorkspaceManagerTests.swift -o "$output/workspace-tests"
  "$output/workspace-tests"
  swiftc -parse-as-library "$sources/Localization.swift" "$sources/Settings/AppSettings.swift" command-center/macos/tests/AppSettingsTests.swift -o "$output/app-settings-tests"
  "$output/app-settings-tests" "$cli"
  swiftc "$sources/Localization.swift" "$sources/Sessions/SessionManagement.swift" command-center/macos/tests/SessionManagementTests.swift -o "$output/session-management-tests"
  RETRO_TEST_CLI="$native_build/retro-canvas-cli" "$output/session-management-tests"
  swiftc "$sources/Localization.swift" command-center/macos/tests/LocalizationTests.swift -o "$output/localization-tests"
  "$output/localization-tests"
  swiftc -parse-as-library "$sources/Localization.swift" "${workshop_sources[@]}" command-center/macos/tests/Workshop/LayoutPreviewTests.swift -o "$output/layout-preview-tests"
  "$output/layout-preview-tests" "$native_build/retro-canvas-cli" "$PWD"
  swiftc -parse-as-library "$sources/Localization.swift" "${workshop_sources[@]}" command-center/macos/tests/Workshop/LayoutDraftTests.swift -o "$output/layout-draft-tests"
  "$output/layout-draft-tests" "$PWD"
  swiftc -parse-as-library "$sources/Localization.swift" "${workshop_sources[@]}" command-center/macos/tests/Workshop/WorkshopEditorModelTests.swift -o "$output/workshop-editor-tests"
  "$output/workshop-editor-tests" "$native_build/retro-canvas-cli" "$PWD"
  swiftc -D COMMAND_CENTER_TESTING -parse-as-library "${app_sources[@]}" command-center/macos/tests/GameTestPreferencesTests.swift -o "$output/game-preferences-tests"
  "$output/game-preferences-tests" "$cli"
  swiftc -parse-as-library "$sources/Localization.swift" "$sources/Settings/AppSettings.swift" "$sources/GameSession/ROMValidation.swift" command-center/macos/tests/ROMValidationTests.swift -o "$output/rom-validation-tests"
  "$output/rom-validation-tests" "$cli"
  for test in RuntimeChecksTests ConcurrentCaptureTests GameCatalogTests SettingsActionsTests SessionStateTests; do
    swiftc -D COMMAND_CENTER_TESTING -parse-as-library "${app_sources[@]}" "command-center/macos/tests/$test.swift" -o "$output/$test"
    "$output/$test" "$cli"
  done
}

finish_bundle() {
  swift command-center/macos/icon.swift "$output/CommandCenter.iconset"
  iconutil -c icns "$output/CommandCenter.iconset" -o "$app/Contents/Resources/CommandCenter.icns"
  cat > "$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Retro Canvas Command Center</string>
<key>CFBundleIdentifier</key><string>org.retrocanvas.commandcenter</string>
<key>CFBundleName</key><string>Retro Canvas Command Center</string>
<key>CFBundleDisplayName</key><string>Retro Canvas Command Center</string>
<key>CFBundleIconFile</key><string>CommandCenter</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.2.0</string>
<key>CFBundleVersion</key><string>2</string>
<key>LSMinimumSystemVersion</key><string>$minimum_macos</string>
<key>NSHighResolutionCapable</key><true/>
<key>NSRequiresAquaSystemAppearance</key><false/>
</dict></plist>
PLIST
  codesign "${sign_args[@]}" "$app"
  "$output/build-checks" bundle "$app"
  if [ "$run_tests" = 1 ]; then
    swiftc -parse-as-library command-center/macos/tests/BuildChecksTests.swift -o "$output/build-checks-tests"
    "$output/build-checks-tests" "$output/build-checks" "$app"
  fi
}

build_installer() {
  local requirements="$output/installer-requirements.plist"
  cat > "$requirements" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>os</key><array><string>$minimum_macos</string></array>
<key>arch</key><array><string>arm64</string></array>
</dict></plist>
PLIST
  local product_args=(--product "$requirements" --component "$app" /Applications --identifier org.retrocanvas.commandcenter --version 0.2.0)
  if [ -n "$installer_identity" ]; then product_args+=(--sign "$installer_identity" --timestamp); fi
  productbuild "${product_args[@]}" "$output/Retro Canvas Command Center.pkg"
  "$output/build-checks" package "$output/Retro Canvas Command Center.pkg"
}

build_native
if [ "$build_app" = 0 ]; then
  run_swift_tests "$native_build/retro-canvas-cli"
  echo 'Tests passed (no app or installer built).'
  exit 0
fi
build_console_binaries
assemble_bundle
compile_app
if [ "$run_tests" = 1 ]; then run_swift_tests "$app/Contents/Resources/bin/retro-canvas-cli"; fi
finish_bundle
if [ "$build_package" = 0 ]; then
  printf '\nApp: %s (no installer built)\n' "$app"
  exit 0
fi
build_installer
if [ "$app_identity" = - ]; then
  echo 'Local build only: app is ad-hoc signed; installer is unsigned and not notarized.'
else
  echo 'Signed build: submit the installer to Apple for notarization before distribution.'
fi
printf '\nApp: %s\nInstaller: %s\n' "$app" "$output/Retro Canvas Command Center.pkg"
