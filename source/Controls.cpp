#include "Controls.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fanfold
{
namespace
{
double clamp01( float v )
{
	return std::clamp( static_cast< double >( v ), 0.0, 1.0 );
}
double linear( float v, double low, double high )
{
	return low + ( high - low ) * clamp01( v );
}
float unlinear( double x, double low, double high )
{
	return static_cast< float >( std::clamp( ( x - low ) / ( high - low ), 0.0, 1.0 ) );
}
double geometric( float v, double low, double high )
{
	return low * std::pow( high / low, clamp01( v ) );
}
float ungeometric( double x, double low, double high )
{
	return static_cast< float >( std::clamp( std::log( x / low ) / std::log( high / low ), 0.0, 1.0 ) );
}
/// Signed, squared either side of the middle: -top at 0, 0 at 0.5, +top at 1.
double signedSquare( float v, double top )
{
	const double x = 2.0 * clamp01( v ) - 1.0;
	return top * x * std::fabs( x );
}
float unsignedSquare( double rate, double top )
{
	const double x = std::clamp( rate / top, -1.0, 1.0 );
	const double r = x < 0.0 ? -std::sqrt( -x ) : std::sqrt( x );
	return static_cast< float >( 0.5 + 0.5 * r );
}
} // namespace

const std::vector< unsigned int >& HostOrder( bool effect )
{
	auto build = []( bool over ) {
		std::vector< unsigned int > order;
		for( unsigned int id = PT_LAYOUT; id <= PT_SYNC; ++id )
			order.push_back( id );
		if( over )
			order.insert( order.end(), { PT_LAYOUT_MIX, PT_SMOOTH, PT_HOLD, PT_MIX } );
		for( unsigned int id = PT_ABOUT_TEXT; id < PT_COUNT; ++id )
			order.push_back( id );
		return order;
	};
	static const std::vector< unsigned int > source = build( false ), over = build( true );
	return effect ? over : source;
}

const char* GroupOf( unsigned int id )
{
	if( id <= PT_CENTRE_Y )
		return "Fold";
	if( id <= PT_WARP_SCALE )
		return "Relief";
	if( id <= PT_AMBIENT )
		return "Lamp";
	if( id <= PT_GRAIN )
		return "Paper";
	if( id <= PT_SYNC )
		return "Motion";
	if( id <= PT_MIX )
		return "Camera";
	return "About";
}

const char* NameOf( unsigned int id )
{
	switch( id )
	{
	case PT_LAYOUT: return "Layout";
	case PT_PROFILE: return "Profile";
	case PT_BANDS: return "Bands";
	case PT_ANGLE: return "Angle";
	case PT_BLADES: return "Blades";
	case PT_CURVE: return "Curve";
	case PT_ARMS: return "Arms";
	case PT_SIDES: return "Sides";
	case PT_AMPLITUDE: return "Amplitude";
	case PT_WAVELENGTH: return "Wavelength";
	case PT_CENTRE_X: return "Centre X";
	case PT_CENTRE_Y: return "Centre Y";
	case PT_DEPTH: return "Depth";
	case PT_BEND: return "Bend";
	case PT_BEVEL: return "Bevel";
	case PT_WARP: return "Warp";
	case PT_WARP_SCALE: return "Warp Scale";
	case PT_ELEVATION: return "Elevation";
	case PT_AZIMUTH: return "Azimuth";
	case PT_LAMP_SIZE: return "Lamp Size";
	case PT_AMBIENT: return "Ambient";
	case PT_PALETTE: return "Palette";
	//A colour is three parameters, red first; the host draws one swatch and
	//names it after the red. The fleet names the other two Name_Green and
	//Name_Blue. Every one of these is within the sixteen characters.
	case PT_SHADOW_R: return "Shadow";
	case PT_SHADOW_G: return "Shadow_Green";
	case PT_SHADOW_B: return "Shadow_Blue";
	case PT_PAPER_R: return "Paper";
	case PT_PAPER_G: return "Paper_Green";
	case PT_PAPER_B: return "Paper_Blue";
	case PT_HIGHLIGHT_R: return "Highlight";
	case PT_HIGHLIGHT_G: return "Highlight_Green";
	case PT_HIGHLIGHT_B: return "Highlight_Blue";
	case PT_ALT_R: return "Alt Paper";
	case PT_ALT_G: return "Alt Paper_Green";
	case PT_ALT_B: return "Alt Paper_Blue";
	case PT_ALTERNATE: return "Alternate";
	case PT_GRAIN: return "Grain";
	case PT_FLOW: return "Flow";
	case PT_SPIN: return "Spin";
	case PT_ORBIT: return "Orbit";
	case PT_DRIFT: return "Drift";
	case PT_SYNC: return "Sync";
	case PT_LAYOUT_MIX: return "Layout Mix";
	case PT_SMOOTH: return "Smooth";
	case PT_HOLD: return "Hold";
	case PT_MIX: return "Mix";
	default: return "?";
	}
}

const char* LayoutName( int index )
{
	static const char* const names[] = { "Lines", "Rings", "Blades", "Spiral", "Waves", "Polygon" };
	return names[ std::clamp( index, 0, static_cast< int >( Layout::Count ) - 1 ) ];
}

const char* ProfileName( int index )
{
	static const char* const names[] = { "Concertina", "Louvre", "Curl", "Terrace" };
	return names[ std::clamp( index, 0, static_cast< int >( Profile::Count ) - 1 ) ];
}

int PaletteCount( bool effect )
{
	return effect ? static_cast< int >( Palette::Count ) : static_cast< int >( Palette::Print );
}

const char* PaletteName( int index )
{
	static const char* const names[] = { "Custom", "Ember", "Plum", "Steel", "Lime", "Teal", "Mono", "Gold", "Print" };
	return names[ std::clamp( index, 0, static_cast< int >( Palette::Count ) - 1 ) ];
}

const char* SyncName( int index )
{
	static const char* const names[] = { "Free", "Beats" };
	return names[ std::clamp( index, 0, static_cast< int >( Sync::Count ) - 1 ) ];
}

int OptionIndex( float value, int count )
{
	return std::clamp( static_cast< int >( std::lround( value ) ), 0, count - 1 );
}

double BandsFromParam( float v ) { return geometric( v, 2.0, 60.0 ); }
float ParamFromBands( double bands ) { return ungeometric( bands, 2.0, 60.0 ); }
double AngleFromParam( float v ) { return linear( v, 0.0, 360.0 ); }
float ParamFromAngle( double degrees ) { return unlinear( degrees, 0.0, 360.0 ); }
double CurveFromParam( float v ) { return linear( v, -3.0, 3.0 ); }
float ParamFromCurve( double curve ) { return unlinear( curve, -3.0, 3.0 ); }
double AmplitudeFromParam( float v ) { return linear( v, 0.0, 0.3 ); }
float ParamFromAmplitude( double height ) { return unlinear( height, 0.0, 0.3 ); }
double WavelengthFromParam( float v ) { return geometric( v, 0.05, 2.0 ); }
float ParamFromWavelength( double height ) { return ungeometric( height, 0.05, 2.0 ); }
double CentreFromParam( float v ) { return linear( v, -1.0, 1.0 ); }
float ParamFromCentre( double offset ) { return unlinear( offset, -1.0, 1.0 ); }

double DepthFromParam( float v ) { return linear( v, 0.0, 3.0 ); }
float ParamFromDepth( double slope ) { return unlinear( slope, 0.0, 3.0 ); }
double BendFromParam( float v ) { return clamp01( v ); }
double BevelFromParam( float v ) { return linear( v, 0.0, 0.5 ); }
float ParamFromBevel( double fraction ) { return unlinear( fraction, 0.0, 0.5 ); }
double WarpFromParam( float v ) { return linear( v, 0.0, 4.0 ); }
float ParamFromWarp( double strips ) { return unlinear( strips, 0.0, 4.0 ); }
double WarpScaleFromParam( float v ) { return geometric( v, 0.1, 3.0 ); }
float ParamFromWarpScale( double height ) { return ungeometric( height, 0.1, 3.0 ); }

double ElevationFromParam( float v ) { return linear( v, 5.0, 85.0 ); }
float ParamFromElevation( double degrees ) { return unlinear( degrees, 5.0, 85.0 ); }
double AzimuthFromParam( float v ) { return linear( v, 0.0, 360.0 ); }
float ParamFromAzimuth( double degrees ) { return unlinear( degrees, 0.0, 360.0 ); }
double LampSizeFromParam( float v ) { return linear( v, 0.0, 20.0 ); }
float ParamFromLampSize( double degrees ) { return unlinear( degrees, 0.0, 20.0 ); }

double FlowFromParam( float v ) { return signedSquare( v, 4.0 ); }
float ParamFromFlow( double strips ) { return unsignedSquare( strips, 4.0 ); }
double TurnRateFromParam( float v ) { return signedSquare( v, 90.0 ); }
float ParamFromTurnRate( double degreesPerSecond ) { return unsignedSquare( degreesPerSecond, 90.0 ); }
double DriftFromParam( float v ) { return linear( v, 0.0, 0.5 ); }

double LayoutMixFromParam( float v ) { return clamp01( v ); }
double SmoothFromParam( float v ) { return linear( v, 0.0, 0.05 ); }
float ParamFromSmooth( double sigma ) { return unlinear( sigma, 0.0, 0.05 ); }
double HoldFromParam( float v ) { return 2.0 * clamp01( v ) * clamp01( v ); }
float ParamFromHold( double seconds ) { return static_cast< float >( std::sqrt( std::clamp( seconds / 2.0, 0.0, 1.0 ) ) ); }

std::string DisplayOf( unsigned int id, float v )
{
	char buffer[ 48 ] = {};
	switch( id )
	{
	case PT_BANDS: std::snprintf( buffer, sizeof( buffer ), "%.1f", BandsFromParam( v ) ); break;
	case PT_ANGLE: std::snprintf( buffer, sizeof( buffer ), "%.0f\xC2\xB0", AngleFromParam( v ) ); break;
	case PT_CURVE: std::snprintf( buffer, sizeof( buffer ), "%.2f", CurveFromParam( v ) ); break;
	case PT_DEPTH: std::snprintf( buffer, sizeof( buffer ), "%.2f", DepthFromParam( v ) ); break;
	case PT_WARP: std::snprintf( buffer, sizeof( buffer ), "%.2f strips", WarpFromParam( v ) ); break;
	case PT_ELEVATION: std::snprintf( buffer, sizeof( buffer ), "%.0f\xC2\xB0", ElevationFromParam( v ) ); break;
	case PT_AZIMUTH: std::snprintf( buffer, sizeof( buffer ), "%.0f\xC2\xB0", AzimuthFromParam( v ) ); break;
	case PT_LAMP_SIZE: std::snprintf( buffer, sizeof( buffer ), "%.1f\xC2\xB0", LampSizeFromParam( v ) ); break;
	case PT_FLOW: std::snprintf( buffer, sizeof( buffer ), "%.2f", FlowFromParam( v ) ); break;
	case PT_SPIN:
	case PT_ORBIT: std::snprintf( buffer, sizeof( buffer ), "%.1f\xC2\xB0/s", TurnRateFromParam( v ) ); break;
	case PT_HOLD: std::snprintf( buffer, sizeof( buffer ), "%.2f s", HoldFromParam( v ) ); break;
	case PT_AMPLITUDE: std::snprintf( buffer, sizeof( buffer ), "%.3f", AmplitudeFromParam( v ) ); break;
	case PT_WAVELENGTH: std::snprintf( buffer, sizeof( buffer ), "%.2f", WavelengthFromParam( v ) ); break;
	case PT_CENTRE_X:
	case PT_CENTRE_Y: std::snprintf( buffer, sizeof( buffer ), "%+.2f", CentreFromParam( v ) ); break;
	case PT_BEVEL: std::snprintf( buffer, sizeof( buffer ), "%.2f", BevelFromParam( v ) ); break;
	case PT_WARP_SCALE: std::snprintf( buffer, sizeof( buffer ), "%.2f", WarpScaleFromParam( v ) ); break;
	case PT_SMOOTH: std::snprintf( buffer, sizeof( buffer ), "%.4f", SmoothFromParam( v ) ); break;
	default: return {};
	}
	return buffer;
}

} // namespace fanfold
