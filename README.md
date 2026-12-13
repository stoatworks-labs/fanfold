# fanfold

> **AI-assisted project.** This codebase was created with [Claude](https://claude.com/claude-code)
> (Anthropic), directed and reviewed by a human author. It has been loaded into
> **Resolume Arena 7.29.0 on macOS** and driven there over Arena's REST API: both
> plugins register, every control as declared with its default, every control
> changes Arena's own output, Mix 0 is the clip exactly and Sync follows Arena's
> tempo (see [Status](#status)). Everything else is measured by an offline harness
> that drives the real plugin class in a headless GL context. `fftest --flat`
> requires flat paper to be exactly the Paper colour; `--lambert` checks each
> face of a folded strip against the shading formula; `--shadow` checks a
> wall's shadow against its closed-form length, and a disc lamp's penumbra
> against its closed-form width; `--period` requires the scores to come out as
> exact integers along a line and round a revolution; `--flow` requires Flow to
> move the picture by exactly Flow × time strips. For the Over, `--ramp`
> requires a luma ramp to fold into exactly N strips and into the source's own
> picture, `--hold` requires a step to settle 63% of the way in one time
> constant, and `--mix0` requires Mix 0 to be the clip. `fftest --negative`
> re-runs every check against a deliberately wrong model and fails if any of
> them *passes*; `tools/mutate.sh` changes one character of the shipped code at
> a time and fails if no check notices. A control sweep fails if any parameter
> of either plugin does nothing.

Folded, shaded paper strips for Resolume Arena/Avenue, as two FFGL plugins
from one core: **SW Fanfold**, a source, and **SW Fanfold Over**, an effect
that folds the paper along the picture.

![Paper strips folded into curved fan blades round a centre, navy, orange and cream, each strip lit light to dark with a hard dark step where it meets the next](docs/looks/defaults.png)

<sub>SW Fanfold at its defaults: Louvre on Blades, the Ember palette. Rendered
by the plugin's offline harness (`fftest`), not captured from Resolume.</sub>

<!-- downloads:start -->

## Download

**[v0.1.0](https://github.com/stoatworks-labs/fanfold/releases/tag/v0.1.0)** — prebuilt for macOS and Windows. Pick your platform:

<details>
<summary><b>macOS</b> — Universal (Apple Silicon + Intel)</summary>

| Build | Download | Size |
| --- | --- | --- |
| Universal (Apple Silicon + Intel) · .dmg disk image | [`fanfold-0.1.0-macos-universal.dmg`](https://github.com/stoatworks-labs/fanfold/releases/download/v0.1.0/fanfold-0.1.0-macos-universal.dmg) | 430 KB |
| Universal (Apple Silicon + Intel) · .zip archive | [`fanfold-macos-universal.zip`](https://github.com/stoatworks-labs/fanfold/releases/latest/download/fanfold-macos-universal.zip) | 377 KB |

</details>

<details>
<summary><b>Windows</b> — x64</summary>

| Build | Download | Size |
| --- | --- | --- |
| x64 · .exe installer | [`fanfold-0.1.0-windows-x86_64-setup.exe`](https://github.com/stoatworks-labs/fanfold/releases/download/v0.1.0/fanfold-0.1.0-windows-x86_64-setup.exe) | 253 KB |
| x64 · .zip archive | [`fanfold-windows-x86_64.zip`](https://github.com/stoatworks-labs/fanfold/releases/latest/download/fanfold-windows-x86_64.zip) | 236 KB |

</details>

All builds, checksums and release notes: [github.com/stoatworks-labs/fanfold/releases](https://github.com/stoatworks-labs/fanfold/releases).

macOS builds are signed and notarised and open normally. The Windows builds are unsigned, so SmartScreen warns once.

<!-- downloads:end -->

## Video

> **Photosensitivity warning:** at some settings these plugins can sweep light and dark bands
> past fast enough to flash. Measured frame by frame, nothing in the video goes over three
> flashes a second.

[![Fanfold: folded, shaded paper strips, for Resolume](docs/video-thumb.png)](https://www.youtube.com/watch?v=wvYV7obN6iw)

## The one idea

**A sheet of paper, scored along a band coordinate and folded.** Every layout
is one number s at each point of the frame: distance across for Lines, radius
for Rings, angle plus a log of the radius for the curved Blades of a fan. The
whole numbers of s are the scores. Between two scores the paper is folded to a
profile: a tent (Concertina), a ramp ending in a wall (Louvre), a roll (Curl),
or a step (Terrace). The sheet's height is that profile times the strip's own
width, so Depth is a slope and a fan's blades are equally steep at the rim and
at the hub. Then a lamp shines on it.

What falls out of that, rather than being drawn:

- **Light to dark across every band.** Each face takes the lamp at its own
  angle. The shading is normalised to flat paper, so a flat sheet is exactly
  the Paper colour under any lamp.
- **Hard dark steps where one band overlaps the next.** A Louvre's wall throws
  a shadow onto the strip below it, marched over the real height field: its
  length is the closed form, and a lamp with a size gives it a soft edge of
  the closed-form width.
- **Curved turbine blades, spirals, stacked waves, square frames.** All the
  same sheet with a different s.
- **The Over: the picture is the map the paper was scored along.** The clip's
  brightness, smoothed and held, becomes s, so a face or a body turns into
  stacked strips following its contours, lit by the same lamp.

![The harness's synthetic portrait turned into stacked steel-blue paper terraces following its contours](docs/looks/over-steel-terraces.png)

<sub>SW Fanfold Over, Terrace, on the harness's synthetic portrait (made in
code: no photograph is involved). Rendered by `fftest`.</sub>

## Looks

Rendered by `tools/looks.sh`, which holds these lines. Each is the defaults
plus the `--set` values shown (`./build/fftest --size WxH --set "Name=value" ...`).

| look | size | settings |
| --- | --- | --- |
| [defaults](docs/looks/defaults.png) | 1920x1080 | (none) |
| [plum-spiral](docs/looks/plum-spiral.png) | 1080x1920 | `Layout=Spiral` `Arms=4` `Bands=0.35` `Profile=Concertina` `Depth=0.25` `Palette=Plum` |
| [steel-terraces](docs/looks/steel-terraces.png) | 1920x1080 | `Layout=Rings` `Profile=Terrace` `Bands=0.3` `Bevel=0.5` `Warp=0.15` `Palette=Steel` |
| [teal-waves](docs/looks/teal-waves.png) | 1080x1920 | `Layout=Waves` `Angle=0.25` `Bands=0.25` `Amplitude=0.25` `Wavelength=0.5` `Depth=0.4` `Warp=0` `Azimuth=0.75` `Palette=Teal` |
| [lime-concertina](docs/looks/lime-concertina.png) | 1920x1080 | `Layout=Lines` `Profile=Concertina` `Angle=0.1` `Bands=0.4` `Warp=0.4` `Alternate=1` `Palette=Lime` |
| [lime-rings](docs/looks/lime-rings.png) | 1080x1920 | `Layout=Rings` `Bands=0.3` `Warp=0.3` `Warp Scale=0.8` `Alternate=1` `Palette=Lime` |
| [gold-woven-frame](docs/looks/gold-woven-frame.png) | 1080x1920 | `Layout=Polygon` `Sides=4` `Profile=Concertina` `Bands=0.45` `Depth=0.2` `Warp=0` `Alternate=1` `Palette=Gold` |
| [mono-turbine](docs/looks/mono-turbine.png) | 1920x1080 | `Layout=Blades` `Blades=16` `Curve=0.85` `Profile=Concertina` `Depth=0.3` `Warp=0` `Centre X=0.3` `Centre Y=0.35` `Palette=Mono` |
| [ember-folds](docs/looks/ember-folds.png) | 1920x1080 | `Layout=Lines` `Profile=Curl` `Angle=0.6` `Bands=0.2` `Depth=0.35` `Warp=0.5` `Warp Scale=0.9` |

The Over, add `--over`; the input is the harness's synthetic portrait
([landscape](docs/looks/over-input.png), [portrait](docs/looks/over-input-portrait.png)):

| look | size | settings |
| --- | --- | --- |
| [over-defaults](docs/looks/over-defaults.png) | 1920x1080 | (none) |
| [over-print-rings](docs/looks/over-print-rings.png) | 1920x1080 | `Palette=Print` `Layout=Rings` `Layout Mix=0.4` |
| [over-steel-terraces](docs/looks/over-steel-terraces.png) | 1080x1920 | `Profile=Terrace` `Bands=0.75` `Smooth=0.3` `Palette=Steel` |
| [over-plum-blades](docs/looks/over-plum-blades.png) | 1920x1080 | `Layout=Blades` `Layout Mix=0.5` `Profile=Concertina` `Palette=Plum` |

Values are the host's 0..1 slider positions; options and integers take their
names and counts.

## Controls

- **Fold:** Layout (*Lines, Rings, Blades, Spiral, Waves, Polygon*), Profile
  (*Concertina, Louvre, Curl, Terrace*), Bands (2–60 per frame height), Angle,
  Blades (1–48) and Curve (Blades), Arms (1–12, Spiral), Sides (3–12, Polygon),
  Amplitude and Wavelength (Waves), Centre X, Centre Y.
- **Relief:** Depth (the fold's slope, 0–3), Bend (Curl), Bevel (Terrace), Warp
  (0–4 strips of organic wobble) and Warp Scale.
- **Lamp:** Elevation (5–85°), Azimuth, Lamp Size (0–20°: 0 is hard shadows),
  Ambient.
- **Paper:** Palette (*Custom, Ember, Plum, Steel, Lime, Teal, Mono, Gold*; the
  Over adds *Print*, the clip's own colour), the Custom colours Shadow, Paper,
  Highlight and Alt Paper, Alternate (every other strip in the second
  colours), Grain (fine paper fibre).
- **Motion:** Flow (strips a second through the folds, ±4), Spin and Orbit
  (the layout and the lamp, ±90°/s), Drift (the warp), Sync (*Free*, or *Beats*:
  Flow in strips a beat, locked to the host's bars).
- **Camera** (the Over only): Layout Mix (0 is the picture alone; above, the
  layout is added and the strips run on through the figure), Smooth (blur,
  in frame heights), Hold (seconds: the folds stop boiling with camera noise),
  Mix (0 is the clip exactly).

Every length is a fraction of the frame height, so the same settings fold the
same sheet at any raster.

## Status

**v0.1.0, 2026-12-12, and honestly early.** Loaded into Resolume Arena 7.29.0 on
macOS, and through the fleet's Arena gate in Resolume Arena 7.27.1 on Windows
(both below). A host-shaped loader (oxbow)
reads both plugins' names, ids and types and renders through them. Everything
below was built and measured on macOS (Apple Silicon).

### In Resolume Arena 7.27.1, on Windows (the win-lab gate, 2026-12-12)

The fleet's Arena gate (plugin-bench `arena/arenaprobe.py`, expectations in
`expect/fanfold.json`) ran the release workflow's Windows build of 7356778, whose
code is the tag's, in Arena 7.27.1 on win-lab: a VM with software rendering
(llvmpipe), no GPU and no sound device. The full run, on 2026-12-13: **14 passed,
1 failed, 1 skipped**. Both DLLs load and register as `SW Fanfold` (FN01, a source)
and `SW Fanfold Over` (FN02, an effect); both are listed, their 46 and 51 controls
(with the User guide button, and Arena's Opacity on the Over) match their names,
order, types, ranges and defaults, the names at the 16-character limit are whole,
both render, 45 of the Over's controls move the picture (Hold is inert over a still
carrier), Arena's log is clean and Arena survived. The one failure was the
expectation's, not the plugin's: it probed Angle at 0 and 1, which are 0° and 360°,
the same turn, and measured Bands on Blades, which take their count from Blades. With
Angle probed at 0° and 90° and Bands on Lines, a targeted re-run found both move the
picture. The source's other controls were measured in the full run and passed with
them (its verdict line names only the two). Two earlier runs lost Arena: once to
Windows updates restarting it after boot, once on a host short of memory.

### In Resolume Arena 7.29.0, on macOS (2026-12-12)

Driven over Arena's REST API, frames read back with its full-resolution monitor
snapshots (1920x1080), in a fresh composition:

- **Both register** with the right name, id and type: `SW Fanfold` FN01 as a video
  source, `SW Fanfold Over` FN02 as a video effect. Nothing in Arena's log.
- **The control surface is as declared**: 45 and 49 parameters (plus Arena's own
  Opacity on the effect), in order, every default as the harness lists it. The
  release has 46 and 50: registering with the fleet added the About block's User
  guide button.
- **The source renders as the harness does**, grain and all.
- **Every control is live in Arena's output**: 41 of 41 on the source and 44 of 44
  on the Over, each measured against a zero noise floor (Flow, Spin, Orbit and
  Drift stopped) and the context-bound ones in their own context (Arms on Spiral,
  Sides on Polygon, Bevel on Terrace, the colours on Custom, and so on).
- **Sync Beats follows Arena's tempo**: Lines at Flow 0.12 strips a beat moved 6, 11
  and 17 px in 0.47 s at 60, 120 and 180 BPM (1 : 2 : 3; 11 px is the 0.24 strips/s
  that 120 BPM asks for at 90 px a strip).
- **Over, Mix 0** on `Beat 001.mov`: Arena's output equals the bare clip, **0**
  difference over the whole frame.
- Not tried in Arena: a live camera, other GPUs. A clip smaller than the
  composition gets paper over its empty margin (the Over's output is opaque by
  design).

What is measured, on this machine. Every pixel check runs at two rasters,
640x360 and 320x180, and its tolerance is derived for each:

| | |
| --- | --- |
| flat | Depth 0, warped, every layout and profile: the Paper colour to **1.4e-7**, against a bound of one 8-bit step |
| Lambert | each face of a Concertina, three lamps and two orientations: the formula to **3e-8** (bound 1e-3, a quarter step; a degree of lamp moves it 1e-2) |
| shadow | a Louvre wall at Lamp Size 0: **18.00** px a strip against the closed form Dλ/(D + tan e) = 18.07 (D 0.3, e 20°); 18.25 against 18.46 (D 0.6, e 35°); half those at half the raster. The bound is an eighth of a march stride short, an eighth of a pixel long |
| penumbra | a 12° lamp: 10–90% across **13.7** px against the closed form 13.4 (bound 2.9); 6.8 against 6.7 at half the raster |
| period | whole scores, exactly: 13 along a row of Lines, 6 from the centre of Rings, **5 and 12** per revolution of Blades and of Spiral |
| flow | Flow 0.75 strips/s for 20 frames: the picture moved **10 px** (a quarter strip), 100% of pixels within 2 steps; after 2 whole strips, the first frame again |
| clock | a host clock at 5e8 ms against one at 0, 150 frames: phases agree to **3e-11**, every pixel within a step |
| resize | 640x360 to 480x270 mid-run: Flow's phase **identical**; the Over's held luma carried across, resampled, to 1.2e-7 |
| GL state | viewport, program, framebuffer, vertex array, clear colour, blend and texture units 0–2 as the host left them, both plugins |
| Over, Mix 0 | the clip **exactly** (0 difference), alpha too |
| Over, ramp | a luma ramp at Bands 12: s runs 0.009 to 11.991, **12 strips**; inside the edges the source's Lines at 12/aspect bands, 100% (99.66% at 320x180) of pixels within 2 steps. The frame's edges differ, by design: a clip has nothing beyond its edge to cast a shadow in |
| Over, still | a still clip: after 17 τ, ten more frames **identical bit for bit** (float32 settles a step to 2⁻²⁴ by ln 2²⁴ = 16.6 τ) |
| Over, hold | a step in brightness: **0.63212** of it at τ (1 − 1/e = 0.63212), 0.86466 at 2τ, for τ 0.25 and 0.5 s |
| software renderer | Apple's (what a GPU-less runner falls back to): flat, Lambert, period and Mix 0 pass there too |
| negative controls | **12** deliberately wrong models, **all 12** detected |
| mutants | **13** one-character changes to the shipped code, **all 13** caught |
| dead controls | **41** source and **45** Over parameters, all live |
| host probe | oxbow reads `SW Fanfold` FN01 source and `SW Fanfold Over` FN02 effect from the universal bundles and renders through both |

Render cost (`fftest --bench`, ms a frame on Apple Silicon, glFinish both
sides):

| | 720p | 1080p | 4K |
| --- | --- | --- | --- |
| SW Fanfold, defaults | 0.12 | 0.28 | 1.73 |
| SW Fanfold, Terrace on Rings | 0.11 | 0.28 | 1.07 |
| SW Fanfold Over, defaults | 0.39 | 0.63 | 2.14 |
| SW Fanfold Over, Layout Mix 0.5 | 0.39 | 0.63 | 2.11 |

What is **not** verified, and is the honest limit of this release:

- **Not in Avenue, not on a real GPU on Windows**, and not yet in front of a live
  camera.
- **Smooth's blur** is not measured against a Gaussian.
- **Sync Beats** changes the picture (the sweep) but nothing holds it to a bar.
- **A heightfield, a directional disc lamp, no bounce light.** Curl's roll is
  drawn as seen from above, not as a sheet passing over itself. The shadow
  march stops 3 strips out.
- With Alternate, an odd Blades or Arms count meets itself in the other colour
  along one line.
- Near the hub of Rings, Louvre and Curl can show a row of dark dots, and
  Curl's edge can look aliased there.
- **Flashing:** at the defaults it doesn't, but the source with Flow at its top,
  the widest Rings and full Depth sweeps bands past three flashes a second over
  a third of the frame. The guide has the details.

Not in 0.1.0: audio input. An OpenFX port. A browser demo.

The [user guide](docs/USER-GUIDE.md) ([on the site](https://stoatworks-labs.com/software/fanfold/guide/))
covers every control, the Over, recipes and what to do when it looks wrong.

## Build

C++17 + GLSL 4.10, CMake, FFGL 2.1 (SDK vendored as a submodule). macOS builds
are universal (arm64 + x86_64); Windows needs GLEW via vcpkg.

    git clone --recursive https://github.com/stoatworks-labs/fanfold
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    cmake --install build          # both bundles into Resolume's Extra Effects

## Building and testing

    ./build/fftest --out /tmp/frame.png         the source, at its defaults
    ./build/fftest --over --out /tmp/over.png   the Over, on the harness's portrait
    ./build/fftest --list [--over]              every control, kind and default
    ./build/fftest --flat                       Depth 0 is the Paper colour, every layout
    ./build/fftest --lambert                    each face lit by the formula
    ./build/fftest --shadow                     a wall's shadow and penumbra, closed form
    ./build/fftest --period                     whole scores along a line and a revolution
    ./build/fftest --flow                       Flow f over T moves f T strips
    ./build/fftest --clock                      a host clock at 5e8 ms draws the same frame
    ./build/fftest --resize                     a resize keeps the phase and the held luma
    ./build/fftest --state                      the host's GL state comes back as it went in
    ./build/fftest --mix0                       the Over at Mix 0 is the clip
    ./build/fftest --ramp                       a luma ramp is N strips, and the source's Lines
    ./build/fftest --still                      a still clip settles to identical frames
    ./build/fftest --hold                       a step settles 63% in one Hold
    ./build/fftest --negative                   every check above, against a wrong model
    ./build/fftest --bench                      ms a frame, 720p to 4K
    python3 tools/sweep.py                      no control of either plugin is dead
    tools/mutate.sh                             one-character mutants, each must be caught
    tools/verify.sh                             all of it, from a fresh universal build

<!-- attributions:start -->
This project is built on other people's work — see [ATTRIBUTIONS.md](ATTRIBUTIONS.md).
<!-- attributions:end -->

## Licence

MIT.

The light is Lambert, the shadows a horizon march with a disc lamp's segment
area. The layouts are logarithmic and Archimedean spirals and polygon distance
functions. Nothing is copied from anyone's source.
