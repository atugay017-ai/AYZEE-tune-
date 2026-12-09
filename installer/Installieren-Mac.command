#!/bin/bash
# AYZEE Tune - Installer fuer macOS (Doppelklick)
cd "$(dirname "$0")"
VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3_DIR" "$AU_DIR"
rm -rf "$VST3_DIR/AYZEE Tune.vst3" "$AU_DIR/AYZEE Tune.component"
cp -R "AYZEE Tune.vst3" "$VST3_DIR/"
cp -R "AYZEE Tune.component" "$AU_DIR/"
xattr -dr com.apple.quarantine "$VST3_DIR/AYZEE Tune.vst3" "$AU_DIR/AYZEE Tune.component" 2>/dev/null
xattr -dr com.apple.quarantine "AYZEE Tune.app" 2>/dev/null
killall -9 AudioComponentRegistrar 2>/dev/null
echo ""
echo "Fertig! AYZEE Tune ist installiert:"
echo "  VST3: $VST3_DIR"
echo "  AU:   $AU_DIR"
echo "Starte deine DAW neu und lass sie nach neuen Plugins suchen."
read -n 1 -s -r -p "Taste druecken zum Schliessen..."
