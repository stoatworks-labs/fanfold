#!/usr/bin/env bash
#
# Render the looks in docs/looks/ with the harness: the real plugin, offline.
# The --set lines here are the ones the README lists.
#
#     tools/looks.sh [BUILD_DIR]
#
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FFTEST="${1:-$REPO/build}/fftest"
OUT="$REPO/docs/looks"
mkdir -p "$OUT"

look() {
	local name="$1" size="$2"
	shift 2
	local args=()
	local setting
	for setting in "$@"; do
		case "$setting" in
			--*) args+=( "$setting" ) ;;
			*)   args+=( --set "$setting" ) ;;
		esac
	done
	"$FFTEST" --size "$size" --frames 3 --out "$OUT/$name.png" "${args[@]+"${args[@]}"}" >/dev/null
	printf '   %-28s %s\n' "$name.png" "$size"
}

# SW Fanfold, the source.
look defaults                1920x1080
look plum-spiral             1080x1920 "Layout=Spiral" "Arms=4" "Bands=0.35" "Profile=Concertina" "Depth=0.25" "Palette=Plum"
look steel-terraces          1920x1080 "Layout=Rings" "Profile=Terrace" "Bands=0.3" "Bevel=0.5" "Warp=0.15" "Palette=Steel"
look teal-waves              1080x1920 "Layout=Waves" "Angle=0.25" "Bands=0.25" "Amplitude=0.25" "Wavelength=0.5" "Depth=0.4" "Warp=0" "Azimuth=0.75" "Palette=Teal"
look lime-concertina         1920x1080 "Layout=Lines" "Profile=Concertina" "Angle=0.1" "Bands=0.4" "Warp=0.4" "Alternate=1" "Palette=Lime"
look lime-rings              1080x1920 "Layout=Rings" "Bands=0.3" "Warp=0.3" "Warp Scale=0.8" "Alternate=1" "Palette=Lime"
look gold-woven-frame        1080x1920 "Layout=Polygon" "Sides=4" "Profile=Concertina" "Bands=0.45" "Depth=0.2" "Warp=0" "Alternate=1" "Palette=Gold"
look mono-turbine            1920x1080 "Layout=Blades" "Blades=16" "Curve=0.85" "Profile=Concertina" "Depth=0.3" "Warp=0" "Centre X=0.3" "Centre Y=0.35" "Palette=Mono"
look ember-folds             1920x1080 "Layout=Lines" "Profile=Curl" "Angle=0.6" "Bands=0.2" "Depth=0.35" "Warp=0.5" "Warp Scale=0.9"

# SW Fanfold Over, on the harness's synthetic portrait (made in code, see
# portrait() in tools/fftest/main.cpp). Mix 0 is the portrait itself.
look over-input              1920x1080 --over "Mix=0"
look over-defaults           1920x1080 --over
look over-print-rings        1920x1080 --over "Palette=Print" "Layout=Rings" "Layout Mix=0.4"
look over-steel-terraces     1080x1920 --over "Profile=Terrace" "Bands=0.75" "Smooth=0.3" "Palette=Steel"
look over-plum-blades        1920x1080 --over "Layout=Blades" "Layout Mix=0.5" "Profile=Concertina" "Palette=Plum"
look over-input-portrait     1080x1920 --over "Mix=0"
