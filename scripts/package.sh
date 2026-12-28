#!/usr/bin/env bash
# Builds a Linux release of Lumen: Release build, tests, tar.gz in dist/.
#
#   scripts/package.sh [--skip-tests]
#
# Needs the JUCE build dependencies (see "Build (Linux)" in README.md).
set -euo pipefail

cd "$(dirname "$0")/.."

version=$(sed -nE 's/^project\(Lumen VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
arch=$(uname -m)
echo "Packaging Lumen $version for linux-$arch"

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel

if [[ "${1:-}" != "--skip-tests" ]]; then
    test_bin=build/LumenRenderTest_artefacts/Release/LumenRenderTest
    # The tests open the editor off screen, which still needs an X display.
    if [[ -z "${DISPLAY:-}" ]] && command -v xvfb-run >/dev/null; then
        xvfb-run -a "$test_bin" > build/render-test.log || { grep -E 'FAIL' build/render-test.log; echo "Tests failed - not packaging"; exit 1; }
    else
        "$test_bin" > build/render-test.log || { grep -E 'FAIL' build/render-test.log; echo "Tests failed - not packaging"; exit 1; }
    fi
    grep -E 'ALL PASSED' build/render-test.log
fi

release=build/Lumen_artefacts/Release
name="Lumen-$version-linux-$arch"
stage="dist/$name"
rm -rf "$stage"
mkdir -p "$stage"

cp -r "$release/VST3/Lumen.vst3" "$stage/Lumen.vst3"
cp "$release/Standalone/Lumen" "$stage/Lumen"
cp README.md LICENSE "$stage/"

cat > "$stage/INSTALL.txt" <<EOF
Lumen $version (beta) - hybrid wavetable / additive / resynthesis synthesizer
=============================================================================

Install:
  1. Copy the folder  Lumen.vst3  to  ~/.vst3/   (create it if it does not exist)
       mkdir -p ~/.vst3 && cp -r Lumen.vst3 ~/.vst3/
  2. Rescan plug-ins in your DAW (Reaper, Bitwig, Ardour, ...).
  ./Lumen is a standalone version that runs without a DAW (ALSA or JACK).

Built on $(. /etc/os-release 2>/dev/null && echo "${PRETTY_NAME:-Linux}"), $arch. It needs a desktop with X11
(or XWayland), FreeType and Fontconfig, which every common distribution has.

User presets are saved in  ~/.config/Lumen/Presets

Lumen is free software under the GNU GPL v3 (see LICENSE). If you share this
build, you must also make the matching source code available to recipients.
EOF

tar -C dist -czf "dist/$name.tar.gz" "$name"
echo "Created dist/$name.tar.gz"
