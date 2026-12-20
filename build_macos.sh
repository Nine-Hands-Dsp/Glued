#!/bin/bash
# Compilation de Glued (VST3, binaire universel) sous macOS - NINE HANDS | DSP
# Il faut les outils Xcode (xcode-select --install) et CMake (brew install cmake).
set -e
cd "$(dirname "$0")"
command -v cmake >/dev/null || { echo "CMake introuvable : brew install cmake"; exit 1; }
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
B=$(ls -d build/Glued_artefacts/VST3/Glued.vst3 build/Glued_artefacts/Release/VST3/Glued.vst3 2>/dev/null | head -1)
codesign --force --deep --sign - "$B"
mkdir -p ~/Library/Audio/Plug-Ins/VST3
rm -rf ~/Library/Audio/Plug-Ins/VST3/Glued.vst3
cp -R "$B" ~/Library/Audio/Plug-Ins/VST3/
echo "Glued.vst3 installé dans ~/Library/Audio/Plug-Ins/VST3"
