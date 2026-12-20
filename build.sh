#!/usr/bin/env bash
set -euo pipefail
base="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
qmk_root="${1:-$HOME/qmk_firmware}"
src="$base/keyboards/handwired/omnispace"
if [[ ! -f "$src/keyboard.json" && -f "$base/keyboards/omnispace/keyboard.json" ]]; then
    src="$base/keyboards/omnispace"
fi
dst="$qmk_root/keyboards/handwired/omnispace"
command -v qmk >/dev/null || { echo "QMK CLI fehlt. In QMK MSYS starten."; exit 1; }
[[ -d "$qmk_root/quantum" ]] || { echo "QMK-Ordner nicht gefunden: $qmk_root"; exit 1; }
if [[ -e "$dst" ]]; then
    diff -qr "$src" "$dst" || { echo "Ziel existiert und unterscheidet sich. Erst sichern/umbenennen."; exit 1; }
else
    mkdir -p "$(dirname "$dst")"
    cp -R "$src" "$dst"
fi
cd "$qmk_root"
qmk compile -kb handwired/omnispace -km default
uf2="$qmk_root/handwired_omnispace_default.uf2"
[[ -f "$uf2" ]] || { echo "UF2 nicht am erwarteten Pfad. QMK-Ausgabe prüfen."; exit 1; }
mkdir -p "$base/firmware"
cp "$uf2" "$base/firmware/OmniSpace.uf2"
echo "UF2 erzeugt: $base/firmware/OmniSpace.uf2"
