# Fanfold user guide

Fanfold is **folded, shaded paper strips for [Resolume](https://resolume.com) Arena and
Avenue**, as two FFGL plugins in one download: **SW Fanfold**, a source that is a sheet of
paper scored into strips and folded, lit by a lamp, and **SW Fanfold Over**, an effect that
folds the same paper along your clip, so a face or a body becomes stacked strips following its
contours.

Nothing in it is drawn as a picture of paper. Every layout is one number at each point of the
frame: the distance across for Lines, the radius for Rings, the angle plus a log of the radius
for the curved blades of a fan. The whole numbers of it are the scores, and between two scores
the paper is folded to a profile, a tent, a ramp ending in a wall, a roll or a step. Then a
lamp shines on it, each face takes the light at its own angle, and a wall throws a shadow onto
the strip below it. So the light-to-dark across every band and the hard dark step where one
band overlaps the next come out of the folding rather than being painted on.

![Paper strips folded into curved fan blades round a centre, navy, orange and cream, each strip lit light to dark with a hard dark step where it meets the next](looks/defaults.png)

*SW Fanfold at its defaults, Louvre on Blades in the Ember palette, from the offline harness,
not captured from Resolume.*

> **Before you rely on this:** it's at **v0.1.0**, the first release, and early days. Both
> plugins have been loaded into **Resolume Arena 7.29.0 on a Mac** and driven there over
> Arena's REST API: both register with the right name, id and type, every control is as
> declared with its default, every control changes Arena's own output, the Over at Mix 0 is
> the clip exactly, and Sync follows Arena's tempo. On Windows, in Arena 7.27.1 on software
> rendering (the fleet's Arena gate), both plugins load, register, show every control as
> declared and render, the controls move the picture, and Arena's log stays clean.
> Everything else is measured offline on an Apple Silicon Mac, by a harness that drives the
> plugins' own classes in a headless GL context: flat paper is exactly the Paper colour under
> any lamp, each face of a fold is lit by Lambert's formula to 3 × 10⁻⁸, a wall's shadow is
> the closed-form length and a large lamp's soft edge the closed-form width, the scores come
> out as exact whole numbers along a line and round a revolution, and Flow moves the picture by
> exactly Flow × time strips. For the Over, a brightness ramp folds into exactly the number of
> strips Bands asks for, a still clip settles to identical frames, and Hold's time constant is
> 63% of a step at τ. Twelve models that are wrong on purpose and thirteen one-character
> changes to the shipped code are all caught, and every control of both plugins changes the
> picture. It hasn't been in front of a live camera, in Avenue, or through a whole show. Try it
> on a spare layer before you put it in a show.
>
> This codebase was created with AI assistance, directed and reviewed by a human author.

---

## Installing

Every download carries both plugins: **SW Fanfold**, a source (`Fanfold.bundle` on macOS,
`Fanfold.dll` on Windows), and **SW Fanfold Over**, an effect (`Fanfold Over.bundle`,
`Fanfold Over.dll`). Drop them into Resolume's effects folder and restart Resolume:

```
macOS    ~/Documents/Resolume Arena/Extra Effects/
Windows  %USERPROFILE%\Documents\Resolume Arena\Extra Effects\
```

Avenue uses the same layout under its own folder name. SW Fanfold appears among the sources
and SW Fanfold Over in the effects browser.

The macOS download is a universal build (Apple silicon and Intel), as a `.dmg` or a `.zip`.
It's **Developer ID-signed and notarised**, so the bundles just load. The Windows download is an x64 installer or a `.zip`. The installer offers
Arena's folder above; change it on the folder page if you use Avenue. It isn't code-signed, so
it trips SmartScreen once: **More info** → **Run anyway**. Or skip the installer and copy the
two `.dll` files out of the `.zip` into the folder by hand.

---

## Start here

1. Put **SW Fanfold** in a clip slot and play it. The defaults are a fan of 14 curved blades
   folded as louvres, lit from the upper left, in the Ember palette, flowing slowly outward.
2. Try **Layout**: Lines, Rings, Blades, Spiral, Waves and Polygon are the same sheet scored
   along a different line. Then **Profile**, which is how each strip is folded.
3. Turn **Depth** up and down. At 0 the paper is flat and every pixel is exactly the Paper
   colour; the steeper the fold, the stronger the light and shade.
4. Move the lamp with **Elevation** and **Azimuth**. A low lamp throws long shadows; a lamp
   that sides with the folds lights one face and leaves the other dark.
5. For your own footage, put **SW Fanfold Over** on a clip. The clip's brightness becomes the
   map the paper is scored along, so the strips follow its contours. **Palette Print** keeps
   the clip's own colours on the paper.

The source's defaults: Layout Blades (14 blades, Curve 0.90), Profile Louvre, Bands 12,
Depth 0.55, Warp 0.35 strips at Warp Scale 0.90, Elevation 32°, Azimuth 125°, Lamp Size 1.5°,
Ambient 0.22, Palette Ember, Grain 0.35, Flow 0.12 strips a second, Sync Free. SW Fanfold Over
starts from Lines with Warp 0 and adds Layout Mix 0.3, Smooth 0.012, Hold 0.15 s and Mix 1.

---

## The Fold group

- **Layout**: what the scores follow.
  - *Lines*: straight strips across the frame, turned by **Angle**.
  - *Rings*: circles round the centre.
  - *Blades*: the curved blades of a fan or a turbine. **Blades** (1–48) is how many,
    **Curve** (−3 to 3) how much they sweep; 0 is straight spokes.
  - *Spiral*: an Archimedean spiral with **Arms** (1–12) arms.
  - *Waves*: Lines with a sine wobble, **Amplitude** (0–0.3) high and **Wavelength**
    (0.05–2) long, both in frame heights.
  - *Polygon*: nested polygons with **Sides** (3–12) sides.
- **Profile**: how each strip is folded between two scores.
  - *Concertina*: a tent, up and down again.
  - *Louvre*: a ramp ending in a wall, which throws a shadow onto the next strip.
  - *Curl*: a roll, **Bend** (0–1) how round.
  - *Terrace*: a step, **Bevel** (0–0.5 of a strip) how wide its sloped edge is.
- **Bands**: how many strips a frame height holds, 2 to 60. The middle of the slider is
  about 11.
- **Angle**: the turn of Lines, Waves and Polygon, and of the other layouts' starting line,
  0–360°.
- **Centre X** and **Centre Y**: where Rings, Blades, Spiral and Polygon are centred, ±1
  frame height either way from the middle.

## The Relief group

- **Depth**: the fold's slope, 0 to 3. It's a slope, not a height: a fan's blades are as steep
  at the rim as at the hub. At 0 the paper is flat and the lamp does nothing.
- **Bend** (Curl) and **Bevel** (Terrace): above.
- **Warp**: an organic wobble of the scores, 0 to 4 strips. **Warp Scale** is the size of the
  wobble, 0.1 to 3 frame heights.

## The Lamp group

- **Elevation**: how high the lamp is, 5° (grazing, long shadows) to 85° (nearly overhead).
- **Azimuth**: which way the light comes from, 0–360°.
- **Lamp Size**: 0 is a point lamp with hard shadows; up to 20° gives them a soft edge.
- **Ambient**: the light that reaches a face turned away from the lamp, 0–1.

## The Paper group

- **Palette**: the paper's colours. *Ember*, *Plum*, *Steel*, *Lime*, *Teal*, *Mono* and
  *Gold* are ready-made; *Custom* uses the four colour pickers below. SW Fanfold Over adds
  *Print*, which takes the clip's own colour at each point.
- **Shadow**, **Paper**, **Highlight** and **Alt Paper** (Custom only): the colour in shade,
  the colour of flat paper, the colour in full light, and the second paper colour for
  Alternate.
- **Alternate**: every other strip in the second colours, 0–1.
- **Grain**: a fine paper fibre over everything, 0–1.

## The Motion group

- **Flow**: strips a second the folds travel through the sheet, −4 to 4. The slider is
  squared, so the middle is still and the fine speeds sit near it.
- **Spin**: turns the layout, −90 to 90° a second. **Orbit**: walks the lamp round, the same
  range.
- **Drift**: how fast the Warp wobble moves, 0–0.5.
- **Sync**: *Free* runs on the clock. *Beats* makes Flow strips a beat, locked to Resolume's
  bars, so the folds keep time when the tempo changes.

### Flashing

Broadcast and web guidance for photosensitive epilepsy draws the line at three flashes a
second over a large part of the picture. At the defaults Fanfold is well under it. At an
extreme it isn't: the source with **Flow** at its top, the fewest, widest **Rings** (Bands at
0) and full **Depth** sweeps light and dark bands past a point about four times a second over
a third of the frame. More bands, a lower Flow or less Depth bring it back under. The Over
stayed under the line on all 33 of Resolume's demo clips at the settings tried. If your
audience might include people with photosensitive epilepsy, keep Flow moderate on wide bands.

## SW Fanfold Over: your clip as the map

The Over takes your clip's brightness, blurs it a little and holds it steady, and uses it as
the number the scores follow. So the strips run along lines of equal brightness: round a face,
along a body, across a sky. Everything above works the same; the **Camera** group adds:

- **Layout Mix**: 0 is the picture alone. Above 0 the chosen Layout is added in, so the strips
  carry on through the figure and across the flat parts of the frame where the picture has no
  contours.
- **Smooth**: how much the brightness is blurred first, 0 to 0.05 frame heights. More gives
  broader, calmer strips; less follows fine detail and noise.
- **Hold**: a time constant, 0 to 2 s. The held brightness moves 63% of the way to a new
  picture in one Hold. Raise it if the folds boil with camera noise; lower it if they lag.
- **Mix**: 0 is your clip exactly; 1 is all paper.

The Over's output is opaque: a clip smaller than the composition gets paper over its empty
margin.

---

## Recipes

These are the looks the README shows, each the defaults plus the settings named.

- **Plum spiral**: Layout Spiral, Arms 4, Profile Concertina, Depth 0.75, Palette Plum.
- **Steel terraces**: Layout Rings, Profile Terrace, Bevel 0.25, Warp 0.6 strips, Palette
  Steel.
- **Teal waves**: Layout Waves, Angle 90°, Depth 1.2, Warp 0, Palette Teal.
- **Woven frame**: Layout Polygon, Sides 4, Profile Concertina, Warp 0, Alternate 1, Palette
  Gold.
- **Turbine**: Layout Blades, Blades 16, Profile Concertina, Warp 0, Centre off to one side,
  Palette Mono.
- **Portrait in terraces** (the Over): Profile Terrace, more Bands, Smooth 0.015, Palette
  Steel.
- **Print rings** (the Over): Palette Print, Layout Rings, Layout Mix 0.4.

---

## How it works

Each pixel gets one number, s, from the layout. Inside a strip, the fraction of s is the
position across it, and the profile turns that into a height: the height is the profile times
the strip's own width, which is why Depth is a slope. The surface normal comes from the
height's gradient, Lambert's cosine law shades it, and the result is scaled so that flat paper
is exactly the Paper colour under any lamp. Shadows are marched from each pixel toward the lamp
over the real height field, three strips out; a lamp with a size is treated as a disc, and the
fraction of it above the horizon a wall makes gives the soft edge.

Every phase, Flow, Spin, Orbit and Drift, is added up on the CPU in double precision and
wrapped before it reaches the GPU, so the picture is the same after a week of uptime as after
a second.

For the Over, the clip's Rec. 709 luma is blurred with a separable Gaussian and held with a
one-pole low-pass filter of time constant Hold, and that held luma, times the Bands, is s.

---

## Performance

Measured by the offline harness on a Mac (Apple silicon), GPU time per frame:

| | 720p | 1080p | 4K |
| --- | --- | --- | --- |
| SW Fanfold, the defaults | 0.12 ms | 0.28 ms | 1.73 ms |
| SW Fanfold, Terrace on Rings | 0.11 ms | 0.28 ms | 1.07 ms |
| SW Fanfold Over, the defaults | 0.39 ms | 0.63 ms | 2.14 ms |
| SW Fanfold Over, Layout Mix 0.5 | 0.39 ms | 0.63 ms | 2.11 ms |

Nothing was timed inside Resolume, and nothing was timed on Windows.

---

## If it looks wrong

**The paper is flat, all one colour.** Depth is 0, or the lamp sits along the folds: turn
Azimuth.

**Everything is dark.** The lamp is low and on the far side of the walls. Raise Elevation or
Ambient.

**The Over's strips boil and shimmer.** That's camera noise in the brightness. Raise Hold, or
Smooth.

**The Over follows the picture too slowly.** Hold is long. Lower it.

**The Over's strips are wide and few, or the flat parts of the frame are plain.** A clip with
little contrast has few contours. Raise Bands, or Layout Mix to carry the layout through the
flat parts.

**The folds don't keep time with the music.** Sync is Free. Set it to Beats.

**The plugin draws nothing.** That's what a shader that won't compile looks like. The log has
the error:

```
macOS    ~/Library/Logs/fanfold/fanfold.YYYY-MM-DD.log
Windows  %LOCALAPPDATA%\fanfold\logs\fanfold.YYYY-MM-DD.log
```

---

## Known limits

- **A heightfield, lit by one disc lamp, with no light bouncing between strips.** Curl's roll
  is drawn as seen from above, not as a sheet passing over itself, and the shadow march stops
  three strips out.
- **With Alternate, an odd Blades or Arms count** meets itself in the other colour along one
  line.
- **Near the hub of Rings**, Louvre and Curl can show a row of dark dots, and Curl's edge can
  look aliased there.
- **Smooth's blur** hasn't been measured against a Gaussian, and **Sync Beats** isn't checked
  against a bar, only seen to follow Arena's tempo.
- **Never in front of a live camera**, never in Avenue, never through a whole show.
- **No audio input**, no presets, no OpenFX version and no browser demo.
- **The inspector shows slider positions** for some controls; this guide gives the ranges.

---

## About

The last group, **About**, has the plugin's name, version, licence and maker, and buttons that
open the project page, this user guide, the source on GitHub and the support page in your
browser.

## Links

- Project page: [stoatworks-labs.com/software/fanfold](https://stoatworks-labs.com/software/fanfold/)
- Source: [github.com/stoatworks-labs/fanfold](https://github.com/stoatworks-labs/fanfold)
- User guide: [stoatworks-labs.com/software/fanfold/guide](https://stoatworks-labs.com/software/fanfold/guide/)

## Reporting something

If something's wrong, shout at
[github.com/stoatworks-labs/fanfold/issues](https://github.com/stoatworks-labs/fanfold/issues).
A screenshot, which plugin, the Layout, Profile and Palette, and the log are usually enough.
