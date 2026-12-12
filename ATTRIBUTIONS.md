# Attributions

Fanfold is built on other people's work. This file lists what that work is, who did
it, and what it is doing here.

It is generated — the master lists live in the `stoatworks-backend` repo and are
pushed out by `scripts/sync-attributions.py`. Edit it there, not here.

## Code we derived from other people's work

Someone else solved this first, and this project would not exist in its current form without their work.

### The plugins' shape, the harness and the tooling — Stoatworks tinsel, crumple and isohypse

<https://github.com/stoatworks-labs/isohypse>  
Licence: MIT  
Copyright: Stoatworks Labs

Two registrations on one core and the host-clock unit vote are isohypse's; the harness's rig and PNG writer, --set by display name, tools/verify.sh, tools/mutate.sh, tools/glslc.sh, tools/sweep.py, the CI and release workflows and scripts/release-lib.sh are tinsel's and crumple's. All adapted.

### The pass buffers, the GL state guard and the log — Stoatworks tinsel and crumple, from millpond and radar

<https://github.com/stoatworks-labs/tinsel>  
Licence: MIT  
Copyright: Stoatworks Labs

source/PassBuffer.{h,cpp} and source/Diag.{h,cpp} (millpond's), and source/GLState.h (radar's, which is vectrix's, from resolume-scopes): the host's GL state captured and put back. Adapted.

### The harness's frame pipe and cue sheets — Stoatworks haze

<https://github.com/stoatworks-labs/haze>  
Licence: MIT  
Copyright: Stoatworks Labs

fftest's --pipe, --film and --script (raw RGBA frames, the fleet's cue format, SIGPIPE ignored so a closed stdout exits 1) and verify.sh's Pipe step are haze's hztest, adapted.

## Third-party code this project uses

Libraries, SDKs and frameworks the project is built on or bundles.

### Resolume FFGL SDK

<https://github.com/resolume/ffgl>  
Licence: BSD-3-Clause  
Copyright: FreeFrame

Vendored as a git submodule at external/ffgl (third_party/ffgl in oxbow).

The plugin ABI itself. An FFGL effect or source is defined by this SDK's headers — there is no other way to be loadable by Resolume Arena and Avenue.

### GLEW — the OpenGL Extension Wrangler Library

<https://github.com/nigels-com/glew>  
Licence: BSD-3-Clause (with Mesa 3-D and Khronos components)  
Copyright: Milan Ikits, Marcelo E. Magallon and Lev Povalahev

Arrives inside the FFGL submodule at external/ffgl/deps/glew-2.1.0. Not fetched separately.

Resolves OpenGL entry points on Windows, where the system headers stop at OpenGL 1.1.

### libpng

<http://www.libpng.org/pub/png/libpng.html>  
Licence: PNG Reference Library License (libpng)  
Copyright: the PNG Reference Library authors

Arrives inside the FFGL submodule, under the SDK's CustomThumbnail sample.

Part of the upstream SDK tree rather than something these plugins call directly — listed because it is present in the checkout.

## Inspirations

What this set out to be. No code, assets or binaries from any of these were used or examined — the debt is to the idea.

### Shaded paper bands and cut-paper layers

A look common in ISF shader demos and paper-craft illustration: strips lit light to dark with a hard step where one overlaps the next, curved fan blades, stacked cut-paper layers. Built from the folding and the lighting; no shader source was consulted.

## Standards and published specifications

What the implementation is measured against.

- **Lambert's cosine law** — Each face's diffuse shade, normalised to flat paper (source/Shaders.cpp); fftest --lambert holds each face of a fold to the formula and --flat holds flat paper to the Paper colour.
- **Horizon-marched heightfield shadows and a disc light source** — A wall's shadow marched toward the lamp over the real height field, and a disc lamp's visible fraction above a straight horizon as a circular segment's area; fftest --shadow checks the length Dλ/(D + tan e) and the penumbra's width against their closed forms.
- **Logarithmic and Archimedean spirals, polygon distance functions** — The band coordinates of Blades, Spiral and Polygon; fftest --period requires whole scores along a line and per revolution.
- **Rec. ITU-R BT.709 luma** — The Over's brightness, before its separable Gaussian blur and its one-pole hold (fftest --hold checks 1 − 1/e at τ).

## Getting this wrong

If your work is here and the description is inaccurate, the licence is wrong, or you would rather not be listed — open an issue and it will be fixed.
