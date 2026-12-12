# Attributions

fanfold is built on other people's work. This file lists what that work is,
who did it, and what it is doing here.

> **Provisional.** Across the fleet this file is generated from master lists in
> `stoatworks-backend` by `scripts/sync-attributions.py`. fanfold is not yet
> registered there, so this copy is hand-written. Registering it and re-running
> the sync is the fix.

## Third-party code this project uses

### Resolume FFGL SDK

<https://github.com/resolume/ffgl>
Licence: BSD-3-Clause
Copyright: FreeFrame

Vendored as a git submodule at `external/ffgl`, pinned to `b1afaf9`.

The plugin ABI itself. An FFGL plugin is defined by this SDK's headers -- there
is no other way to be loadable by Resolume Arena and Avenue.

### GLEW -- the OpenGL Extension Wrangler Library

<https://github.com/nigels-com/glew>
Licence: BSD-3-Clause (with Mesa 3-D and Khronos components)
Copyright: Milan Ikits, Marcelo E. Magallon and Lev Povalahev

Windows only, from vcpkg, statically linked. macOS uses the system OpenGL
framework instead.

### zlib

<https://zlib.net>
Licence: zlib
Copyright: Jean-loup Gailly and Mark Adler

Ships with macOS. The offline harness links it to deflate its PNG output.
Nothing in the shipped plugins uses it.

## Work from elsewhere in the fleet

### tinsel, crumple, isohypse

<https://github.com/stoatworks-labs>
Licence: MIT
Copyright: Stoatworks Labs

`PassBuffer`, `GLState.h`, `Diag`, the About block, the harness plumbing,
`tools/sweep.py`, `tools/verify.sh`, `tools/mutate.sh`, `tools/glslc.sh`, the
workflows and `scripts/release-lib.sh`; the host-clock unit vote and the
two-registration shape from isohypse.

## Method

Described in books and papers, not copied from anyone's source:

- Lambert diffuse shading; heightfield shadows by horizon marching; the visible
  fraction of a disc light source cut by a straight horizon (the circular
  segment area).
- Logarithmic spirals, Archimedean spirals and polygon distance functions as
  band coordinates; value noise with an analytic gradient.
- Rec. 709 luma; separable Gaussian blur; a one-pole low-pass filter.
- The look -- shaded paper bands, curved fan blades, stacked cut-paper layers --
  after a style common in ISF shader demos; no shader source was consulted.

## Getting this wrong

If your work is here and the description is inaccurate, the licence is wrong, or
you would rather not be listed -- open an issue and it will be fixed.
