#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
minimum_macos=27.2
app_identity=-
installer_identity=
while [ "$#" -gt 0 ]; do
  case "$1" in
    --application-identity) [ "$#" -ge 2 ] || { echo 'Missing application signing identity' >&2; exit 2; }; app_identity="$2"; shift 2;;
    --installer-identity) [ "$#" -ge 2 ] || { echo 'Missing installer signing identity' >&2; exit 2; }; installer_identity="$2"; shift 2;;
    -h|--help) echo 'Usage: build.sh [--application-identity ID --installer-identity ID]'; exit 0;;
    *) echo "Unknown option: $1" >&2; exit 2;;
  esac
done
if { [ "$app_identity" = - ] && [ -n "$installer_identity" ]; } || { [ "$app_identity" != - ] && [ -z "$installer_identity" ]; }; then
  echo 'Provide both Developer ID Application and Developer ID Installer identities, or neither for a local build.' >&2; exit 2
fi
[ "$(uname -s)" = Darwin ] && [ "$(uname -m)" = arm64 ] || { echo 'Build on an Apple Silicon Mac.' >&2; exit 1; }
output="$PWD/build/command-center"
app="$output/Retro Canvas Command Center.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
if [ -x /opt/homebrew/bin/cmake ]; then export PATH="/opt/homebrew/bin:$PATH"; fi
native_build="$output/native-arm64-macos-$minimum_macos"
cmake -S . -B "$native_build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET="$minimum_macos" \
  -DSDL2_DIR=/opt/homebrew/opt/sdl2/lib/cmake/SDL2
cmake --build "$native_build" --target retro-canvas -j4
sign_args=(--force --sign "$app_identity")
if [ "$app_identity" != - ]; then sign_args+=(--options runtime --timestamp); fi
template="$app/Contents/Resources/Workspace"
rm -rf "$template" "$app/Contents/Frameworks"
mkdir -p "$template" "$app/Contents/Resources/bin" "$app/Contents/Frameworks" "$app/Contents/Resources/Artwork"
rm -f "$app/Contents/Resources/Artwork/"*.svg
cp command-center/artwork/*.svg "$app/Contents/Resources/Artwork/"
while IFS= read -r -d '' file; do
  mkdir -p "$template/$(dirname "$file")"
  cp -p "$file" "$template/$file"
done < <(git ls-files -z -- CMakeLists.txt profile workshop scripts src third_party tools tests)
cp scripts/internal/settings.py "$template/scripts/internal/settings.py"
cp tests/test_shared_settings.py "$template/tests/test_shared_settings.py"
python3 - "$template/profile/snes/super-metroid/layout.json" <<'PY'
import json, pathlib, sys
path = pathlib.Path(sys.argv[1])
data = json.loads(path.read_text())
# The local border artwork is intentionally excluded from the repository.
data['images'] = [item for item in data.get('images', []) if item.get('image') != 'images/border.png']
path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + '\n')
PY
python3 - "$template" "$app/Contents/Resources/WorkspaceContentID.txt" <<'PYHASH'
import hashlib, pathlib, sys
root = pathlib.Path(sys.argv[1]); digest = hashlib.sha256()
for path in sorted(p for p in root.rglob('*') if p.is_file()):
    digest.update(str(path.relative_to(root)).encode() + b'\0')
    digest.update(hashlib.sha256(path.read_bytes()).digest())
pathlib.Path(sys.argv[2]).write_text(digest.hexdigest() + '\n')
PYHASH
binary="$app/Contents/Resources/bin/retro-canvas"
cp "$native_build/retro-canvas" "$binary"
while IFS= read -r library; do
  name="$(basename "$library")"
  cp -L "$library" "$app/Contents/Frameworks/$name"
  chmod u+w "$app/Contents/Frameworks/$name"
  install_name_tool -id "@executable_path/../../Frameworks/$name" "$app/Contents/Frameworks/$name"
  install_name_tool -change "$library" "@executable_path/../../Frameworks/$name" "$binary"
  codesign "${sign_args[@]}" "$app/Contents/Frameworks/$name"
done < <(otool -L "$binary" | awk 'NR > 1 && $1 ~ /^\/opt\/homebrew\/|^\/usr\/local\// {print $1}')
codesign "${sign_args[@]}" "$binary"
swiftc command-center/macos/Sources/AppSettings.swift command-center/macos/Sources/WorkspaceManager.swift command-center/macos/tests/WorkspaceManagerTests.swift -o "$output/workspace-tests"
"$output/workspace-tests"
swiftc -O -parse-as-library -target "arm64-apple-macosx$minimum_macos" command-center/macos/Sources/RetroCanvasCommandCenter.swift command-center/macos/Sources/GameArtwork.swift command-center/macos/Sources/AppSettings.swift command-center/macos/Sources/WorkspaceManager.swift command-center/macos/Sources/LayoutValidation.swift command-center/macos/Sources/RuntimeChecks.swift command-center/macos/Sources/ROMValidation.swift -o "$app/Contents/MacOS/Retro Canvas Command Center"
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
</dict></plist>
PLIST
codesign "${sign_args[@]}" "$app"
python3 command-center/macos/verify-bundle.py "$app"
requirements="$output/installer-requirements.plist"
cat > "$requirements" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>os</key><array><string>$minimum_macos</string></array>
<key>arch</key><array><string>arm64</string></array>
</dict></plist>
PLIST
product_args=(--product "$requirements" --component "$app" /Applications --identifier org.retrocanvas.commandcenter --version 0.2.0)
if [ -n "$installer_identity" ]; then product_args+=(--sign "$installer_identity" --timestamp); fi
productbuild "${product_args[@]}" "$output/Retro Canvas Command Center.pkg"
python3 command-center/macos/tests/test-package.py "$output/Retro Canvas Command Center.pkg"
if [ "$app_identity" = - ]; then
  echo 'Local build only: app is ad-hoc signed; installer is unsigned and not notarized.'
else
  echo 'Signed build: submit the installer to Apple for notarization before distribution.'
fi
printf '\nApp: %s\nInstaller: %s\n' "$app" "$output/Retro Canvas Command Center.pkg"
