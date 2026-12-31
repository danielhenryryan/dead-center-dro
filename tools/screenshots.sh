#!/usr/bin/env bash
# Draw every screen with the simulator and save the pictures in docs/screens.
# Needs cmake and ninja, plus Python with Pillow (or macOS's sips) to make PNGs.
set -euo pipefail
cd "$(dirname "$0")/.."

cmake -S . -B build-shots -G Ninja -DCMAKE_DISABLE_FIND_PACKAGE_SDL2=ON >/dev/null
cmake --build build-shots >/dev/null
tmp=$(mktemp -d)
./build-shots/sim/dead-center-sim --shots "$tmp"

mkdir -p docs/screens
for bmp in "$tmp"/*.bmp; do
    name=$(basename "$bmp" .bmp)
    out="docs/screens/${name#*-}.png" # drop the running number
    if python3 -c "import PIL" 2>/dev/null; then
        python3 -c "import sys; from PIL import Image; Image.open(sys.argv[1]).save(sys.argv[2], optimize=True)" "$bmp" "$out"
    elif command -v sips >/dev/null 2>&1; then
        sips -s format png "$bmp" --out "$out" >/dev/null
    else
        echo "Install Pillow (pip install pillow) to convert the pictures." >&2
        exit 1
    fi
done
echo "Pictures are in docs/screens"
