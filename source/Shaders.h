#pragma once

#include <initializer_list>
#include <string>

/**
    The passes, as GLSL source.

    The source is one pass. The fragment shader evaluates the folded sheet in
    closed form wherever it is asked: the band coordinate s and its gradient
    (`layoutBand`), the strip's profile and its slope (`profile`), the lamp's
    Lambert term on the exact normal, and the shadow, by a march that reads the
    height function itself (`visibility`). Four samples a pixel.

    The Over is the same shader with `FANFOLD_OVER` defined (`kOverDefine`):
    `bandAt` then reads s from the clip's held, blurred luma instead of from
    the layout alone. Before it, three small passes make that luma:

        1. **luma**   the clip's colour, and its Rec. 709 luma in alpha, at the
                      raster, RGBA32F, mipmapped.
        2. **blur**   horizontal Gaussian of sigma Smooth, read from the mip
                      level that makes sigma three to six texels.
        3. **hold**   vertical Gaussian, then the one-pole against the last
                      frame's result: the HELD luma, ping-ponged.

    The shading, profiles, palettes, grain and motion are one text, so the two
    plugins cannot drift apart. Every piece is under 15,000 bytes (MSVC C2026).
*/
namespace fanfold::shaders
{
extern const char* const kVersion;
extern const char* const kOverDefine;
extern const char* const kQuadVertex;
extern const char* const kLibrary;
extern const char* const kSheetFragment;
extern const char* const kLumaFragment;
extern const char* const kBlurFragment;
extern const char* const kHoldFragment;

/// The sheet shader for one of the two plugins: kVersion, the define for the
/// Over, kLibrary, kSheetFragment.
std::string SheetSource( bool over );
/// A small pass: kVersion and the piece.
std::string PassSource( const char* piece );

} // namespace fanfold::shaders
