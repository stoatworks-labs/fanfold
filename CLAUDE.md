# fanfold

Folded, shaded paper strips for Resolume Arena/Avenue, as FFGL plugins: a sheet
of paper scored along a band coordinate (lines, rings, curved fan blades,
spirals, waves, polygons), folded to a profile, lit by a disc lamp with
marched shadows. Two registrations from one core:

| display name | id | type | bundle |
| --- | --- | --- | --- |
| `SW Fanfold` | `FN01` | source | `Fanfold.bundle`, `com.stoatworks.ffgl.fanfold` |
| `SW Fanfold Over` | `FN02` | effect | `Fanfold Over.bundle`, `com.stoatworks.ffgl.fanfold.over` |

The Over takes the band coordinate from the clip's smoothed, held luma, so the
scores run along the picture's iso-brightness contours. C++17 + GLSL 4.10,
CMake MODULE → universal `.bundle` (macOS) + Windows `.dll`. MIT.

Read `AGENTS.md` before touching the band coordinate, the shadow march, the
Over's passes or the clock.

## Commands (CMake)
- Configure: `cmake -B build -DCMAKE_BUILD_TYPE=Release` (fast dev build: add `-DCMAKE_OSX_ARCHITECTURES=arm64`)
- Build: `cmake --build build`. `cmake --install build` copies both bundles into
  Resolume's Extra Effects -- don't run it from an agent session.
- Render offline: `./build/fftest --out /tmp/frame.png --set "Layout=Rings" --set "Palette=Steel"`
- The Over, on the harness's synthetic portrait: `./build/fftest --over --out /tmp/over.png`
- List parameters: `./build/fftest --list [--over]`
- Video frames (the fleet's format): `./build/fftest [--over] --pipe [--script cues] < clip.rgba > out.rgba`,
  or `--film N`; raw RGBA, top row first, 60 fps, a transport at `--bpm` (120).
- The looks in `docs/looks/`: `tools/looks.sh`

## Verify
- Everything: `tools/verify.sh` (fresh universal Release build in `build-verify/`,
  every check, the software renderer, the sweep, negatives, mutants, bench).
  `OXBOW=/path/to/oxbow` for the host probe.
- Source: `--offline --flat --lambert --shadow --period --flow --clock --resize --state`
- Over: `--mix0 --ramp --still --hold` (and `--resize`, `--state` cover it too)
- `--negative` (12 wrong models, all must fail), `--bench` (720p/1080p/4K)
- `python3 tools/sweep.py` (both plugins; `--no-context` to check the table)
- `tools/mutate.sh` (13 one-character mutants), `tools/glslc.sh` (6 shaders)
- `FFTEST_RENDERER=software ./build/fftest --flat` runs on Apple's software renderer.

## Notes
- All ranged parameters are 0..1, mapped in `Controls.cpp`; integers
  (Blades, Arms, Sides) are FF_TYPE_INTEGER. Option parameters hold the element
  index: append new elements, never reorder. Resolume saves by NAME: never
  rename a control.
- Every default is assigned before any parameter is declared (the SDK captures
  the default at declaration).
- Shader uniforms are set with raw `glUniform*` through `setInt/setFloat/...`
  in `Fanfold.cpp`. A misspelt uniform is silent: the sweep is what catches it.
- The source and the Over share `kLibrary` + `kSheetFragment`; the Over is the
  same text with `#define FANFOLD_OVER 1`. glslc compiles both.
- Every phase (Flow, Spin, Orbit, Drift) is integrated in double on the CPU
  and wrapped before it reaches a float uniform. Resolume's clock is ~5e8 ms.

## Not done yet
- Never loaded into Resolume. No GitHub repo, no website entry, no release.
- `StoatworksAbout.h` and `ATTRIBUTIONS.md` are provisional hand copies, guide
  link empty (see AGENTS.md).
- Not in 0.1.0: audio input, an OpenFX port, a browser demo, a user guide.

## Diagnostics
`~/Library/Logs/fanfold/fanfold.YYYY-MM-DD.log` (or `$FANFOLD_LOG_DIR`): which
shader failed, and the GL strings.
