#!/usr/bin/env bash
#
# Mutation testing: change ONE character of the shipped code and require that
# a check fails. A check that still passes against a mutant was not looking
# at the code it claims to cover -- and a harness that compiled its own copy
# of the shaders would pass every GLSL mutant here.
#
# Each mutant is a copy of the tree in a temporary directory (the FFGL SDK is
# symlinked, not copied), built arm64-only, with only the named check run,
# under a time limit: a mutant that hangs the GPU or loops is a failure of the
# mutant run, reported, never a pass.
#
#     tools/mutate.sh
#
set -euo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# A time limit per check. GNU timeout is not on stock macOS; coreutils'
# gtimeout (Homebrew or MacPorts) is, and without either the checks run
# unbounded and say so.
LIMIT=180
TIMEOUT=""
for candidate in timeout gtimeout /opt/homebrew/bin/gtimeout /opt/local/bin/gtimeout; do
	if command -v "$candidate" >/dev/null 2>&1; then
		TIMEOUT="$candidate"
		break
	fi
done
[[ -n "$TIMEOUT" ]] || printf 'no timeout/gtimeout: the mutants run without a time limit\n'

# file | the exact text | its one-character mutant | the check that must fail | what it is
MUTANTS=(
	"source/Shaders.cpp|vec3 n = normalize( vec3( -gh, 1.0 ) );|vec3 n = normalize( vec3( +gh, 1.0 ) );|--lambert|GLSL: the normal tilted the wrong way, - -> +"
	"source/Shaders.cpp|return Ambient + ( 1.0 - Ambient ) * sin( LampElevation );|return Ambient + ( 1.0 + Ambient ) * sin( LampElevation );|--flat|GLSL: flat paper's shade, the normaliser, - -> +"
	"source/Shaders.cpp|return beta < LampElevation ? 1.0 : 0.0;|return beta > LampElevation ? 1.0 : 0.0;|--shadow|GLSL: the hard shadow inverted, < -> >"
	"source/Shaders.cpp|return 1.0 - ( acos( x ) - x * sqrt( 1.0 - x * x ) ) / PI;|return 1.0 - ( acos( x ) + x * sqrt( 1.0 - x * x ) ) / PI;|--shadow|GLSL: the disc lamp's segment area, - -> +"
	"source/Shaders.cpp|float reach  = min( relief / tan( low ), ReachStrips * Lp );|float reach  = min( relief * tan( low ), ReachStrips * Lp );|--shadow|GLSL: the march stops short of the walls, / -> *"
	"source/Shaders.cpp|float k    = BladeCount / TAU;|float k    = BladeCount * TAU;|--period|GLSL: Blades' count per revolution, / -> *"
	"source/Shaders.cpp|b.s = r * Bands + ArmCount * theta / TAU;|b.s = r * Bands + ArmCount * theta * TAU;|--period|GLSL: Spiral's arms per revolution, / -> *"
	"source/Shaders.cpp|texture( Held, at - dx ).a ) / ( HeldTexel.x * aspect() ),|texture( Held, at - dx ).a ) * ( HeldTexel.x * aspect() ),|--ramp|GLSL: the Over's gradient in x, a difference times the step, / -> *"
	"source/Shaders.cpp|vec4 clip = texture( ClipIn, ( pixel / Raster ) * ClipMaxUV );|vec4 clip = texture( ClipIn, ( pixel * Raster ) * ClipMaxUV );|--mix0|GLSL: the clip read at the wrong place, / -> *"
	"source/Shaders.cpp|fragColour = prev + Alpha * ( now - prev );|fragColour = prev - Alpha * ( now - prev );|--hold|GLSL: the one-pole steps away from the clip, + -> -"
	"source/Fanfold.cpp|flowPhase = wrap( flowPhase + dt * flowRate, kPhaseWrap );|flowPhase = wrap( flowPhase - dt * flowRate, kPhaseWrap );|--flow|C++: Flow runs backwards, + -> -"
	"source/Fanfold.cpp|std::cos( e ) * std::sin( a ), std::sin( e )|std::cos( e ) * std::sin( e ), std::sin( e )|--lambert|C++: the lamp's y from the elevation, not the azimuth, a -> e"
	"source/Fanfold.cpp|1.0 - std::exp( -dt / tau );|1.0 - std::exp( -dt * tau );|--hold|C++: Hold a rate, not a time constant, / -> *"
)

caught=0
for entry in "${MUTANTS[@]}"; do
	IFS='|' read -r file original mutant check what <<<"$entry"
	tree="$WORK/tree"
	rm -rf "$tree"
	mkdir -p "$tree/external"
	cp -R "$REPO/source" "$REPO/tools" "$REPO/cmake" "$REPO/CMakeLists.txt" "$tree/"
	ln -s "$REPO/external/ffgl" "$tree/external/ffgl"

	python3 - "$tree/$file" "$original" "$mutant" <<'PY'
import sys, pathlib
path, original, mutant = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3]
text = path.read_text()
if text.count(original) != 1:
    sys.exit(f"mutation target found {text.count(original)} times in {path}: '{original}'")
if sum(a != b for a, b in zip(original, mutant)) != 1 or len(original) != len(mutant):
    sys.exit("a mutant must differ by exactly one character")
path.write_text(text.replace(original, mutant))
PY

	printf '\n== mutant: %s\n' "$what"
	cmake -S "$tree" -B "$tree/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 >/dev/null
	cmake --build "$tree/build" --target fftest -j"$(sysctl -n hw.ncpu)" >/dev/null 2>&1
	status=0
	if [[ -n "$TIMEOUT" ]]; then
		"$TIMEOUT" "$LIMIT" "$tree/build/fftest" "$check" >"$WORK/log" 2>&1 || status=$?
	else
		"$tree/build/fftest" "$check" >"$WORK/log" 2>&1 || status=$?
	fi
	if [[ "$status" -eq 0 ]]; then
		printf '   FAIL  %s still PASSES -- the check does not cover this code\n' "$check"
	elif [[ "$status" -eq 124 ]]; then
		printf '   FAIL  %s ran past %d s against the mutant -- a hang, not a catch\n' "$check" "$LIMIT"
	else
		printf '   ok    %s fails against the mutant:\n' "$check"
		{ grep -E '^  FAIL' "$WORK/log" || true; } | head -2 | cut -c1-160 | sed 's/^/        /'
		caught=$(( caught + 1 ))
	fi
done

printf '\nmutants: %d, caught: %d\n' "${#MUTANTS[@]}" "$caught"
[[ "$caught" -eq "${#MUTANTS[@]}" ]]
