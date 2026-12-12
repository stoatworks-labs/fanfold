# fanfold

> **AI-assisted project.** This codebase was created with [Claude](https://claude.com/claude-code)
> (Anthropic), directed and reviewed by a human author. It has **never been
> loaded into Resolume**. Everything below is measured by an offline harness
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

**v0.1.0, 2026-12-12, and honestly early.** Never loaded into Resolume, on any
platform. Never built on Windows. A host-shaped loader (oxbow) reads both
plugins' names, ids and types and renders through them. Everything below was
built and measured on macOS (Apple Silicon).

STATUS_TABLE

Not in 0.1.0: audio input. An OpenFX port. A browser demo. A user guide.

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
This project is built on other people's work -- see [ATTRIBUTIONS.md](ATTRIBUTIONS.md).
<!-- attributions:end -->

## Licence

MIT.

The light is Lambert, the shadows a horizon march with a disc lamp's segment
area. The layouts are logarithmic and Archimedean spirals and polygon distance
functions. Nothing is copied from anyone's source.
