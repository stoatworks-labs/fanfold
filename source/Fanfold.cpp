#include "Fanfold.h"

#include "Diag.h"
#include "GLState.h"
#include "Shaders.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

using namespace ffglex;

namespace fanfold
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

std::string glStringOrUnknown( GLenum name )
{
	const GLubyte* value = glGetString( name );
	return value ? reinterpret_cast< const char* >( value ) : "unknown";
}

double wallSeconds()
{
	using namespace std::chrono;
	static const steady_clock::time_point start = steady_clock::now();
	return duration_cast< duration< double > >( steady_clock::now() - start ).count();
}

constexpr int kClockVotes = 4;
/// Host seconds. A bigger forward step, or any backward one, is a jump -- a
/// clip trigger or a scrub -- and no time passes across it.
constexpr double kMaxFrameDelta = 1.0;
/// Flow's phase is kept modulo 2 strips: every profile repeats in one, and
/// Alternate in two. A terrace's level only ever enters as a difference.
constexpr double kPhaseWrap = 2.0;
/// The warp lattice repeats every 256 cells (Shaders.cpp, `lattice`).
constexpr double kWarpWrap = 256.0;

double wrap( double value, double period )
{
	return value - period * std::floor( value / period );
}

//---------------------------------------------------------------------------
// The palettes, in sRGB as a designer writes them: a ramp for the strips
// (shadow, paper, highlight) and one for Alternate's odd strips. Taken by
// eye from the clip's looks; the names say which.
//---------------------------------------------------------------------------
struct Rgb
{
	float r, g, b;
};

constexpr Rgb hex( unsigned value )
{
	return { ( ( value >> 16 ) & 255 ) / 255.0f, ( ( value >> 8 ) & 255 ) / 255.0f, ( value & 255 ) / 255.0f };
}

struct Ramps
{
	Rgb shadow0, paper0, high0, shadow1, paper1, high1;
};

const Ramps kPalettes[] = {
	//Custom: filled from the colour controls.
	{ {}, {}, {}, {}, {}, {} },
	//Ember: orange strips, navy between, cream where the lamp is square on.
	{ hex( 0x121a33 ), hex( 0xe0682c ), hex( 0xfbe9c6 ), hex( 0x0a1024 ), hex( 0x25386a ), hex( 0xf1dfbe ) },
	//Plum: purple and pink.
	{ hex( 0x1d0a2b ), hex( 0x7a3c9c ), hex( 0xf7b6d2 ), hex( 0x2a0c2e ), hex( 0xdd6c9c ), hex( 0xffdbe8 ) },
	//Steel: steel blue.
	{ hex( 0x0d1721 ), hex( 0x4e7795 ), hex( 0xdce8f0 ), hex( 0x13222e ), hex( 0x90b1c7 ), hex( 0xf0f5f9 ) },
	//Lime: lime and black.
	{ hex( 0x040504 ), hex( 0xa4d82e ), hex( 0xedffb4 ), hex( 0x000000 ), hex( 0x1a1e15 ), hex( 0x5d6c38 ) },
	//Teal: teal and white.
	{ hex( 0x04282a ), hex( 0x1c8888 ), hex( 0xe8fbf6 ), hex( 0x22464a ), hex( 0xeff3ee ), hex( 0xffffff ) },
	//Mono.
	{ hex( 0x0c0c0c ), hex( 0x8a8a8a ), hex( 0xf2f2f2 ), hex( 0x191919 ), hex( 0xd8d8d8 ), hex( 0xffffff ) },
	//Gold: gold and grey.
	{ hex( 0x29230f ), hex( 0xd1a43c ), hex( 0xfff0be ), hex( 0x1e2023 ), hex( 0x888a8d ), hex( 0xe3e5e8 ) },
	//Print: the shader takes the clip's colour instead.
	{ {}, {}, {}, {}, {}, {} },
};
static_assert( sizeof( kPalettes ) / sizeof( kPalettes[ 0 ] ) == static_cast< size_t >( Palette::Count ),
               "one row per palette" );

void setInt( FFGLShader& shader, const char* name, int value )
{
	glUniform1i( glGetUniformLocation( shader.GetGLID(), name ), value );
}
void setFloat( FFGLShader& shader, const char* name, double value )
{
	glUniform1f( glGetUniformLocation( shader.GetGLID(), name ), static_cast< float >( value ) );
}
void setVec2( FFGLShader& shader, const char* name, double x, double y )
{
	glUniform2f( glGetUniformLocation( shader.GetGLID(), name ), static_cast< float >( x ), static_cast< float >( y ) );
}
void setVec3( FFGLShader& shader, const char* name, double x, double y, double z )
{
	glUniform3f( glGetUniformLocation( shader.GetGLID(), name ), static_cast< float >( x ), static_cast< float >( y ),
	             static_cast< float >( z ) );
}
void setColour( FFGLShader& shader, const char* name, Rgb c )
{
	setVec3( shader, name, c.r, c.g, c.b );
}

void bindUnit( int unit, GLuint texture )
{
	glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + unit ) );
	glBindTexture( GL_TEXTURE_2D, texture );
	glActiveTexture( GL_TEXTURE0 );
}

/// Unbind units 0 .. count-1 and leave unit 0 active: the host gets its
/// context back with none of our textures in it (crumple's unit-1 trap).
void unbindUnits( int count )
{
	for( int unit = count - 1; unit >= 0; --unit )
	{
		glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + unit ) );
		glBindTexture( GL_TEXTURE_2D, 0 );
	}
	glActiveTexture( GL_TEXTURE0 );
}

void drawInto( PassBuffer& buffer )
{
	glBindFramebuffer( GL_FRAMEBUFFER, buffer.GetGLID() );
	glViewport( 0, 0, static_cast< GLsizei >( buffer.GetWidth() ), static_cast< GLsizei >( buffer.GetHeight() ) );
}
} // namespace

int ShadowStepsFor( int height )
{
	return std::clamp( height / 24, 16, 48 );
}

static_assert( PT_COUNT - PT_ABOUT_TEXT == stoatworks::about::kParamCount,
               "the About run no longer matches StoatworksAbout.h" );

//---------------------------------------------------------------------------
FanfoldPlugin::FanfoldPlugin( bool effect ) :
	isEffect( effect ),
	hostOrder( HostOrder( effect ) )
{
	SetMinInputs( isEffect ? 1 : 0 );
	SetMaxInputs( isEffect ? 1 : 0 );
	SetTimeSupported( true );

	std::fill( std::begin( idToHost ), std::end( idToHost ), -1 );
	for( size_t i = 0; i < hostOrder.size(); ++i )
		idToHost[ hostOrder[ i ] ] = static_cast< int >( i );

	//-------------------------------------------------------------------
	// Defaults FIRST, every one, before a single declaration: the SDK's
	// instantiate sweep pushes the DECLARED defaults into every instance.
	//
	// The source: louvred blades with some curve, Ember, flowing slowly,
	// the lamp from the top left. The Over: the clip's own contours, twelve
	// strips from black to white, the same lamp and paper.
	//-------------------------------------------------------------------
	params[ PT_LAYOUT ]     = static_cast< float >( isEffect ? Layout::Lines : Layout::Blades );
	params[ PT_PROFILE ]    = static_cast< float >( Profile::Louvre );
	params[ PT_BANDS ]      = ParamFromBands( 12.0 );
	params[ PT_ANGLE ]      = ParamFromAngle( 0.0 );
	params[ PT_BLADES ]     = 14.0f;
	params[ PT_CURVE ]      = ParamFromCurve( 0.9 );
	params[ PT_ARMS ]       = 3.0f;
	params[ PT_SIDES ]      = 6.0f;
	params[ PT_AMPLITUDE ]  = ParamFromAmplitude( 0.06 );
	params[ PT_WAVELENGTH ] = ParamFromWavelength( 0.6 );
	params[ PT_CENTRE_X ]   = ParamFromCentre( 0.0 );
	params[ PT_CENTRE_Y ]   = ParamFromCentre( 0.0 );
	params[ PT_DEPTH ]      = ParamFromDepth( 0.55 );
	params[ PT_BEND ]       = 0.6f;
	params[ PT_BEVEL ]      = ParamFromBevel( 0.15 );
	params[ PT_WARP ]       = ParamFromWarp( isEffect ? 0.0 : 0.35 );
	params[ PT_WARP_SCALE ] = ParamFromWarpScale( 0.9 );
	params[ PT_ELEVATION ]  = ParamFromElevation( 32.0 );
	params[ PT_AZIMUTH ]    = ParamFromAzimuth( 125.0 );
	params[ PT_LAMP_SIZE ]  = ParamFromLampSize( 1.5 );
	params[ PT_AMBIENT ]    = 0.22f;
	params[ PT_PALETTE ]    = static_cast< float >( Palette::Ember );
	const Rgb shadow = hex( 0x1d1a2b ), paper = hex( 0xd9cbb0 ), high = hex( 0xffffff ), alt = hex( 0xb6533a );
	params[ PT_SHADOW_R ]    = shadow.r;
	params[ PT_SHADOW_G ]    = shadow.g;
	params[ PT_SHADOW_B ]    = shadow.b;
	params[ PT_PAPER_R ]     = paper.r;
	params[ PT_PAPER_G ]     = paper.g;
	params[ PT_PAPER_B ]     = paper.b;
	params[ PT_HIGHLIGHT_R ] = high.r;
	params[ PT_HIGHLIGHT_G ] = high.g;
	params[ PT_HIGHLIGHT_B ] = high.b;
	params[ PT_ALT_R ]       = alt.r;
	params[ PT_ALT_G ]       = alt.g;
	params[ PT_ALT_B ]       = alt.b;
	params[ PT_ALTERNATE ]   = 0.0f;
	params[ PT_GRAIN ]       = 0.35f;
	params[ PT_FLOW ]        = ParamFromFlow( 0.12 );
	params[ PT_SPIN ]        = ParamFromTurnRate( 0.0 );
	params[ PT_ORBIT ]       = ParamFromTurnRate( 0.0 );
	params[ PT_DRIFT ]       = 0.0f;
	params[ PT_SYNC ]        = static_cast< float >( Sync::Free );
	params[ PT_LAYOUT_MIX ]  = 0.3f;//the strips run on through the figure, not stop at it
	params[ PT_SMOOTH ]      = ParamFromSmooth( 0.012 );
	params[ PT_HOLD ]        = ParamFromHold( 0.15 );
	params[ PT_MIX ]         = 1.0f;

	auto option = [ this ]( unsigned int host, const char* name, float value, int count, auto nameOf ) {
		SetOptionParamInfo( host, name, static_cast< unsigned int >( count ), value );
		for( int i = 0; i < count; ++i )
			SetParamElementInfo( host, static_cast< unsigned int >( i ), nameOf( i ), static_cast< float >( i ) );
	};
	auto integer = [ this ]( unsigned int host, const char* name, float value, int low, int high ) {
		//Only FF_TYPE_STANDARD has its default clamped into 0..1, so an
		//integer is declared with its real default and range.
		SetParamInfo( host, name, FF_TYPE_INTEGER, value );
		SetParamRange( host, static_cast< float >( low ), static_cast< float >( high ) );
	};
	for( unsigned int host = 0; host < hostOrder.size(); ++host )
	{
		const unsigned int id = hostOrder[ host ];
		const char* name      = NameOf( id );
		switch( id )
		{
		case PT_LAYOUT: option( host, name, params[ id ], static_cast< int >( Layout::Count ), LayoutName ); break;
		case PT_PROFILE: option( host, name, params[ id ], static_cast< int >( Profile::Count ), ProfileName ); break;
		case PT_PALETTE: option( host, name, params[ id ], PaletteCount( isEffect ), PaletteName ); break;
		case PT_SYNC: option( host, name, params[ id ], static_cast< int >( Sync::Count ), SyncName ); break;
		case PT_BLADES: integer( host, name, params[ id ], kMinBlades, kMaxBlades ); break;
		case PT_ARMS: integer( host, name, params[ id ], kMinArms, kMaxArms ); break;
		case PT_SIDES: integer( host, name, params[ id ], kMinSides, kMaxSides ); break;
		case PT_SHADOW_R:
		case PT_PAPER_R:
		case PT_HIGHLIGHT_R:
		case PT_ALT_R: SetParamInfo( host, name, FF_TYPE_RED, params[ id ] ); break;
		case PT_SHADOW_G:
		case PT_PAPER_G:
		case PT_HIGHLIGHT_G:
		case PT_ALT_G: SetParamInfo( host, name, FF_TYPE_GREEN, params[ id ] ); break;
		case PT_SHADOW_B:
		case PT_PAPER_B:
		case PT_HIGHLIGHT_B:
		case PT_ALT_B: SetParamInfo( host, name, FF_TYPE_BLUE, params[ id ] ); break;
		case PT_ABOUT_TEXT: SetParamInfo( host, "About", FF_TYPE_TEXT, stoatworks::about::defaultText() ); break;
		default:
			if( id > PT_ABOUT_TEXT )
				SetParamInfo( host, stoatworks::about::buttons()[ id - PT_ABOUT_TEXT - 1 ].label, FF_TYPE_EVENT, false );
			else
				SetParamInfo( host, name, FF_TYPE_STANDARD, params[ id ] );
			break;
		}
		SetParamGroup( host, GroupOf( id ) );
	}
}

//---------------------------------------------------------------------------
FFResult FanfoldPlugin::InitGL( const FFGLViewportStruct* vp )
{
	diag::init();
	diag::info( std::string( "GL vendor=" ) + glStringOrUnknown( GL_VENDOR ) + " renderer="
	            + glStringOrUnknown( GL_RENDERER ) + " version=" + glStringOrUnknown( GL_VERSION ) );

	using namespace shaders;
	const std::string quadVertex = PassSource( kQuadVertex );
	struct Stage
	{
		FFGLShader* shader;
		std::string fragment;
		const char* name;
		bool needed;
	};
	const Stage stages[] = {
		{ &sheetShader, SheetSource( isEffect ), "sheet", true },
		{ &lumaShader, PassSource( kLumaFragment ), "luma", isEffect },
		{ &blurShader, PassSource( kBlurFragment ), "blur", isEffect },
		{ &holdShader, PassSource( kHoldFragment ), "hold", isEffect },
	};
	for( const Stage& stage : stages )
	{
		if( !stage.needed || stage.shader->Compile( quadVertex.c_str(), stage.fragment.c_str() ) )
			continue;
		diag::error( std::string( "the " ) + stage.name + " shader failed to compile - the plugin will do nothing" );
		FFGLLog::LogToHost( "Fanfold: shader failed to compile" );
		DeInitGL();
		return FF_FAIL;
	}
	if( !quad.Initialise() )
	{
		diag::error( "quad geometry failed to initialise" );
		DeInitGL();
		return FF_FAIL;
	}
	heldValid = false;
	diag::info( isEffect ? "initialised (Over)" : "initialised (source)" );
	return CFFGLPlugin::InitGL( vp );
}

//---------------------------------------------------------------------------
void FanfoldPlugin::UpdateClock()
{
	const double wallNow = wallSeconds();
	if( wallStart < 0.0 )
		wallStart = wallNow;
	const double raw = hostTime;

	//Resolume sends milliseconds through SetTime and harnesses send seconds:
	//vote on the unit against the wall clock (rosette's code, via isohypse),
	//and run on the wall clock until it is settled.
	if( clockScale == 0.0 && raw >= 0.0 && lastRawTime >= 0.0 && lastWallTime >= 0.0 )
	{
		const double hostDelta = raw - lastRawTime;
		const double wallDelta = wallNow - lastWallTime;
		if( hostDelta > 0.0 && wallDelta >= 0.0005 )
		{
			const double ratio = hostDelta / wallDelta;
			if( ratio > 0.1 && ratio < 10.0 )
				++secondsVotes;
			else if( ratio > 100.0 && ratio < 10000.0 )
				++millisVotes;
			if( secondsVotes >= kClockVotes || millisVotes >= kClockVotes )
			{
				clockScale  = millisVotes > secondsVotes ? 0.001 : 1.0;
				settledJump = true;
				diag::info( clockScale < 1.0 ? "host clock is in milliseconds" : "host clock is in seconds" );
			}
		}
	}
	if( raw >= 0.0 )
		lastRawTime = raw;
	lastWallTime = wallNow;
	now          = ( raw >= 0.0 && clockScale != 0.0 ) ? raw * clockScale : wallNow - wallStart;
}

//---------------------------------------------------------------------------
FFResult FanfoldPlugin::ProcessOpenGL( ProcessOpenGLStruct* pgl )
{
	if( pgl == nullptr || !sheetShader.IsReady() )
		return FF_FAIL;
	const FFGLTextureStruct* input = nullptr;
	if( isEffect )
	{
		if( pgl->numInputTextures < 1 || pgl->inputTextures[ 0 ] == nullptr )
			return FF_FAIL;
		input = pgl->inputTextures[ 0 ];
	}

	ScopedGLState restore;
	const GLint* hostViewport = restore.saved.viewport;
	const int width           = input ? static_cast< int >( input->Width ) : hostViewport[ 2 ];
	const int height          = input ? static_cast< int >( input->Height ) : hostViewport[ 3 ];
	if( width <= 0 || height <= 0 )
		return FF_FAIL;
	glDisable( GL_BLEND );

	//-------------------------------------------------------------------
	// Time: the host's, as real elapsed seconds, frame to frame, in double.
	//-------------------------------------------------------------------
	UpdateClock();
	if( settledJump )
	{
		lastNow     = -1.0;
		settledJump = false;
	}
	double dt = 0.0;
	if( lastNow >= 0.0 )
	{
		const double step = now - lastNow;
		if( step >= 0.0 && step <= kMaxFrameDelta )
			dt = step;
	}
	lastNow = now;

	const bool resized = lastWidth != 0 && ( width != lastWidth || height != lastHeight );
	lastWidth          = width;
	lastHeight         = height;
	if( resized && ( testFlags & kTestResetOnResize ) != 0 )
		flowPhase = flowTotal = 0.0;

	//-------------------------------------------------------------------
	// Motion. Free integrates each rate over dt, so a rate change never
	// jumps; Beats sets Flow's phase from the host's beats, so it lands on
	// the grid (and does jump when the rate changes: that is its contract).
	//-------------------------------------------------------------------
	const double flowRate = FlowFromParam( params[ PT_FLOW ] );
	const Sync sync = static_cast< Sync >( OptionIndex( params[ PT_SYNC ], static_cast< int >( Sync::Count ) ) );
	ownBeats += dt * ( beatSeen ? hostBpm : 120.0 ) / 60.0;
	if( ( testFlags & kTestFloatClock ) != 0 )
	{
		//The bug the fleet keeps meeting: a phase from the absolute clock,
		//in float.
		const float t = static_cast< float >( now );
		flowPhase     = std::fmod( t * static_cast< float >( flowRate ), 2.0f );
	}
	else if( sync == Sync::Beats )
	{
		const double beats = beatSeen ? 4.0 * ( barsCounted + hostBarPhase ) : ownBeats;
		flowPhase          = wrap( flowRate * wrap( beats, 2520.0 ), kPhaseWrap );
	}
	else
	{
		flowPhase = wrap( flowPhase + dt * flowRate, kPhaseWrap );
		flowTotal += dt * flowRate;
	}
	spinAngle  = wrap( spinAngle + dt * TurnRateFromParam( params[ PT_SPIN ] ), 360.0 );
	orbitAngle = wrap( orbitAngle + dt * TurnRateFromParam( params[ PT_ORBIT ] ), 360.0 );
	const double drift = dt * DriftFromParam( params[ PT_DRIFT ] );
	warpX              = wrap( warpX + 0.8 * drift, kWarpWrap );
	warpY              = wrap( warpY + 0.6 * drift, kWarpWrap );

	const double turn      = wrap( AngleFromParam( params[ PT_ANGLE ] ) + spinAngle, 360.0 );
	const double azimuth   = wrap( AzimuthFromParam( params[ PT_AZIMUTH ] ) + orbitAngle, 360.0 );
	const double elevation = ElevationFromParam( params[ PT_ELEVATION ] );
	const double lampSize  = std::min( LampSizeFromParam( params[ PT_LAMP_SIZE ] ), elevation - 1.0 );
	const double e = elevation * kPi / 180.0, a = azimuth * kPi / 180.0;
	const int steps = ShadowStepsFor( height );

	FrameState state;
	state.phase       = flowPhase;
	state.flowTotal   = flowTotal;
	state.layoutTurn  = turn;
	state.azimuth     = azimuth;
	state.warpX       = warpX;
	state.warpY       = warpY;
	state.shadowSteps = steps;
	state.width       = width;
	state.height      = height;

	//-------------------------------------------------------------------
	// The Over: the clip's luma, blurred at Smooth and held. Every buffer is
	// allocated before anything is bound (the SDK's scoped bindings clear
	// what they touch).
	//-------------------------------------------------------------------
	const int palette = OptionIndex( params[ PT_PALETTE ], PaletteCount( isEffect ) );
	if( isEffect )
	{
		const double sigmaPx = SmoothFromParam( params[ PT_SMOOTH ] ) * height;
		int lod              = 0;
		if( sigmaPx >= 6.0 )
			lod = static_cast< int >( std::floor( std::log2( sigmaPx / 3.0 ) ) );
		const double sigma = sigmaPx / std::ldexp( 1.0, lod );
		const int radius   = sigma < 0.25 ? 0 : static_cast< int >( std::ceil( 3.0 * sigma ) );
		const int hw = std::max( 1, width >> lod ), hh = std::max( 1, height >> lod );

		const int next = 1 - heldCurrent;
		if( !luma.Ensure( hw, hh, GL_RGBA32F, PassBuffer::Sampling::Linear )
		    || !blurred.Ensure( hw, hh, GL_RGBA32F, PassBuffer::Sampling::Linear )
		    || !held[ next ].Ensure( hw, hh, GL_RGBA32F, PassBuffer::Sampling::Linear ) )
			return FF_FAIL;
		const bool heldResized = static_cast< int >( held[ heldCurrent ].GetWidth() ) != hw
		                         || static_cast< int >( held[ heldCurrent ].GetHeight() ) != hh;
		if( heldResized && ( testFlags & kTestClearOnResize ) != 0 )
			heldValid = false;

		const double tau   = HoldFromParam( params[ PT_HOLD ] );
		const double alpha = !heldValid || tau <= 0.0 ? 1.0 : 1.0 - std::exp( -dt / tau );
		const float maxU   = input->HardwareWidth > 0 ? static_cast< float >( input->Width ) / input->HardwareWidth : 1.0f;
		const float maxV   = input->HardwareHeight > 0 ? static_cast< float >( input->Height ) / input->HardwareHeight : 1.0f;

		drawInto( luma );
		{
			ScopedShaderBinding bind( lumaShader.GetGLID() );
			bindUnit( 0, input->Handle );
			setInt( lumaShader, "ClipIn", 0 );
			setVec2( lumaShader, "ClipMaxUV", maxU, maxV );
			//A box of 2^lod clip texels, read 2x2 at a time: the mean that
			//mipmapping would give, without glGenerateMipmap's cost on a
			//32-bit float texture (18 ms a frame at 4K, measured).
			const int box = lod > 0 ? 1 << ( lod - 1 ) : 0;
			setInt( lumaShader, "Box", box );
			setVec2( lumaShader, "ClipTexel", maxU / std::max( 1u, input->Width ), maxV / std::max( 1u, input->Height ) );
			quad.Draw();
			unbindUnits( 1 );
		}

		drawInto( blurred );
		{
			ScopedShaderBinding bind( blurShader.GetGLID() );
			bindUnit( 0, luma.TextureID() );
			setInt( blurShader, "Source", 0 );
			setFloat( blurShader, "Lod", 0.0 );
			setVec2( blurShader, "Step", 1.0 / hw, 0.0 );
			setInt( blurShader, "Radius", radius );
			setFloat( blurShader, "Sigma", std::max( sigma, 1.0e-3 ) );
			quad.Draw();
			unbindUnits( 1 );
		}

		//The previous held luma is read by uv: after a resize it is
		//resampled into the new size, never thrown away.
		drawInto( held[ next ] );
		{
			ScopedShaderBinding bind( holdShader.GetGLID() );
			bindUnit( 0, blurred.TextureID() );
			bindUnit( 1, held[ heldCurrent ].IsValid() ? held[ heldCurrent ].TextureID() : blurred.TextureID() );
			setInt( holdShader, "Source", 0 );
			setInt( holdShader, "Previous", 1 );
			setVec2( holdShader, "Step", 0.0, 1.0 / hh );
			setInt( holdShader, "Radius", radius );
			setFloat( holdShader, "Sigma", std::max( sigma, 1.0e-3 ) );
			setFloat( holdShader, "Alpha", alpha );
			quad.Draw();
			unbindUnits( 2 );
		}
		heldCurrent = next;
		heldValid   = true;

		state.heldWidth   = hw;
		state.heldHeight  = hh;
		state.lod         = lod;
		state.radius      = radius;
		state.sigmaTexels = sigma;
		state.alpha       = alpha;
	}
	frameState = state;

	//-------------------------------------------------------------------
	// The sheet, into the host's framebuffer.
	//-------------------------------------------------------------------
	glBindFramebuffer( GL_FRAMEBUFFER, pgl->HostFBO );
	glViewport( hostViewport[ 0 ], hostViewport[ 1 ], hostViewport[ 2 ], hostViewport[ 3 ] );
	{
		ScopedShaderBinding bind( sheetShader.GetGLID() );
		FFGLShader& s = sheetShader;
		setVec2( s, "Raster", width, height );
		setVec2( s, "ViewOrigin", hostViewport[ 0 ], hostViewport[ 1 ] );
		setInt( s, "Layout", OptionIndex( params[ PT_LAYOUT ], static_cast< int >( Layout::Count ) ) );
		setInt( s, "Profile", OptionIndex( params[ PT_PROFILE ], static_cast< int >( Profile::Count ) ) );
		setFloat( s, "Bands", BandsFromParam( params[ PT_BANDS ] ) );
		setFloat( s, "LayoutTurn", turn * kPi / 180.0 );
		setFloat( s, "BladeCount", std::clamp( static_cast< int >( std::lround( params[ PT_BLADES ] ) ), kMinBlades, kMaxBlades ) );
		setFloat( s, "CurveTan", CurveFromParam( params[ PT_CURVE ] ) );
		setFloat( s, "ArmCount", std::clamp( static_cast< int >( std::lround( params[ PT_ARMS ] ) ), kMinArms, kMaxArms ) );
		setFloat( s, "SideCount", std::clamp( static_cast< int >( std::lround( params[ PT_SIDES ] ) ), kMinSides, kMaxSides ) );
		setFloat( s, "Amplitude", AmplitudeFromParam( params[ PT_AMPLITUDE ] ) );
		setFloat( s, "Wavelength", WavelengthFromParam( params[ PT_WAVELENGTH ] ) );
		setVec2( s, "Centre", CentreFromParam( params[ PT_CENTRE_X ] ), CentreFromParam( params[ PT_CENTRE_Y ] ) );
		setFloat( s, "Depth", DepthFromParam( params[ PT_DEPTH ] ) );
		setFloat( s, "Bend", BendFromParam( params[ PT_BEND ] ) );
		setFloat( s, "Bevel", BevelFromParam( params[ PT_BEVEL ] ) );
		setFloat( s, "WarpAmount", WarpFromParam( params[ PT_WARP ] ) );
		setFloat( s, "WarpScale", WarpScaleFromParam( params[ PT_WARP_SCALE ] ) );
		setVec2( s, "WarpOffset", warpX, warpY );
		setFloat( s, "Phase", flowPhase );

		setVec3( s, "Lamp", std::cos( e ) * std::cos( a ), std::cos( e ) * std::sin( a ), std::sin( e ) );
		setFloat( s, "LampElevation", e );
		setFloat( s, "LampSize", std::max( lampSize, 0.0 ) * kPi / 180.0 );
		setFloat( s, "Ambient", std::clamp( params[ PT_AMBIENT ], 0.0f, 1.0f ) );
		setInt( s, "ShadowSteps", steps );
		setFloat( s, "ReachStrips", kReachStrips );

		Ramps r = kPalettes[ palette ];
		if( palette == static_cast< int >( Palette::Custom ) )
		{
			auto colour = [ this ]( unsigned int red ) {
				return Rgb { std::clamp( params[ red ], 0.0f, 1.0f ), std::clamp( params[ red + 1 ], 0.0f, 1.0f ),
					         std::clamp( params[ red + 2 ], 0.0f, 1.0f ) };
			};
			r = { colour( PT_SHADOW_R ), colour( PT_PAPER_R ), colour( PT_HIGHLIGHT_R ),
				  colour( PT_SHADOW_R ), colour( PT_ALT_R ), colour( PT_HIGHLIGHT_R ) };
		}
		setColour( s, "Shadow0", r.shadow0 );
		setColour( s, "Paper0", r.paper0 );
		setColour( s, "High0", r.high0 );
		setColour( s, "Shadow1", r.shadow1 );
		setColour( s, "Paper1", r.paper1 );
		setColour( s, "High1", r.high1 );
		setFloat( s, "Alternate", std::clamp( params[ PT_ALTERNATE ], 0.0f, 1.0f ) );
		setFloat( s, "Grain", std::clamp( params[ PT_GRAIN ], 0.0f, 1.0f ) );
		setInt( s, "TestView", testView );

		if( isEffect )
		{
			const float maxU = input->HardwareWidth > 0 ? static_cast< float >( input->Width ) / input->HardwareWidth : 1.0f;
			const float maxV = input->HardwareHeight > 0 ? static_cast< float >( input->Height ) / input->HardwareHeight : 1.0f;
			bindUnit( 0, held[ heldCurrent ].TextureID() );
			bindUnit( 1, input->Handle );
			setInt( s, "Held", 0 );
			setInt( s, "ClipIn", 1 );
			setVec2( s, "HeldTexel", 1.0 / state.heldWidth, 1.0 / state.heldHeight );
			setVec2( s, "ClipMaxUV", maxU, maxV );
			setFloat( s, "LayoutMix", LayoutMixFromParam( params[ PT_LAYOUT_MIX ] ) );
			setFloat( s, "MixAmount", std::clamp( params[ PT_MIX ], 0.0f, 1.0f ) );
			setInt( s, "PrintMode", palette == static_cast< int >( Palette::Print ) ? 1 : 0 );
		}
		quad.Draw();
		if( isEffect )
			unbindUnits( 2 );
	}
	return FF_SUCCESS;
}

//---------------------------------------------------------------------------
FFResult FanfoldPlugin::DeInitGL()
{
	for( FFGLShader* shader : { &sheetShader, &lumaShader, &blurShader, &holdShader } )
		shader->FreeGLResources();
	quad.Release();
	for( PassBuffer* buffer : { &luma, &blurred, &held[ 0 ], &held[ 1 ] } )
		buffer->Destroy();
	heldValid = false;
	return FF_SUCCESS;
}

//---------------------------------------------------------------------------
FFResult FanfoldPlugin::SetTime( double time )
{
	hostTime = time;
	return FF_SUCCESS;
}

void FanfoldPlugin::SetBeatInfo( float newBpm, float newBarPhase )
{
	CFFGLPlugin::SetBeatInfo( newBpm, newBarPhase );
	if( newBpm > 0.0f )
	{
		beatSeen = true;
		hostBpm  = newBpm;
	}
	const double phase = std::clamp( static_cast< double >( newBarPhase ), 0.0, 1.0 );
	//The phase wraps at every downbeat: a fall of more than half a bar is
	//one, a small step back is the host's jitter.
	if( lastBarPhase >= 0.0 && phase < lastBarPhase - 0.5 )
		barsCounted += 1.0;
	lastBarPhase = phase;
	hostBarPhase = phase;
}

char* FanfoldPlugin::GetTextParameter( unsigned int index )
{
	if( index < hostOrder.size() && hostOrder[ index ] == PT_ABOUT_TEXT )
	{
		static const std::string text = stoatworks::about::textParam( 0 );
		return const_cast< char* >( text.c_str() );
	}
	return CFFGLPlugin::GetTextParameter( index );
}

FFResult FanfoldPlugin::SetTextParameter( unsigned int index, const char* value )
{
	if( index < hostOrder.size() && hostOrder[ index ] == PT_ABOUT_TEXT )
		return FF_SUCCESS;
	return CFFGLPlugin::SetTextParameter( index, value );
}

char* FanfoldPlugin::GetParameterDisplay( unsigned int index )
{
	//Never CFFGLPlugin's: it dereferences the host pointer, which an offline
	//harness does not have.
	if( index >= hostOrder.size() )
		return nullptr;
	const unsigned int id = hostOrder[ index ];
	if( id == PT_ABOUT_TEXT )
		return GetTextParameter( index );
	displayValue = DisplayOf( id, params[ id ] );
	if( displayValue.empty() )
	{
		char buffer[ 32 ] = {};
		std::snprintf( buffer, sizeof( buffer ), "%.4g", params[ id ] );
		displayValue = buffer;
	}
	return displayValue.data();
}

FFResult FanfoldPlugin::SetFloatParameter( unsigned int index, float value )
{
	if( index >= hostOrder.size() )
		return FF_FAIL;
	const unsigned int id = hostOrder[ index ];
	if( id >= PT_ABOUT_TEXT )
		return stoatworks::about::handleParam( id - PT_ABOUT_TEXT, value ) ? FF_SUCCESS : FF_FAIL;
	params[ id ] = value;
	return FF_SUCCESS;
}

float FanfoldPlugin::GetFloatParameter( unsigned int index )
{
	return index < hostOrder.size() ? params[ hostOrder[ index ] ] : 0.0f;
}

void FanfoldPlugin::SetById( unsigned int id, float value )
{
	const int host = HostIndexOf( id );
	if( host >= 0 )
		SetFloatParameter( static_cast< unsigned int >( host ), value );
}

} // namespace fanfold
