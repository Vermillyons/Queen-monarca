#!/bin/bash
# Removes only what the QUEEN MONARCA installer put on this Mac.
items=("/Library/Audio/Plug-Ins/Components/QUEEN MONARCA.component" "/Library/Audio/Plug-Ins/VST3/QUEEN MONARCA.vst3" "/Applications/QUEEN MONARCA.app")
echo "This removes QUEEN MONARCA from your Mac:"; for i in "${items[@]}"; do [ -e "$i" ] && echo "  $i"; done
if [ "${1:-}" != "--yes" ]; then read -r -p "Type y to continue: " a; [ "$a" = "y" ] || { echo "Nothing was removed."; exit 0; }; fi
echo "macOS may ask for your password."
for i in "${items[@]}"; do if [ -e "$i" ]; then sudo rm -rf "$i"; fi; done
for p in au vst3 app; do sudo pkgutil --forget "com.queenmonarca.pkg.$p" >/dev/null 2>&1; done
left=0; for i in "${items[@]}"; do [ -e "$i" ] && { echo "Could not remove $i"; left=1; }; done
[ $left = 0 ] && echo "Done. QUEEN MONARCA is removed."; exit $left
