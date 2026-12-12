# AGENTS.md -- fanfold

Why things are the way they are, the traps hit building it, what is verified
and what is only assumed. `CLAUDE.md` has the commands; the README has the
user's view.

## The model

**A sheet of paper, scored along a band coordinate s and folded.** Each layout
is a function s(p) of the frame point p (frame heights, origin at the centre)
with an analytic gradient ∇s. Strip k is k ≤ s < k+1; within a strip
u = fract(s). The sheet's height is

    h(p) = Depth · L(p) · P(u)        (Terrace adds Depth · Lp · level)

where L = 1/|∇s| is the strip's own width (so Depth is a slope, the same at any
band count) and P is the profile: Concertina (a tent, slope ±1), Louvre (a ramp,
then a wall: the hard dark step), Curl (an arc that rolls over, its last 0.5%
straight so the slope stays finite), Terrace (flat treads, a bevel to the next).

Layouts: Lines `s = x B`; Rings `s = r B`; Blades `s = (n/2π)(θ + c ln(r/0.5))`,
a family of log spirals whose width grows with r, so with L = r/(k√(1+c²)) every
blade has the same slope; Spiral `s = r B + n θ/2π`; Waves
`s = (x + A sin(2π y/λ)) B`; Polygon `s = B max_k (p·m_k)`, the n-gon's own
distance. Warp adds two octaves of value noise to s with its analytic gradient.

**θ's cut is put behind each pixel.** atan's jump at ±π would cut the Blades and
Spiral layouts along a line. With an integer count the jump is a whole number of
strips, so fract(s) is continuous, but a shadow march that crosses the cut would
read the level on the wrong side. `thetaOf(p)` gives each pixel a reference and
every sample of its march takes θ within π of it.

**Light.** Lambert, normalised to the flat sheet: shade = (A + (1−A) n·L V) /
(A + (1−A) sin e), so flat paper is exactly 1 and maps to exactly the Paper
colour, whatever the lamp. A three-stop ramp in sRGB values: 0 the Shadow
colour, 1 the Paper, the brightest a face can be (1/flat) the Highlight.

**Shadows.** March from the pixel towards the lamp's azimuth, keep the steepest
rise seen: that is the horizon β. A disc lamp of angular radius σ centred at
elevation e, cut by a straight horizon, is visible by the segment area
V = 1 − (acos x − x√(1−x²))/π, x = clamp((e−β)/σ, −1, 1); at σ = 0 a step. The
march is `ShadowStepsFor(height)` = clamp(H/24, 16, 48) even samples then three
halvings about the steepest (an edge between samples is found to an eighth of a
stride). Its reach is the tallest the sheet can stand over tan(e − σ), never
more than 3 strips (`kReachStrips`).

**Antialiasing.** Four rotated-grid samples a pixel (scores and shadow edges are
coverage), and a strip under 1.5 px fades to plain paper by 3 px, because it can
only alias.

**Grain.** Fixed-scale value noise in frame heights: albedo ×(1 + 0.12·Grain·n)
and a small slope. Not in the march: a fibre does not cast a shadow.

**Motion.** Flow moves s through the strips, Spin turns the layout, Orbit turns
the lamp, Drift slides the warp. All integrated in double on the CPU from the
host clock's differences and wrapped (Flow mod 2, so Alternate's parity is
continuous) before a float uniform sees them. Sync Beats locks Flow to bars
counted from the host's bar phase.

### The Over

    s = Bands · Y_σ + Layout Mix · s_layout

Y is Rec. 709 luma (0.2126, 0.7152, 0.0722) of the values as the host delivers
them. Passes, all `PassBuffer`, allocated (`Ensure`) before any is bound:

1. **luma** at the blur's level size, RGBA32F: rgb the clip, a its luma. The
   level is `lod = floor(log2(σpx/3))` once σ is 6 px or more, so the kernel
   is 3–6 texels whatever the raster; each level texel is the mean of 2^lod
   clip texels a side, read 2x2 at a time by bilinear taps on texel corners.
2. **blur (horizontal)** into `blurred`, radius ceil(3σ). Smooth near 0 is a
   copy.
3. **hold (vertical + one-pole)** into `held[2]`, ping-pong:
   `held = prev + α (now − prev)`, α = 1 − exp(−dt/τ). First frame and τ = 0 are
   α = 1. Written as prev + α(now − prev), not mix(): on a still clip now − prev
   is exactly 0, so the held luma stops dead (`--still` checks it bit for bit).
   Previous is read by uv, so a resize resamples the history rather than losing it.
4. **sheet**: the source's shader with `FANFOLD_OVER`, s from the held texture,
   ∇s by central differences over ±half a held texel.

**Precision.** RGBA32F: luma to 2⁻²⁴, so s at Bands 60 is good to 4e-6 strips.
The central difference over one held texel is exact on a linear ramp (bilinear
is linear) and averages the slope over a texel elsewhere.

**L in the Over is 1/max(|∇s|, 1)**, not the source's constant 1/B: the strips
are as wide as the picture makes them, so the slope is Depth everywhere, and
where the clip is flat the paper is flat (the max). This is a decision, not the
spec's letter; it is what makes `--ramp` match the source picture exactly.

**Print palette**: Paper = the held, blurred clip colour c; Shadow 0.18c;
Highlight mix(c, white, 0.55); the alternate ramp 0.1c / 0.55c.

**Output.** Source alpha 1. Over: `mix(clip, sheet, Mix)`, alpha
`mix(clip.a, 1, Mix)`, so Mix 0 is the clip exactly.

## Decisions

- **One class, two registrations** (`FanfoldPlugin(bool isEffect)`), two
  bundles, as boreal/flyback/downpour/isohypse. The Over adds a Camera group
  (Layout Mix, Smooth, Hold, Mix) and the Print palette; the shared controls have
  the same names and conversions.
- **Over defaults** differ from the source's: Lines at Layout Mix 0.3, Warp 0,
  so a figure is contoured and the strips run on through it.
- **The source's defaults**: Louvre on Blades, Curve 0.9, Ember (navy/orange/
  cream), Flow 0.12 strips/s.
- **Terrace's level** enters the march only as a difference in the pixel's own
  Lp, and its ∇L is ignored: a terrace is flat treads.
- **The march is bounded at 3 strips.** A wall further than that casts nothing.
- **Alternate's parity** at the cut: an odd Blades or Arms count meets itself
  with the other colour along one line. Use an even count with Alternate.
- **Workflows** (`ci.yml`, `release.yml`) are adapted from crumple/isohypse for
  the public home github.com/stoatworks-labs/fanfold. They have never run. The
  fleet rule is no workflows on private repos: if this is ever pushed private,
  delete them first.
- **`StoatworksAbout.h` and `ATTRIBUTIONS.md` are generated** (stoatworks-backend's
  `sync-about.py` and `sync-attributions.py`, since fanfold was registered on
  2026-12-12). The About block's User guide button is one more parameter: a change to
  the About run changes every count downstream (wincheck, the sweep, Arena's list).

## Traps hit here

- **A check that cannot see direction.** `--flow` first moved the picture half a
  strip. A Louvre sheet half a strip back is the same picture as half a strip
  on, so the mutant with Flow reversed passed. It now moves a quarter strip.
  Found by `tools/mutate.sh`, not by reading.
- **Counting scores on a pixel path.** A circle on whole pixels staircases;
  where the strips run nearly along it (Spiral) a jog crosses a score and the
  next jog crosses it back. `--period` counts wraps with sign.
- **The clip has an edge; the source's sheet does not.** On the ramp, a wall
  just outside the frame casts a shadow into the source's picture but not the
  Over's (its luma is clamped). `--ramp` compares inside the first strip and
  the last column and counts the edge apart.
- **The penumbra check was blind at a 4° lamp**: 2.5 px of penumbra against a
  1.6 px bound. It uses a 12° lamp on 80 px strips now.
- **glGenerateMipmap on RGBA32F is slow here**: the first Over built a
  mipmapped luma at the clip's raster and read the blur from a level. It cost
  4.5 ms a frame at 720p and 20.5 ms at 4K, 90% of it the mipmap build (found
  by taking the call out and re-running `--bench`). The luma pass now writes
  the level directly as a box mean: 0.39 ms at 720p, 2.1 ms at 4K.
- **The software renderer's sin/normalize** land 2e-4 off the double model
  (this GPU, 3e-8). `--lambert`'s bound is a quarter step, 1e-3.
- **Hold on a still clip does nothing**, so the sweep called it dead until the
  harness's portrait could sway (`--moving`).
- Fleet traps followed, not hit: defaults before declaration; SetTextParameter
  overridden for the About text; GetParameterDisplay never calls the base;
  FFGLFBO's colour texture freed in PassBuffer::Destroy; Scoped bindings
  restore to 0 so the viewport and units are put back by hand (`--state`); no
  `M_PI`, no `far`/`near`/reserved words, no noise1–4; literals under 15 KB.

## Verified (by the harness, on this Mac's GPU, both rasters 640x360 and 320x180)

See the README's Status table for numbers. Each claim has a wrong model that
must fail (`--negative`, 12 of 12) and the code behind most has a
one-character mutant that must fail (`tools/mutate.sh`, 13 of 13):

| mutant | check |
| --- | --- |
| the normal tilted the wrong way | `--lambert` |
| flat paper's normaliser `1 − A` → `1 + A` | `--flat` |
| the hard shadow inverted | `--shadow` |
| the disc lamp's segment area sign | `--shadow` |
| the march's reach `/ tan` → `* tan` | `--shadow` |
| Blades' count `/ TAU` → `* TAU` | `--period` |
| Spiral's arms `/ TAU` → `* TAU` | `--period` |
| the Over's x gradient `/` → `*` | `--ramp` |
| the clip read at the wrong place | `--mix0` |
| the one-pole steps away from the clip | `--hold` |
| Flow runs backwards (C++) | `--flow` |
| the lamp's y from the elevation (C++) | `--lambert` |
| Hold a rate, not a time constant (C++) | `--hold` |

## Assumed, not verified

- **Loaded into Resolume Arena 7.29.0 on macOS once (2026-12-12)**, over the REST
  API with monitor snapshots: registration, the parameter surface and defaults,
  every control live, Over Mix 0 exact and Sync Beats against Arena's tempo all
  held (README, Status). Not tried there: a live camera, Avenue. Arena
  renders at ~118 fps on this Mac's 120 Hz display; fanfold keeps no frame
  history, so that changes nothing here (it broke delayline's ring sizing).
- The **blur's σ** is not measured: no check compares Smooth against a
  Gaussian, and the box prefilter (lod > 0, from σ ≥ 6 px) is exercised only
  by the sweep and the looks, not by a numeric check. The box widens the
  kernel by about 2^lod/√12 texels at full raster.
- The disc lamp's **straight-horizon** approximation; no bounce light; a
  heightfield (no overhangs: Curl's roll is a projection, not a sheet that
  passes over itself).
- Waves at an amplitude larger than a strip, and a lamp running along the
  strips, give hard-edged shadow blocks from the bounded march. Not wrong by
  the model; not pretty either.
- **Windows** compiles in CI (release.yml); the win-lab Arena gate (7.27.1, llvmpipe)
  loads, registers and renders it (README, Status). Never on a real Windows GPU.
- **Sync Beats** is exercised by the sweep (it changes the picture) but no
  check holds it to a bar.

## Would this hold on another rasteriser, at another raster?

- **Raster.** Every length is in frame heights; the checks run at 640x360 and
  320x180 and their tolerances are derived per raster (march stride, pixel
  coverage). The march's step count scales with the height (16–48), so a 4K
  frame takes 48 steps, not 180: the shadow edge is found to an eighth of a
  stride, which at 4K is ~1/8 of (reach/48) frame heights. Stated, not tested
  above 640x360 except by `--bench` running.
- **Rasteriser.** Apple's software renderer (`FFTEST_RENDERER=software`, what a
  GPU-less runner falls back to) passes `--flat --lambert --period --mix0`,
  which verify.sh runs on it; it differs from this GPU only in the last ~2e-4
  of the shade. The checks that render tens to hundreds of frames are not run
  there (about a second a frame); `--shadow` was run on it once by hand and
  passed. Mesa/llvmpipe, NVIDIA and AMD are not tested;
  the shader is GLSL 4.10 core with no extensions, has no reserved words as
  identifiers and passes glslc for both variants.
- **Float textures.** The Over needs RGBA32F render targets with linear
  filtering and mipmaps. Core in 4.1, but not every Windows driver filters
  32-bit float well; RGBA16F would cost precision (s to ~0.03 strips at Bands
  60) and has not been tried.
- **Host time.** The clock unit is voted (ms vs s) as isohypse does; the
  harness declares seconds. `--clock` covers a 5e8 ms host clock.
