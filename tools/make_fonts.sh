#!/usr/bin/env bash
# Rebuild the screen fonts in ui/fonts from Barlow Semi Condensed.
#
# Needs Node.js. Put the SemiBold and Bold TTF files from
# https://github.com/jpt/barlow (or Google Fonts) in a folder and pass it:
#
#   tools/make_fonts.sh ~/fonts/barlow
#
# Sizes: 22 and 28 (SemiBold) for labels, 38 and 54 (Bold) for values, and a
# digits-only 350 px Bold for the spindle speed (245 px tall on the panel,
# about 1.45 in).
set -euo pipefail
src=${1:?folder holding BarlowSemiCondensed-SemiBold.ttf and BarlowSemiCondensed-Bold.ttf}
cd "$(dirname "$0")/.."
out=ui/fonts

# Printable ASCII plus: degree, plus-minus, middle dot, multiply, diameter,
# en and em dash, bullet, ellipsis, minus.
text="-r 0x20-0x7E -r 0xB0 -r 0xB1 -r 0xB7 -r 0xD7 -r 0xD8 -r 0x2013 -r 0x2014 -r 0x2022 -r 0x2026 -r 0x2212"

make() { # size, weight file, extra args...
    local size=$1 ttf=$2 name=$3
    shift 3
    # shellcheck disable=SC2086
    npx --yes lv_font_conv@1.5.3 --font "$src/$ttf" --size "$size" --bpp 4 --format lvgl \
        --no-compress "$@" --lv-include lvgl.h --lv-font-name "$name" -o "$out/$name.c"
}

# shellcheck disable=SC2086
make 22 BarlowSemiCondensed-SemiBold.ttf dc_font_22 $text
# shellcheck disable=SC2086
make 28 BarlowSemiCondensed-SemiBold.ttf dc_font_28 $text
# shellcheck disable=SC2086
make 38 BarlowSemiCondensed-Bold.ttf dc_font_38 $text
# shellcheck disable=SC2086
make 54 BarlowSemiCondensed-Bold.ttf dc_font_54 $text
make 110 BarlowSemiCondensed-Bold.ttf dc_font_110 --symbols "0123456789.ABCDE-"
make 350 BarlowSemiCondensed-Bold.ttf dc_font_digits -r 0x30-0x39
echo "Fonts written to $out"
