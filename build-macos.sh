#!/usr/bin/env bash
# Build FAT//SAT (JUCE edition) for macOS -- universal VST3 (x86_64 + arm64),
# minimum macOS 10.13 (High Sierra) for the Intel slice.
# Run from anywhere: scripts/build-macos.sh
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"

if [ ! -f "$root/third_party/juce/CMakeLists.txt" ]; then
    "$root/scripts/setup-juce.sh" 2>/dev/null || git clone --depth 1 --branch 9.0.7 \
        https://github.com/juce-framework/JUCE.git "$root/third_party/juce"
fi

cmake -S "$root" -B "$root/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="x86_64;arm64" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=10.13

cmake --build "$root/build" --config Release --target FatSat_VST3 FatSat_AU -j"$(sysctl -n hw.ncpu)"

vst3="$root/build/FatSat_artefacts/Release/VST3/FatSat.vst3"
codesign --force --deep -s - "$vst3" 2>/dev/null || true

echo ""
echo "Built: $vst3"
echo "Install VST3: ~/Library/Audio/Plug-Ins/VST3/"
echo "Install AU (Logic): ~/Library/Audio/Plug-Ins/Components/"
echo "x86_64 slice: macOS 10.13+ (High Sierra) -- arm64 slice: macOS 11+"
