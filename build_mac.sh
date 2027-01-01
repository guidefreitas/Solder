#!/bin/bash
# Builds Solder on a Mac and installs the app, the AU and the VST3 for the current user.
#   bash build_mac.sh               build for this Mac
#   bash build_mac.sh --universal   Apple silicon + Intel
set -euo pipefail
cd "$(dirname "$0")"
[[ "$(uname)" == "Darwin" ]] || { echo "This script is for macOS. On Linux or Windows use CMake directly (see README.md)."; exit 1; }

if ! xcode-select -p >/dev/null 2>&1; then
    echo "Apple's developer tools aren't installed yet. macOS will now offer to install them."
    echo "When that finishes, run this script again."
    xcode-select --install || true
    exit 1
fi
CMAKE="$(command -v cmake || true)"
[[ -z "$CMAKE" && -x /Applications/CMake.app/Contents/bin/cmake ]] && CMAKE=/Applications/CMake.app/Contents/bin/cmake
if [[ -z "$CMAKE" ]]; then
    echo "CMake not found: fetching a private copy into build-mac/tools"
    python3 -m venv build-mac/tools && build-mac/tools/bin/pip -q install cmake
    CMAKE="$PWD/build-mac/tools/bin/cmake"
fi
ARCHS="$(uname -m)"
[[ "${1:-}" == "--universal" ]] && ARCHS="arm64;x86_64"

echo "== Configuring (the first run downloads JUCE)"
"$CMAKE" -S . -B build-mac/out -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$ARCHS" -DSOLDER_CLAUDE_CODE="${SOLDER_CLAUDE_CODE:-ON}"
echo "== Building (a few minutes)"
"$CMAKE" --build build-mac/out --parallel "$(sysctl -n hw.ncpu)"
echo "== Checking the AI page on this Mac (with a pretend model, nothing is sent)"
build-mac/out/solder_ai_tests || { echo "solder_ai_tests ended with exit code $?"; exit 1; }
echo "== Checking the circuit solver on this Mac"
build-mac/out/solder_tests | tail -n 1
build-mac/out/solder_guitar_tests | tail -n 1
echo "== Checking the plugin on this Mac"
build-mac/out/solder_plugin_tests | grep -v "^ok"
echo "== Speed on this Mac (one core, 96 kHz, driven hard)"
for f in presets/0[1-79]*.solder presets/1[01]*.solder pedals/0[1-46-9]*.solder; do build-mac/out/solder_bench "$f" | awk -v n="$(basename "$f" .solder)" '/in 0.50/ { for (i=1;i<=NF;++i) if ($i=="CPU") printf "%-42s %s of one core\n", n, $(i+1) }'; done

APP=build-mac/out/SolderApp_artefacts/Release/Solder.app
AU=build-mac/out/SolderPlugin_artefacts/Release/AU/Solder.component
VST3=build-mac/out/SolderPlugin_artefacts/Release/VST3/Solder.vst3
AUDIR="$HOME/Library/Audio/Plug-Ins/Components"; VSTDIR="$HOME/Library/Audio/Plug-Ins/VST3"; APPDIR="$HOME/Applications"
mkdir -p "$AUDIR" "$VSTDIR" "$APPDIR"
for item in "$AU|$AUDIR" "$VST3|$VSTDIR" "$APP|$APPDIR"; do
    src="${item%%|*}"; dst="${item##*|}"
    codesign --force --deep --sign - "$src" 2>/dev/null        # ad-hoc signature: fine on the Mac that built it
    rm -rf "$dst/$(basename "$src")"; cp -R "$src" "$dst/"
    echo "Installed $dst/$(basename "$src")"
done
VERSION="$(sed -n 's/^project (Solder VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
KIND="$([[ "$ARCHS" == *";"* ]] && echo universal || echo "$ARCHS")"
PKG="build-mac/Solder-$VERSION"; ZIP="build-mac/Solder-$VERSION-mac-$KIND.zip"
rm -rf "$PKG" "$ZIP"; mkdir -p "$PKG"; cp -R "$APP" "$AU" "$VST3" "$PKG/"; cp docs/INSTALL.txt "$PKG/"
ditto -c -k --keepParent "$PKG" "$ZIP"; rm -rf "$PKG"; echo "Packed $ZIP"
killall -9 AudioComponentRegistrar 2>/dev/null || true          # makes macOS notice the new Audio Unit
echo "== Validating the Audio Unit with Apple's auval"
if auval -v aufx Slr1 Sldr > build-mac/auval.log 2>&1; then echo "auval: PASS"; else echo "auval reported a problem. See build-mac/auval.log"; fi
echo "Done. Open ~/Applications/Solder.app, or rescan plugins in your DAW."
