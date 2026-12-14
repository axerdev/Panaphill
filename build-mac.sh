#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=10.14 '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' "-DJUCE_DIR=${JUCE_DIR:-}"
cmake --build build-mac --config Release --target Panaphill_AU Panaphill_VST3 Panaphill_Standalone EngineTest
ctest --test-dir build-mac -C Release --output-on-failure
root=build-mac/Panaphill_artefacts/Release
out=$(mktemp -d "$PWD/build-mac/package.XXXXXX")
for bundle in AU/Panaphill.component VST3/Panaphill.vst3 Standalone/Panaphill.app; do
    target="$out/${bundle##*/}"
    ditto "$root/$bundle" "$target"
    lipo "$target/Contents/MacOS/Panaphill" -verify_arch arm64 x86_64
    # Intel must still open on Mojave. Apple Silicon has a minimum of 11.0.
    binary="$target/Contents/MacOS/Panaphill"
    intel_min=$(otool -arch x86_64 -l "$binary" | awk '/cmd LC_VERSION_MIN_MACOSX/ {old=1} old && $1=="version" {print $2; old=0} $1=="minos" {print $2}')
    echo "$bundle Intel deployment target: $intel_min"
    case "$intel_min" in 10.14|10.14.0) ;; *) exit 1 ;; esac
    codesign --force --sign - --timestamp=none "$target"
    codesign --verify --strict "$target"
done
cp README.md GUIDE.md MODEL.md Advanced.png Roboto-LICENSE.txt Panaphill.png "$out/"
ditto -c -k --sequesterRsrc "$out" build-mac/Panaphill-macOS-Universal.zip
echo "Universal build available in build-mac/Panaphill-macOS-Universal.zip"
# An isolated runner has no existing copy of the component. Never install
# over a musician's local AU during an ordinary source build.
if [[ "${GITHUB_ACTIONS:-}" == true ]]; then
    components="$HOME/Library/Audio/Plug-Ins/Components"
    mkdir -p "$components"
    ditto "$out/Panaphill.component" "$components/Panaphill.component"
    for cpu in arm64 x86_64; do
        echo "Testing Panaphill AU ($cpu)"
        ok=false
        for attempt in 1 2 3 4 5; do
            if /usr/bin/arch -"$cpu" /usr/bin/auval -v aumu Ph62 Pnph; then
                ok=true
                break
            fi
            sleep 4
        done
        [[ "$ok" == true ]] || exit 1
    done
fi

# Stage only the signed bundles. Never copy into the local system during packaging.
stage=$(mktemp -d "$PWD/build-mac/installer.XXXXXX")
plugins="$stage/Library/Audio/Plug-Ins"
mkdir -p "$stage/Applications" "$plugins/Components" "$plugins/VST3" "$stage/Library/Application Support/Panaphill"
ditto "$out/Panaphill.app" "$stage/Applications/Panaphill.app"
ditto "$out/Panaphill.component" "$plugins/Components/Panaphill.component"
ditto "$out/Panaphill.vst3" "$plugins/VST3/Panaphill.vst3"
cp Roboto-LICENSE.txt "$stage/Library/Application Support/Panaphill/"
pkg=build-mac/Panaphill-1.0.0-macOS-Universal.pkg
pkgbuild --root "$stage" --install-location / --identifier audio.panaphill.installer --version 1.0.0 "$pkg"
pkgutil --payload-files "$pkg" > build-mac/contents.txt
for ext in app component vst3; do
    grep -F "Panaphill.$ext/Contents/MacOS/Panaphill" build-mac/contents.txt
done
