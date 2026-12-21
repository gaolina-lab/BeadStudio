#!/bin/bash
# macOS runner only. QT_PREFIX must contain a Universal 2 Qt 6 installation.
# QT_PREFIX=... bash packaging/mac-package.sh [output-directory]
# Explicit release only: set APPLE_SIGN_ID, APPLE_INSTALLER_SIGN_ID, NOTARY_PROFILE (Keychain profile)
# and BUNDLE_ID, then add --notarize *before* the optional output directory.
set -euo pipefail
trap 'echo "Packaging failed on line $LINENO" >&2' ERR
[[ $(uname -s) == Darwin ]] || { echo "Requires macOS" >&2; exit 1; }
: "${QT_PREFIX:?Set QT_PREFIX to the Qt macos directory}"
sign=(-s - --timestamp=none)
publish=0
if [[ ${1:-} == --notarize ]]; then
    shift
    : "${APPLE_SIGN_ID:?Set APPLE_SIGN_ID to the Developer ID Application identity}"
    : "${APPLE_INSTALLER_SIGN_ID:?Set the Developer ID Installer identity}"
    : "${BUNDLE_ID:?Set the public application identifier}"
    : "${NOTARY_PROFILE:?Set NOTARY_PROFILE to a saved Keychain profile name}"
    [[ "$BUNDLE_ID" != org.beadstudio.local ]] || exit 2
    sign=(-s "$APPLE_SIGN_ID" --timestamp --options runtime)
    publish=1
fi
root=$(cd "$(dirname "$0")/.." && pwd -P)
mkdir -p "${1:-$root/dist-mac}"
out=$(cd "${1:-$root/dist-mac}" && pwd -P)
build="$out/build"
stage=$(mktemp -d "$out/BeadStage.XXXXXXXX")
app="$stage/赛博拼豆.app"
deploy="$QT_PREFIX/bin/macdeployqt"
[[ -x "$deploy" ]] || { echo "macdeployqt not found" >&2; exit 1; }

cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_OSX_DEPLOYMENT_TARGET=14.4 \
    '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DBUILD_TESTING=ON
cmake --build "$build" --config Release --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
tests=0
ctest --test-dir "$build" -C Release --output-on-failure --parallel 2 || tests=$?
if (( publish && tests )); then exit "$tests"; fi
cmake --install "$build" --config Release --prefix "$stage"
plist="$app/Contents/Info.plist"
plutil -lint "$plist"
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$plist")
[[ $version =~ ^[0-9]+(\.[0-9]+){1,2}$ ]]
if (( publish )); then
    plutil -replace CFBundleIdentifier -string "$BUNDLE_ID" "$plist"
fi
dmg="$out/赛博拼豆-Mac-通用版.dmg"
pkg="$out/赛博拼豆-Mac-一键安装.pkg"
"$deploy" "$app" -always-overwrite -no-codesign
[[ -f "$app/Contents/Resources/flower.icns" ]]
[[ -f "$app/Contents/PlugIns/platforms/libqcocoa.dylib" ]]
[[ -f "$app/Contents/PlugIns/imageformats/libqjpeg.dylib" ]]
binary="$app/Contents/MacOS/赛博拼豆"
[[ -x "$binary" ]]
mkdir -p "$app/Contents/Resources/许可"
cp "$root/packaging/mac-notice.txt" "$app/Contents/Resources/许可/第三方说明.txt"
cp "$root/packaging/qt-licenses/"*.txt "$app/Contents/Resources/许可/"

# Check each embedded native dependency, then sign code from the inside out.
# Don't use --deep to sign or a release identity to re-sign third-party code
# outside this staged .app.
while IFS= read -r -d '' item; do
    if [[ -d "$item" ]]; then
        case "$item" in
            *.framework|*.xpc|*.app|*.bundle)
                [[ "$item" == "$app" ]] || codesign --force "${sign[@]}" "$item" ;;
        esac
    elif [[ $(file -b "$item") == *Mach-O* ]]; then
        lipo "$item" -verify_arch arm64 x86_64
        dependencies=$(otool -L "$item")
        if printf '%s\n' "$dependencies" | awk '
            /^[[:space:]]+\// && $1 !~ "^/System/Library/" && $1 !~ "^/usr/lib/" {bad=1}
            END {exit !bad}'; then
            echo "Unexpected development dependency in $item" >&2
            printf '%s\n' "$dependencies" >&2
            exit 1
        fi
        [[ "$item" == "$binary" ]] || codesign --force "${sign[@]}" "$item"
    fi
done < <(find "$app" -depth \( -type f -o -type d \) -print0)
codesign --force "${sign[@]}" "$app"
codesign --verify --deep --strict --verbose=2 "$app"
otool -L "$binary"
otool -l "$binary" | grep -F 'path @executable_path/../Frameworks'
lipo -archs "$binary"

notarize() {
    xcrun notarytool submit "$1" --keychain-profile "$NOTARY_PROFILE" --wait | tee "$2"
    grep -q 'status: Accepted' "$2"
    xcrun stapler staple "$3"
    xcrun stapler validate "$3"
}
if (( publish )); then
    archive="$out/BeadStudio-$version-notary.zip"
    ditto -c -k --keepParent "$app" "$archive"
    notarize "$archive" "$out/app-notary.log" "$app"
fi
# Prevent Installer from locating another copy in a build folder, on a
# mounted volume or in Downloads and applying the update there.
parts=$(mktemp -d "$out/Components.XXXXXXXX")
pkgbuild --analyze --root "$stage" "$parts/components.plist"
python3 - "$parts/components.plist" <<'PY'
import plistlib, sys
path = sys.argv[1]
with open(path, 'rb') as f:
    bundles = plistlib.load(f)
assert any(item.get("RootRelativeBundlePath") == "赛博拼豆.app" for item in bundles)
def set_locations(items):
    for item in items:
        item["BundleIsRelocatable"] = False
        set_locations(item.get("ChildBundles", []))
set_locations(bundles)
with open(path, 'wb') as f:
    plistlib.dump(bundles, f)
PY
identifier=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$plist")
[[ "$identifier" =~ ^[A-Za-z0-9.-]+$ ]]
pkgbuild --root "$stage" --install-location /Applications \
    --component-plist "$parts/components.plist" --identifier "$identifier" \
    --version "$version" --ownership recommended "$parts/studio.pkg"
cat > "$parts/Distribution" <<XML
<?xml version="1.0" encoding="UTF-8"?>
<installer-gui-script minSpecVersion="2">
  <title>赛博拼豆</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_localSystem="true" enable_currentUserHome="false" enable_anywhere="false"/>
  <volume-check><allowed-os-versions><os-version min="14.4"/></allowed-os-versions></volume-check>
  <choices-outline><line choice="studio"/></choices-outline>
  <choice id="studio" title="赛博拼豆" visible="false" start_selected="true"><pkg-ref id="$identifier"/></choice>
  <pkg-ref id="$identifier" version="$version" onConclusion="none">studio.pkg</pkg-ref>
</installer-gui-script>
XML
package=(--distribution "$parts/Distribution" --package-path "$parts")
if (( publish )); then
    productbuild --sign "$APPLE_INSTALLER_SIGN_ID" --timestamp "${package[@]}" "$pkg"
    notarize "$pkg" "$out/pkg-notary.log" "$pkg"
    pkgutil --check-signature "$pkg"
else
    productbuild "${package[@]}" "$pkg"
    echo "Internal ad-hoc signed build only. Not notarized."
fi
verify=$(mktemp -d "$out/PackageCheck.XXXXXXXX")
pkgutil --expand-full "$pkg" "$verify/contents"
installed=$(find "$verify/contents" -type d -name '赛博拼豆.app' -print)
[[ -n "$installed" ]]
codesign --verify --deep --strict --verbose=2 "$installed"
deployed="$installed/Contents/MacOS/赛博拼豆"
cmp "$binary" "$deployed"
lipo "$deployed" -verify_arch arm64 x86_64
env -u QT_PLUGIN_PATH -u QTDIR -u DYLD_FRAMEWORK_PATH -u DYLD_LIBRARY_PATH "$deployed" --native-test
if (( tests )); then exit "$tests"; fi
shasum -a 256 "$pkg" | tee "$pkg.sha256"

if [[ ${MAKE_DMG:-1} == 1 ]]; then
    ln -s /Applications "$stage/Applications"
    hdiutil create -volname '赛博拼豆' -srcfolder "$stage" -fs HFS+ -format UDZO -ov "$dmg"
    if (( publish )); then
        codesign --force --timestamp -s "$APPLE_SIGN_ID" "$dmg"
        notarize "$dmg" "$out/dmg-notary.log" "$dmg"
    fi
    hdiutil verify "$dmg"
    shasum -a 256 "$dmg" | tee "$dmg.sha256"
fi
