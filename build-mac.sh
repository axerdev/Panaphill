#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' "-DJUCE_DIR=${JUCE_DIR:-}"
cmake --build build-mac --config Release --target Panaphill_AU Panaphill_VST3 Panaphill_Standalone EngineTest
ctest --test-dir build-mac -C Release --output-on-failure
root=build-mac/Panaphill_artefacts/Release
out=$(mktemp -d "$PWD/build-mac/package.XXXXXX")
for bundle in AU/Panaphill.component VST3/Panaphill.vst3 Standalone/Panaphill.app; do
    target="$out/${bundle##*/}"
    ditto "$root/$bundle" "$target"
    lipo "$target/Contents/MacOS/Panaphill" -verify_arch arm64 x86_64
    codesign --force --sign - --timestamp=none "$target"
    codesign --verify --strict "$target"
done
cp README.md MODEL.md "$out/"
ditto -c -k --sequesterRsrc "$out" build-mac/Panaphill-macOS-Universal.zip
echo "Universal build available in build-mac/Panaphill-macOS-Universal.zip"
# An isolated runner has no existing copy of the component. Never install
# over a musician's local AU during an ordinary source build.
if [[ "${GITHUB_ACTIONS:-}" == true ]]; then
    components="$HOME/Library/Audio/Plug-Ins/Components"
    mkdir -p "$components"
    ditto "$out/Panaphill.component" "$components/Panaphill.component"
    for attempt in 1 2 3; do
        if auval -v aumu Ph62 Pnph; then exit 0; fi
        sleep 4
    done
    exit 1
fi
