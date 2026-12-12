#pragma once

#include "StoatworksAboutLinks.h"

#include <string>
#include <vector>

/**
    The host's parameters, and what they mean in the sheet's units.

    Every ranged parameter the host sees is 0..1, because `SetParamInfo` clamps
    an `FF_TYPE_STANDARD` default into 0..1 before `SetParamRange` could widen
    it. The conversions live in Controls.cpp, one function per control, and
    both plugins use the same ones: a control the source and the Over share has
    the same name and means the same thing in both. Option parameters hold the
    element's index (an option's range reads back 0..1 whatever its count, so
    nothing here trusts the range); Blades, Arms and Sides are real integers
    (`FF_TYPE_INTEGER`, which the SDK does not clamp).

    Units. A LENGTH is a fraction of the frame height, measured from the
    frame's centre with y up, so the same settings fold the same sheet at 720p
    and at 4K. A STRIP is one band of the folded sheet: the band coordinate s
    counts them. A SLOPE is a height over a length, so Depth is the tangent of
    a face's tilt.
*/
namespace fanfold
{
/**
    Every control either plugin has, by what it is -- NOT by the index a host
    sees. Each plugin declares its own subset, densely, in the order of
    `HostOrder()`, with the About block LAST in both.

    Resolume stores a saved parameter by NAME (fleet-notes,
    reference_resolume_param_surface), so the order here may change; a NAME
    may not. Option ELEMENTS are stored by index and are append-only.
*/
enum ParamId : unsigned int
{
	// -- Fold ----------------------------------------------------------------
	PT_LAYOUT = 0,
	PT_PROFILE,
	PT_BANDS,
	PT_ANGLE,
	PT_BLADES,
	PT_CURVE,
	PT_ARMS,
	PT_SIDES,
	PT_AMPLITUDE,
	PT_WAVELENGTH,
	PT_CENTRE_X,
	PT_CENTRE_Y,

	// -- Relief --------------------------------------------------------------
	PT_DEPTH,
	PT_BEND,
	PT_BEVEL,
	PT_WARP,
	PT_WARP_SCALE,

	// -- Lamp ----------------------------------------------------------------
	PT_ELEVATION,
	PT_AZIMUTH,
	PT_LAMP_SIZE,
	PT_AMBIENT,

	// -- Paper ---------------------------------------------------------------
	PT_PALETTE,
	PT_SHADOW_R,
	PT_SHADOW_G,
	PT_SHADOW_B,
	PT_PAPER_R,
	PT_PAPER_G,
	PT_PAPER_B,
	PT_HIGHLIGHT_R,
	PT_HIGHLIGHT_G,
	PT_HIGHLIGHT_B,
	PT_ALT_R,
	PT_ALT_G,
	PT_ALT_B,
	PT_ALTERNATE,
	PT_GRAIN,

	// -- Motion --------------------------------------------------------------
	PT_FLOW,
	PT_SPIN,
	PT_ORBIT,
	PT_DRIFT,
	PT_SYNC,

	// -- Camera (Over only) --------------------------------------------------
	PT_LAYOUT_MIX,
	PT_SMOOTH,
	PT_HOLD,
	PT_MIX,

	// -- The Stoatworks About block: a text line, then one button per link.
	PT_ABOUT_TEXT,
	PT_COUNT = PT_ABOUT_TEXT + 1 + stoatworks::about::kButtonCount
};

/// The ids a plugin declares, in the order the host sees them.
const std::vector< unsigned int >& HostOrder( bool effect );
const char* GroupOf( unsigned int id );
const char* NameOf( unsigned int id );

//---------------------------------------------------------------------------
// The options. Append-only: a composition stores the element's index.
//---------------------------------------------------------------------------
enum class Layout
{
	Lines = 0,///< s = x / lambda along Angle
	Rings,    ///< s = r / lambda
	Blades,   ///< s = Blades (theta + Curve ln( r / r0 )) / 2 pi
	Spiral,   ///< s = r / lambda + Arms theta / 2 pi
	Waves,    ///< Lines, displaced by a sinusoid across them
	Polygon,  ///< s = the n-gon's own distance / lambda
	Count
};
const char* LayoutName( int index );

enum class Profile
{
	Concertina = 0,///< a triangle: ridge mid-strip, valleys at the scores
	Louvre,        ///< a ramp, then a wall down at the score
	Curl,          ///< flat, rolled up at the trailing edge on an arc
	Terrace,       ///< each strip a step higher than the last, bevelled
	Count
};
const char* ProfileName( int index );

enum class Palette
{
	Custom = 0,
	Ember,///< navy, orange, cream
	Plum, ///< purple and pink
	Steel,///< steel blue
	Lime, ///< lime and black
	Teal, ///< teal and white
	Mono,
	Gold, ///< gold and grey
	Print,///< the Over only: the clip's own colour, blurred, is the paper
	Count
};
/// The source lists every palette but Print; the Over lists them all.
int PaletteCount( bool effect );
const char* PaletteName( int index );

enum class Sync
{
	Free = 0,///< Flow is strips a second
	Beats,   ///< Flow is strips a beat, on the host's tempo and beat phase
	Count
};
const char* SyncName( int index );

int OptionIndex( float value, int count );

//---------------------------------------------------------------------------
// The mappings. Each Param... is the inverse of its ...FromParam, for the
// defaults and the harness.
//---------------------------------------------------------------------------

/// Bands: strips per frame height, 2 to 60, geometrically. In the Over it is
/// the strips from black to white of the clip.
double BandsFromParam( float v );
float ParamFromBands( double bands );
/// Angle: 0 to 360 degrees, the layout's turn.
double AngleFromParam( float v );
float ParamFromAngle( double degrees );
/// Curve: the tangent of a blade's sweep against the radius, -3 to +3.
double CurveFromParam( float v );
float ParamFromCurve( double curve );
constexpr int kMinBlades = 1, kMaxBlades = 48;
constexpr int kMinArms = 1, kMaxArms = 12;
constexpr int kMinSides = 3, kMaxSides = 12;
/// Amplitude (Waves): 0 to 0.3 frame heights.
double AmplitudeFromParam( float v );
float ParamFromAmplitude( double height );
/// Wavelength (Waves): 0.05 to 2 frame heights, geometrically.
double WavelengthFromParam( float v );
float ParamFromWavelength( double height );
/// Centre X, Centre Y: -1 to +1 frame heights from the frame's centre.
double CentreFromParam( float v );
float ParamFromCentre( double offset );

/// Depth: the slope of a strip's face, 0 to 3 (tangent of its tilt).
double DepthFromParam( float v );
float ParamFromDepth( double slope );
/// Bend (Curl): the roll's arc as a fraction of the strip, 0 to 1.
double BendFromParam( float v );
/// Bevel (Terrace): the rounded edge as a fraction of the strip, 0 to 0.5.
double BevelFromParam( float v );
float ParamFromBevel( double fraction );
/// Warp: strips of low-frequency displacement, 0 to 4.
double WarpFromParam( float v );
float ParamFromWarp( double strips );
/// Warp Scale: the warp field's feature size, 0.1 to 3 frame heights,
/// geometrically.
double WarpScaleFromParam( float v );
float ParamFromWarpScale( double height );

/// Elevation: the lamp above the sheet, 5 to 85 degrees.
double ElevationFromParam( float v );
float ParamFromElevation( double degrees );
/// Azimuth: 0 to 360 degrees; 0 is a lamp to the right, 90 above.
double AzimuthFromParam( float v );
float ParamFromAzimuth( double degrees );
/// Lamp Size: the lamp's angular radius, 0 to 20 degrees. 0 is a point lamp
/// and a hard shadow. Held at least a degree below the Elevation.
double LampSizeFromParam( float v );
float ParamFromLampSize( double degrees );

/// Flow: -4 to +4 strips a second (or a beat), squared either side of the
/// middle so the slow end has room.
double FlowFromParam( float v );
float ParamFromFlow( double strips );
/// Spin and Orbit: -90 to +90 degrees a second, squared either side.
double TurnRateFromParam( float v );
float ParamFromTurnRate( double degreesPerSecond );
/// Drift: the warp field's speed, 0 to 0.5 of its feature size a second.
double DriftFromParam( float v );

/// Layout Mix (Over): how much of the layout's s is added to the clip's, 0
/// to 1.
double LayoutMixFromParam( float v );
/// Smooth (Over): the Gaussian blur's sigma, 0 to 0.05 frame heights.
double SmoothFromParam( float v );
float ParamFromSmooth( double sigma );
/// Hold (Over): the one-pole's time constant, 0 to 2 seconds, squared.
double HoldFromParam( float v );
float ParamFromHold( double seconds );

/// What the host shows in the slider instead of a bare 0..1, where the value
/// has a unit. Empty when it has none.
std::string DisplayOf( unsigned int id, float value );

} // namespace fanfold
