/**
    fftest -- render Fanfold offline, and measure what its folded sheet does.

    It drives the REAL plugin class, through the same ProcessOpenGL a host
    calls, with the shaders the plugin compiles. A test that exercises a
    reimplementation tests the reimplementation.

        fftest --out /tmp/frame.png        the source, at its defaults
        fftest --over --out /tmp/over.png  the Over, on the harness's portrait
        fftest --list [--over]             every parameter, kind and default
        fftest --set "Layout=Rings"        by name; an option by its element's name
        fftest [--over] --pipe             raw RGBA frames in on stdin, out on stdout
        fftest [--over] --film N           N frames, raw RGBA on stdout

    `--script` is the fleet's cue format for --pipe/--film: `frame  Name  value`,
    ramped between cues (options, booleans and events step).

    The claims, the source:

        --offline   no GL: names within 16 characters and unique, the mappings
                    invert, the step count
        --flat      Depth 0: every pixel is the Paper colour, every layout
        --lambert   Concertina on Lines: each face is lit by the formula
        --shadow    Louvre on Lines: a wall's shadow is D lambda / (D + tan e)
                    long at Lamp Size 0, and its penumbra the closed form's width
        --period    scores along a scanline, and per revolution, are exact integers
        --flow      Flow f over T moves the picture f T strips
        --clock     a host clock at 5e8 ms draws what one near 0 draws
        --resize    a resize mid-run keeps the phase (and the Over's held luma)
        --state     the GL state the host hands over is the state it gets back

    The Over:

        --mix0      Mix 0 is the clip, exactly
        --ramp      a luma ramp is Lines: N strips, and the source's picture
        --still     a still clip settles to identical frames
        --hold      a step settles with the Hold time constant: 63% at tau

        --negative  every check above, against a wrong model, must FAIL
        --bench     ms a frame at 720p, 1080p and 4K, both plugins

    Every length is a fraction of the frame height. The checks that read
    pixels run at two rasters, one of them CI's 320x180.
    FFTEST_RENDERER=software runs on Apple's software renderer.
*/

#include "Controls.h"
#include "Fanfold.h"

#include <OpenGL/OpenGL.h>
#include <OpenGL/gl3.h>
#include <zlib.h>

#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace fanfold;

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kStep = 1.0 / 255.0;///< one 8-bit step, the host's output format

using Floats = std::vector< float >;
using Bytes  = std::vector< unsigned char >;

int g_failures = 0;

std::string fmt( const char* format, ... )
{
	char buffer[ 1024 ];
	va_list args;
	va_start( args, format );
	std::vsnprintf( buffer, sizeof( buffer ), format, args );
	va_end( args );
	return buffer;
}

void Check( bool condition, const std::string& message )
{
	std::printf( "  %s  %s\n", condition ? "ok  " : "FAIL", message.c_str() );
	if( !condition )
		++g_failures;
}

/**
    Deliberate errors for --negative: each makes one check score the plugin
    against a model wrong by an amount the check must be able to see. Flags
    make the PLUGIN wrong instead (Fanfold.h, TestFlag).
*/
struct Perturb
{
	double flatSlack    = 0.0;  ///< --flat expects Paper plus this
	double lampTilt     = 0.0;  ///< --lambert expects the lamp this many degrees higher
	double shadowFactor = 1.0;  ///< --shadow expects this times the closed form
	double penumbraFactor = 1.0;///< --shadow expects the penumbra this much wider
	int periodExtra     = 0;    ///< --period expects this many more scores
	double flowExtra    = 0.0;  ///< --flow expects this many strips more
	int pluginFlags     = 0;    ///< --clock, --resize: the plugin's own wrong models
	double mixSlack     = 0.0;  ///< --mix0 expects the clip plus this
	int rampExtra       = 0;    ///< --ramp expects one more strip
	double stillEarly   = 0.0;  ///< --still: if >0, compare this many tau after the change
	double holdLevel    = 0.0;  ///< --hold expects this at tau, not 1 - 1/e
};

//---------------------------------------------------------------------------
// A PNG writer. zlib ships with the OS.
//---------------------------------------------------------------------------
void putU32( Bytes& out, uint32_t value )
{
	for( int shift = 24; shift >= 0; shift -= 8 )
		out.push_back( static_cast< unsigned char >( value >> shift ) );
}

void putChunk( Bytes& out, const char* type, const Bytes& data )
{
	putU32( out, static_cast< uint32_t >( data.size() ) );
	const size_t start = out.size();
	out.insert( out.end(), type, type + 4 );
	out.insert( out.end(), data.begin(), data.end() );
	uLong crc = crc32( 0L, Z_NULL, 0 );
	crc       = crc32( crc, out.data() + start, static_cast< uInt >( 4 + data.size() ) );
	putU32( out, static_cast< uint32_t >( crc ) );
}

/// `rgba` is floats, row 0 at the BOTTOM (GL's order); the file is written
/// top row first, which is the only place anything here flips.
bool writePng( const std::string& path, int width, int height, const Floats& rgba )
{
	Bytes raw;
	raw.reserve( static_cast< size_t >( height ) * ( 1 + static_cast< size_t >( width ) * 4 ) );
	for( int y = height - 1; y >= 0; --y )
	{
		raw.push_back( 0 );
		for( int x = 0; x < width; ++x )
			for( int c = 0; c < 4; ++c )
			{
				const float v = rgba[ ( static_cast< size_t >( y ) * width + x ) * 4 + c ];
				raw.push_back( static_cast< unsigned char >( std::lround( std::clamp( v, 0.0f, 1.0f ) * 255.0f ) ) );
			}
	}
	uLongf compressedSize = compressBound( static_cast< uLong >( raw.size() ) );
	Bytes compressed( compressedSize );
	if( compress2( compressed.data(), &compressedSize, raw.data(), static_cast< uLong >( raw.size() ), 6 ) != Z_OK )
		return false;
	compressed.resize( compressedSize );

	Bytes png = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
	Bytes ihdr;
	putU32( ihdr, static_cast< uint32_t >( width ) );
	putU32( ihdr, static_cast< uint32_t >( height ) );
	ihdr.insert( ihdr.end(), { 8, 6, 0, 0, 0 } );
	putChunk( png, "IHDR", ihdr );
	putChunk( png, "IDAT", compressed );
	putChunk( png, "IEND", {} );

	FILE* file = fopen( path.c_str(), "wb" );
	if( file == nullptr )
		return false;
	const size_t written = fwrite( png.data(), 1, png.size(), file );
	fclose( file );
	return written == png.size();
}

//---------------------------------------------------------------------------
// Test pictures for the Over. Rows are y = 0 first, as GL stores them.
//---------------------------------------------------------------------------
double smoothstepd( double a, double b, double x )
{
	const double t = std::clamp( ( x - a ) / ( b - a ), 0.0, 1.0 );
	return t * t * ( 3.0 - 2.0 * t );
}

/// A portrait, synthetic: a lit head and shoulders against a graded wall, a
/// darker brow, eyes and mouth, a warm skin and a blue shirt. Smooth, like a
/// camera's picture after a little blur, with structure at three scales.
/// Alpha is 1 except a soft vignette in the corners, so Mix's alpha is seen.
Floats portrait( int width, int height, double shift = 0.0 )
{
	Floats out( static_cast< size_t >( width ) * height * 4 );
	const double aspect = static_cast< double >( width ) / height;
	for( int j = 0; j < height; ++j )
		for( int i = 0; i < width; ++i )
		{
			const double x = ( i + 0.5 ) / height - 0.5 * aspect - shift, y = ( j + 0.5 ) / height - 0.5;
			//The wall: a gradient, lighter top left.
			double r = 0.25 + 0.18 * ( 0.5 + y ) - 0.08 * x;
			double g = r * 0.95, b = r * 1.05;
			//Shoulders: a wide soft ellipse low in the frame.
			const double sx = x / 0.42, sy = ( y + 0.62 ) / 0.3;
			const double shoulders = 1.0 - smoothstepd( 0.85, 1.05, std::sqrt( sx * sx + sy * sy ) );
			//The head: an ellipse, lit from the upper left.
			const double hx = x / 0.17, hy = ( y - 0.05 ) / 0.23;
			const double hr = std::sqrt( hx * hx + hy * hy );
			const double head = 1.0 - smoothstepd( 0.9, 1.04, hr );
			const double neck = ( 1.0 - smoothstepd( 0.06, 0.08, std::fabs( x ) ) ) * ( y < -0.1 && y > -0.38 ? 1.0 : 0.0 );
			double skin = 0.55 + 0.35 * ( 1.0 - hr * hr ) - 0.25 * x - 0.1 * y;
			//Brow shadow, eyes, nose and mouth.
			auto blob = [ & ]( double cx, double cy, double rx, double ry ) {
				const double dx = ( x - cx ) / rx, dy = ( y - cy ) / ry;
				return std::exp( -( dx * dx + dy * dy ) );
			};
			skin -= 0.22 * blob( 0.0, 0.11, 0.13, 0.03 );
			skin -= 0.35 * blob( -0.06, 0.07, 0.03, 0.017 ) + 0.35 * blob( 0.06, 0.07, 0.03, 0.017 );
			skin += 0.12 * blob( 0.0, 0.01, 0.015, 0.05 );
			skin -= 0.3 * blob( 0.0, -0.09, 0.05, 0.014 );
			const double hair = smoothstepd( 0.1, 0.2, y ) * head * ( hr > 0.55 ? 1.0 : 0.0 );
			const double sr = 0.95 * skin, sg = 0.72 * skin, sb = 0.6 * skin;
			const double shirt = 0.35 - 0.3 * ( y + 0.5 );
			const double body  = std::max( shoulders, neck );
			r = r + ( shirt * 0.35 - r ) * shoulders;
			g = g + ( shirt * 0.55 - g ) * shoulders;
			b = b + ( shirt * 0.95 - b ) * shoulders;
			const double face = std::max( head, neck * ( 1.0 - shoulders ) );
			r += ( sr - r ) * face;
			g += ( sg - g ) * face;
			b += ( sb - b ) * face;
			r += ( 0.12 - r ) * hair;
			g += ( 0.08 - g ) * hair;
			b += ( 0.06 - b ) * hair;
			(void)body;
			const double corner = std::sqrt( x * x / ( aspect * aspect * 0.25 ) + y * y / 0.25 );
			const size_t o = ( static_cast< size_t >( j ) * width + i ) * 4;
			out[ o + 0 ]   = static_cast< float >( std::clamp( r, 0.0, 1.0 ) );
			out[ o + 1 ]   = static_cast< float >( std::clamp( g, 0.0, 1.0 ) );
			out[ o + 2 ]   = static_cast< float >( std::clamp( b, 0.0, 1.0 ) );
			out[ o + 3 ]   = static_cast< float >( 1.0 - 0.5 * smoothstepd( 1.1, 1.4, corner ) );
		}
	return out;
}

Floats uniformGrey( int width, int height, float value )
{
	Floats out( static_cast< size_t >( width ) * height * 4, value );
	for( size_t i = 3; i < out.size(); i += 4 )
		out[ i ] = 1.0f;
	return out;
}

/// Grey, 0 at the left edge to 1 at the right, at pixel centres: (x + 1/2) / W.
Floats lumaRamp( int width, int height )
{
	Floats out( static_cast< size_t >( width ) * height * 4 );
	for( int j = 0; j < height; ++j )
		for( int i = 0; i < width; ++i )
		{
			const size_t o = ( static_cast< size_t >( j ) * width + i ) * 4;
			const float v  = static_cast< float >( ( i + 0.5 ) / width );
			out[ o ] = out[ o + 1 ] = out[ o + 2 ] = v;
			out[ o + 3 ] = 1.0f;
		}
	return out;
}

//---------------------------------------------------------------------------
// GL plumbing.
//---------------------------------------------------------------------------
CGLContextObj createContext()
{
	const CGLPixelFormatAttribute accelerated[] = {
		kCGLPFAOpenGLProfile, static_cast< CGLPixelFormatAttribute >( kCGLOGLPVersion_GL4_Core ),
		kCGLPFAAccelerated,
		kCGLPFAColorSize, static_cast< CGLPixelFormatAttribute >( 24 ),
		kCGLPFAAlphaSize, static_cast< CGLPixelFormatAttribute >( 8 ),
		static_cast< CGLPixelFormatAttribute >( 0 )
	};
	const CGLPixelFormatAttribute generic[] = {
		kCGLPFAOpenGLProfile, static_cast< CGLPixelFormatAttribute >( kCGLOGLPVersion_GL4_Core ),
		kCGLPFARendererID, static_cast< CGLPixelFormatAttribute >( kCGLRendererGenericFloatID ),
		kCGLPFAColorSize, static_cast< CGLPixelFormatAttribute >( 24 ),
		kCGLPFAAlphaSize, static_cast< CGLPixelFormatAttribute >( 8 ),
		static_cast< CGLPixelFormatAttribute >( 0 )
	};
	const char* renderer = std::getenv( "FFTEST_RENDERER" );
	const bool software  = renderer != nullptr && std::strcmp( renderer, "software" ) == 0;
	CGLPixelFormatObj format = nullptr;
	GLint formatCount        = 0;
	if( CGLChoosePixelFormat( software ? generic : accelerated, &format, &formatCount ) != kCGLNoError || format == nullptr )
	{
		if( software || CGLChoosePixelFormat( generic, &format, &formatCount ) != kCGLNoError || format == nullptr )
			return nullptr;
	}
	CGLContextObj context = nullptr;
	const CGLError error  = CGLCreateContext( format, nullptr, &context );
	CGLDestroyPixelFormat( format );
	if( error != kCGLNoError )
		return nullptr;
	CGLSetCurrentContext( context );
	return context;
}

GLuint makeTexture( int width, int height, const float* pixels )
{
	GLuint texture = 0;
	glGenTextures( 1, &texture );
	glBindTexture( GL_TEXTURE_2D, texture );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, pixels );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glBindTexture( GL_TEXTURE_2D, 0 );
	return texture;
}

//---------------------------------------------------------------------------
// Parameters by name.
//---------------------------------------------------------------------------
struct NamedParameter
{
	std::string name;
	unsigned int index;
	unsigned int type;
	float value;
};

const char* kindName( unsigned int type )
{
	switch( type )
	{
	case FF_TYPE_BOOLEAN: return "bool";
	case FF_TYPE_EVENT: return "event";
	case FF_TYPE_RED: return "red";
	case FF_TYPE_GREEN: return "green";
	case FF_TYPE_BLUE: return "blue";
	case FF_TYPE_OPTION: return "option";
	case FF_TYPE_INTEGER: return "integer";
	case FF_TYPE_STANDARD: return "standard";
	case FF_TYPE_TEXT: return "text";
	default: return "other";
	}
}

std::vector< NamedParameter > listParameters( FanfoldPlugin& plugin )
{
	std::vector< NamedParameter > list;
	for( unsigned int i = 0; i < plugin.ParamCount(); ++i )
	{
		const char* name = plugin.GetParamName( i );
		list.push_back( { name ? name : "?", i, plugin.GetParamType( i ), plugin.GetFloatParameter( i ) } );
	}
	return list;
}

/// A --set: a number, or an option's element by name. Anything else is
/// refused, never read as 0 (polyhedral's trap).
bool applySetting( FanfoldPlugin& plugin, const std::string& assignment, std::string& error )
{
	const size_t equals = assignment.find( '=' );
	if( equals == std::string::npos )
	{
		error = "expected Name=Value";
		return false;
	}
	const std::string name  = assignment.substr( 0, equals );
	const std::string value = assignment.substr( equals + 1 );
	for( const NamedParameter& parameter : listParameters( plugin ) )
		if( parameter.name == name )
		{
			if( parameter.type == FF_TYPE_OPTION )
			{
				const unsigned int count = plugin.GetNumParamElements( parameter.index );
				for( unsigned int e = 0; e < count; ++e )
					if( value == plugin.GetParamElementName( parameter.index, e ) )
					{
						plugin.SetFloatParameter( parameter.index, static_cast< float >( e ) );
						return true;
					}
			}
			char* end       = nullptr;
			const float got = std::strtof( value.c_str(), &end );
			if( value.empty() || end == nullptr || *end != '\0' )
			{
				error = "'" + value + "' is not a number" + ( parameter.type == FF_TYPE_OPTION ? " or an option of " + name : "" );
				return false;
			}
			plugin.SetFloatParameter( parameter.index, got );
			return true;
		}
	error = "no parameter called '" + name + "'";
	return false;
}

//---------------------------------------------------------------------------
// A rig: the real plugin, a float input (the Over's), a float output, at one
// size, on a synthetic 60 fps clock in seconds (or milliseconds, for --clock).
//---------------------------------------------------------------------------
struct Rig
{
	FanfoldPlugin plugin;
	int width = 0, height = 0;
	GLuint inputTexture = 0, outputTexture = 0, outputFBO = 0;
	int frame         = 0;
	double fps        = 60.0;
	double timeOrigin = 0.0;  ///< in the host's unit
	double timeScale  = 1.0;  ///< host units a second
	bool beat         = false;///< feed a 120 BPM transport
	double bpm        = 0.0;  ///< feed a transport at this tempo (0: --beat's 120, if set)
	bool moving       = false;///< the Over's portrait sways from side to side

	ProcessOpenGLStruct process    = {};
	FFGLTextureStruct inputStruct  = {};
	FFGLTextureStruct* inputs[ 1 ] = { nullptr };

	explicit Rig( bool over ) :
		plugin( over )
	{
	}
	~Rig()
	{
		plugin.DeInitGL();
		release();
		if( inputTexture )
			glDeleteTextures( 1, &inputTexture );
	}

	void release()
	{
		if( outputFBO )
			glDeleteFramebuffers( 1, &outputFBO );
		if( outputTexture )
			glDeleteTextures( 1, &outputTexture );
		outputFBO = outputTexture = 0;
	}

	bool allocate( int w, int h )
	{
		release();
		width         = w;
		height        = h;
		outputTexture = makeTexture( width, height, nullptr );
		glGenFramebuffers( 1, &outputFBO );
		glBindFramebuffer( GL_FRAMEBUFFER, outputFBO );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, outputTexture, 0 );
		return glCheckFramebufferStatus( GL_FRAMEBUFFER ) == GL_FRAMEBUFFER_COMPLETE;
	}

	bool Init( int w, int h, const Floats* picture = nullptr )
	{
		FFGLViewportStruct viewport = {};
		viewport.width              = static_cast< FFUInt32 >( w );
		viewport.height             = static_cast< FFUInt32 >( h );
		if( plugin.InitGL( &viewport ) != FF_SUCCESS )
		{
			std::fprintf( stderr, "InitGL failed -- see the diagnostics log for which shader\n" );
			return false;
		}
		plugin.SetClockScaleForTest( 1.0 );
		if( !allocate( w, h ) )
			return false;
		if( plugin.IsEffect() )
			SetInput( picture ? *picture : portrait( w, h ), w, h );
		process.HostFBO = outputFBO;
		return true;
	}

	void SetInput( const Floats& picture, int w, int h )
	{
		if( inputTexture )
			glDeleteTextures( 1, &inputTexture );
		inputTexture      = makeTexture( w, h, picture.data() );
		inputStruct.Width = inputStruct.HardwareWidth = static_cast< FFUInt32 >( w );
		inputStruct.Height = inputStruct.HardwareHeight = static_cast< FFUInt32 >( h );
		inputStruct.Handle                              = inputTexture;
		inputs[ 0 ]                                     = &inputStruct;
		process.numInputTextures                        = 1;
		process.inputTextures                           = inputs;
	}

	/// A new picture into the Over's input texture, same size (--pipe).
	void Upload( const Floats& picture )
	{
		glBindTexture( GL_TEXTURE_2D, inputTexture );
		glTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_FLOAT, picture.data() );
		glBindTexture( GL_TEXTURE_2D, 0 );
	}

	/// A new raster mid-run, as a host does it: a new viewport (and, for the
	/// Over, a new clip size). The plugin is NOT re-initialised.
	bool Resize( int w, int h, const Floats* picture = nullptr )
	{
		if( !allocate( w, h ) )
			return false;
		process.HostFBO = outputFBO;
		if( plugin.IsEffect() )
			SetInput( picture ? *picture : portrait( w, h ), w, h );
		return true;
	}

	void Set( unsigned int id, float value )
	{
		plugin.SetById( id, value );
	}

	/// The quiet sheet most checks start from: no grain, no warp, no motion,
	/// the Custom palette in greys (Shadow black, Paper 0.5, Highlight white)
	/// so the shade can be read straight out of the picture.
	void Quiet()
	{
		Set( PT_GRAIN, 0.0f );
		Set( PT_WARP, 0.0f );
		Set( PT_ALTERNATE, 0.0f );
		Set( PT_FLOW, ParamFromFlow( 0.0 ) );
		Set( PT_SPIN, ParamFromTurnRate( 0.0 ) );
		Set( PT_ORBIT, ParamFromTurnRate( 0.0 ) );
		Set( PT_DRIFT, 0.0f );
		Set( PT_LAMP_SIZE, 0.0f );
		Set( PT_CENTRE_X, ParamFromCentre( 0.0 ) );
		Set( PT_CENTRE_Y, ParamFromCentre( 0.0 ) );
		Set( PT_ANGLE, ParamFromAngle( 0.0 ) );
		Set( PT_LAYOUT_MIX, 0.0f );
		Set( PT_MIX, 1.0f );
		Set( PT_PALETTE, static_cast< float >( Palette::Custom ) );
		for( unsigned int c = 0; c < 3; ++c )
		{
			Set( PT_SHADOW_R + c, 0.0f );
			Set( PT_PAPER_R + c, 0.5f );
			Set( PT_HIGHLIGHT_R + c, 1.0f );
		}
	}

	bool Render( int frames = 1 )
	{
		for( int i = 0; i < frames; ++i )
		{
			const double seconds = static_cast< double >( frame ) / fps;
			plugin.SetTime( timeOrigin + seconds * timeScale );
			if( beat || bpm > 0.0 )
			{
				const double tempo = bpm > 0.0 ? bpm : 120.0;
				plugin.SetBeatInfo( static_cast< float >( tempo ), static_cast< float >( std::fmod( seconds * tempo / 240.0, 1.0 ) ) );
			}
			if( moving && plugin.IsEffect() )
				SetInput( portrait( width, height, 0.08 * std::sin( 2.0 * kPi * seconds ) ), width, height );
			++frame;
			glBindFramebuffer( GL_FRAMEBUFFER, outputFBO );
			glViewport( 0, 0, width, height );
			glClearColor( 0.0f, 0.0f, 0.0f, 0.0f );
			glClear( GL_COLOR_BUFFER_BIT );
			if( plugin.ProcessOpenGL( &process ) != FF_SUCCESS )
			{
				std::fprintf( stderr, "ProcessOpenGL failed\n" );
				return false;
			}
		}
		return true;
	}

	Floats Output() const
	{
		Floats pixels( static_cast< size_t >( width ) * height * 4 );
		glBindFramebuffer( GL_FRAMEBUFFER, outputFBO );
		glPixelStorei( GL_PACK_ALIGNMENT, 1 );
		glReadPixels( 0, 0, width, height, GL_RGBA, GL_FLOAT, pixels.data() );
		return pixels;
	}

	/// The Over's held luma (rgb the clip, a the luma), at its own size.
	Floats Held( int& w, int& h ) const
	{
		w = plugin.LastFrame().heldWidth;
		h = plugin.LastFrame().heldHeight;
		Floats data( static_cast< size_t >( w ) * h * 4 );
		glBindTexture( GL_TEXTURE_2D, plugin.HeldTextureID() );
		glPixelStorei( GL_PACK_ALIGNMENT, 1 );
		glGetTexImage( GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, data.data() );
		glBindTexture( GL_TEXTURE_2D, 0 );
		return data;
	}
};

float at( const Floats& image, int width, int x, int y, int c )
{
	return image[ ( static_cast< size_t >( y ) * width + x ) * 4 + c ];
}

/// How much of two pictures agrees to within `tolerance` on every channel.
double agreement( const Floats& a, const Floats& b, double tolerance, double* worst = nullptr )
{
	size_t good = 0, n = a.size() / 4;
	double w    = 0.0;
	for( size_t i = 0; i < n; ++i )
	{
		double d = 0.0;
		for( int c = 0; c < 4; ++c )
			d = std::max( d, static_cast< double >( std::fabs( a[ i * 4 + c ] - b[ i * 4 + c ] ) ) );
		w = std::max( w, d );
		if( d <= tolerance )
			++good;
	}
	if( worst )
		*worst = w;
	return static_cast< double >( good ) / static_cast< double >( n );
}

double flatShade( double ambient, double elevationDeg )
{
	return ambient + ( 1.0 - ambient ) * std::sin( elevationDeg * kPi / 180.0 );
}

/// The Quiet() palette's colour for a shade: 0.5 shade below 1, up to white
/// at the brightest the lamp can give.
double greyOf( double shade, double ambient, double elevationDeg )
{
	if( shade <= 1.0 )
		return 0.5 * std::clamp( shade, 0.0, 1.0 );
	const double top = 1.0 / flatShade( ambient, elevationDeg );
	return 0.5 + 0.5 * std::clamp( ( shade - 1.0 ) / ( top - 1.0 ), 0.0, 1.0 );
}

const std::pair< int, int > kRasters[] = { { 640, 360 }, { 320, 180 } };

//===========================================================================
// --offline: everything that needs no GL.
//===========================================================================
int runOffline( const Perturb& )
{
	std::printf( "\n=== offline: names, mappings, steps\n" );
	for( bool over : { false, true } )
	{
		FanfoldPlugin plugin( over );
		std::set< std::string > seen;
		size_t longest = 0;
		bool unique    = true;
		for( const NamedParameter& p : listParameters( plugin ) )
		{
			longest = std::max( longest, p.name.size() );
			unique  = unique && seen.insert( p.name ).second;
			if( p.type == FF_TYPE_OPTION )
				for( unsigned int e = 0; e < plugin.GetNumParamElements( p.index ); ++e )
					longest = std::max( longest, std::strlen( plugin.GetParamElementName( p.index, e ) ) );
		}
		Check( longest <= 16 && unique,
		       fmt( "%s: %u parameters, every name and option within 16 characters (longest %zu), all unique",
		            over ? "Over" : "source", plugin.ParamCount(), longest ) );
	}
	//Every mapping inverts, at three points each.
	struct Mapping
	{
		const char* name;
		double ( *to )( float );
		float ( *from )( double );
	};
	const Mapping maps[] = {
		{ "Bands", BandsFromParam, ParamFromBands }, { "Angle", AngleFromParam, ParamFromAngle },
		{ "Curve", CurveFromParam, ParamFromCurve }, { "Amplitude", AmplitudeFromParam, ParamFromAmplitude },
		{ "Wavelength", WavelengthFromParam, ParamFromWavelength }, { "Centre", CentreFromParam, ParamFromCentre },
		{ "Depth", DepthFromParam, ParamFromDepth }, { "Bevel", BevelFromParam, ParamFromBevel },
		{ "Warp", WarpFromParam, ParamFromWarp }, { "Warp Scale", WarpScaleFromParam, ParamFromWarpScale },
		{ "Elevation", ElevationFromParam, ParamFromElevation }, { "Azimuth", AzimuthFromParam, ParamFromAzimuth },
		{ "Lamp Size", LampSizeFromParam, ParamFromLampSize }, { "Flow", FlowFromParam, ParamFromFlow },
		{ "Spin", TurnRateFromParam, ParamFromTurnRate }, { "Smooth", SmoothFromParam, ParamFromSmooth },
		{ "Hold", HoldFromParam, ParamFromHold },
	};
	double worst = 0.0;
	for( const Mapping& m : maps )
		for( float v : { 0.0f, 0.37f, 0.81f, 1.0f } )
			worst = std::max( worst, static_cast< double >( std::fabs( m.from( m.to( v ) ) - v ) ) );
	Check( worst < 1.0e-5, fmt( "17 mappings invert to %.1e (float)", worst ) );
	Check( ShadowStepsFor( 180 ) == 16 && ShadowStepsFor( 1080 ) == 45 && ShadowStepsFor( 2160 ) == 48,
	       fmt( "shadow steps %d at 180 lines, %d at 1080, %d at 2160", ShadowStepsFor( 180 ), ShadowStepsFor( 1080 ),
	            ShadowStepsFor( 2160 ) ) );
	return 0;
}

//===========================================================================
// --flat
//===========================================================================
int runFlat( const Perturb& perturb )
{
	std::printf( "\n=== flat: Depth 0 is flat paper, the Paper colour at every pixel, every layout\n" );
	for( const auto& size : kRasters )
		for( int layout = 0; layout < static_cast< int >( Layout::Count ); ++layout )
		{
			Rig rig( false );
			if( !rig.Init( size.first, size.second ) )
				return 1;
			rig.Quiet();
			rig.Set( PT_LAYOUT, static_cast< float >( layout ) );
			rig.Set( PT_PROFILE, static_cast< float >( layout % 4 ) );
			rig.Set( PT_DEPTH, 0.0f );
			rig.Set( PT_WARP, ParamFromWarp( 1.0 ) );//warp bends s; flat is still flat
			rig.Set( PT_PALETTE, static_cast< float >( Palette::Ember ) );
			rig.Render( 2 );
			const Floats out = rig.Output();
			//Ember's paper, 0xe0682c.
			const double paper[ 3 ] = { 0xe0 / 255.0 + perturb.flatSlack, 0x68 / 255.0, 0x2c / 255.0 };
			double worst = 0.0;
			for( size_t i = 0; i < out.size(); i += 4 )
				for( int c = 0; c < 3; ++c )
					worst = std::max( worst, std::fabs( out[ i + c ] - paper[ c ] ) );
			Check( worst < kStep, fmt( "%dx%d %-8s: worst %.2e from Paper (bound one 8-bit step, %.2e)", size.first,
			                           size.second, LayoutName( layout ), worst, kStep ) );
		}
	return 0;
}

//===========================================================================
// --lambert
//===========================================================================
int runLambert( const Perturb& perturb )
{
	std::printf( "\n=== lambert: Concertina on Lines, each face lit by (A + (1-A) n.L) / (A + (1-A) sin e)\n" );
	struct Case
	{
		double angle, azimuth, elevation, depth;
	};
	//The lamp across the strips, from either side, and the whole thing turned
	//a quarter so the y axis is exercised. Depth below tan e: no face is in a
	//shadow, so each face is the formula alone.
	const Case cases[] = { { 0.0, 0.0, 30.0, 0.4 }, { 0.0, 180.0, 40.0, 0.5 }, { 90.0, 90.0, 35.0, 0.45 } };
	const double ambient = 0.2;
	for( const auto& size : kRasters )
		for( const Case& c : cases )
		{
			Rig rig( false );
			if( !rig.Init( size.first, size.second ) )
				return 1;
			rig.Quiet();
			const double bands = 4.5;//strips of 40 px at 360 lines: faces of 20
			rig.Set( PT_LAYOUT, static_cast< float >( Layout::Lines ) );
			rig.Set( PT_PROFILE, static_cast< float >( Profile::Concertina ) );
			rig.Set( PT_BANDS, ParamFromBands( bands ) );
			rig.Set( PT_ANGLE, ParamFromAngle( c.angle ) );
			rig.Set( PT_AZIMUTH, ParamFromAzimuth( c.azimuth ) );
			rig.Set( PT_ELEVATION, ParamFromElevation( c.elevation ) );
			rig.Set( PT_DEPTH, ParamFromDepth( c.depth ) );
			rig.Set( PT_AMBIENT, static_cast< float >( ambient ) );
			rig.Render( 2 );
			const Floats out = rig.Output();

			//The plugin's own conversions, read back: the harness's model uses
			//what the plugin was given, not what this file meant to give it.
			const double e = ElevationFromParam( ParamFromElevation( c.elevation ) ) + perturb.lampTilt;
			const double D = DepthFromParam( ParamFromDepth( c.depth ) );
			const double a = AzimuthFromParam( ParamFromAzimuth( c.azimuth ) ) * kPi / 180.0;
			const double turn = AngleFromParam( ParamFromAngle( c.angle ) ) * kPi / 180.0;
			const double B    = BandsFromParam( ParamFromBands( bands ) );
			const double er   = e * kPi / 180.0;
			const double L[ 3 ] = { std::cos( er ) * std::cos( a ), std::cos( er ) * std::sin( a ), std::sin( er ) };
			double worst = 0.0;
			int read     = 0;
			for( int y = 0; y < size.second; y += 3 )
				for( int x = 0; x < size.first; x += 3 )
				{
					//Frame point, then the strip coordinate along the turned axis.
					const double px = ( x + 0.5 - 0.5 * size.first ) / size.second, py = ( y + 0.5 - 0.5 * size.second ) / size.second;
					const double along = std::cos( turn ) * px + std::sin( turn ) * py;
					const double s = along * B, u = s - std::floor( s );
					//Keep a pixel's footprint (and its four samples) off the
					//scores and the ridges: two pixels either side.
					const double margin = 2.0 * B / size.second;
					if( u < margin || u > 1.0 - margin || std::fabs( u - 0.5 ) < margin )
						continue;
					const double slope = u < 0.5 ? D : -D;//dh/d(along)
					const double nx = -slope * std::cos( turn ), ny = -slope * std::sin( turn ), nz = 1.0;
					const double len = std::sqrt( nx * nx + ny * ny + nz * nz );
					const double nl  = std::max( ( nx * L[ 0 ] + ny * L[ 1 ] + nz * L[ 2 ] ) / len, 0.0 );
					const double shade = ( ambient + ( 1.0 - ambient ) * nl ) / flatShade( ambient, e );
					const double expect = greyOf( shade, ambient, e );
					worst = std::max( worst, std::fabs( at( out, size.first, x, y, 0 ) - expect ) );
					++read;
				}
			//The formula in float: normalize, dot, sin, a division. This GPU
			//lands within 3e-8 of the double model; Apple's software renderer
			//within 2e-4 (its sin and normalize are coarser). The bound is a
			//quarter of an 8-bit step, 1e-3, and a degree of lamp moves the
			//shade by ~1e-2: ten times the bound.
			Check( read > 1000 && worst < 1.0e-3,
			       fmt( "%dx%d turn %3.0f lamp %3.0f/%2.0f depth %.2f: %d pixels, worst %.1e (bound 1e-3)", size.first,
			            size.second, c.angle, c.azimuth, c.elevation, c.depth, read, worst ) );
		}
	return 0;
}

//===========================================================================
// --shadow
//===========================================================================
/// The disc lamp's visible fraction with the horizon at beta (radians).
double discVisible( double e, double sigma, double beta )
{
	if( sigma <= 0.0 )
		return beta < e ? 1.0 : 0.0;
	const double x = std::clamp( ( e - beta ) / sigma, -1.0, 1.0 );
	return 1.0 - ( std::acos( x ) - x * std::sqrt( 1.0 - x * x ) ) / kPi;
}

int runShadow( const Perturb& perturb )
{
	std::printf( "\n=== shadow: Louvre on Lines, the lamp behind the walls: shadow D lambda / (D + tan e)\n" );
	struct Case
	{
		double depth, elevation, size, bands;
	};
	//Bands 9: strips of 40 px at 360 lines, 20 at 180, 16 across exactly.
	//The penumbra wants wider strips and a big lamp, so it is many pixels.
	const Case cases[] = { { 0.3, 20.0, 0.0, 9.0 }, { 0.6, 35.0, 0.0, 9.0 }, { 0.5, 30.0, 12.0, 4.5 } };
	const double ambient = 0.2;
	for( const auto& size : kRasters )
		for( const Case& c : cases )
		{
			const int W = size.first, H = size.second;
			const double bands = c.bands;
			Rig rig( false );
			if( !rig.Init( W, H ) )
				return 1;
			rig.Quiet();
			rig.Set( PT_LAYOUT, static_cast< float >( Layout::Lines ) );
			rig.Set( PT_PROFILE, static_cast< float >( Profile::Louvre ) );
			rig.Set( PT_BANDS, ParamFromBands( bands ) );
			rig.Set( PT_AZIMUTH, ParamFromAzimuth( 180.0 ) );
			rig.Set( PT_ELEVATION, ParamFromElevation( c.elevation ) );
			rig.Set( PT_DEPTH, ParamFromDepth( c.depth ) );
			rig.Set( PT_AMBIENT, static_cast< float >( ambient ) );
			rig.Set( PT_LAMP_SIZE, ParamFromLampSize( c.size ) );
			rig.Render( 2 );
			const Floats out = rig.Output();

			const double e  = ElevationFromParam( ParamFromElevation( c.elevation ) ) * kPi / 180.0;
			const double D  = DepthFromParam( ParamFromDepth( c.depth ) );
			const double B  = BandsFromParam( ParamFromBands( bands ) );
			const double sg = LampSizeFromParam( ParamFromLampSize( c.size ) ) * kPi / 180.0;
			const double stripPx = H / B;
			//The ramp faces the lamp: lit, it is the formula; in shadow, ambient.
			const double nl  = ( D * std::cos( e ) + std::sin( e ) ) / std::sqrt( 1.0 + D * D );
			const double lit = greyOf( ( ambient + ( 1.0 - ambient ) * nl ) / flatShade( ambient, e * 180.0 / kPi ), ambient, e * 180.0 / kPi );
			const double dark = greyOf( ambient / flatShade( ambient, e * 180.0 / kPi ), ambient, e * 180.0 / kPi );
			//The march's stride, from the plugin's own step count and reach.
			const double low    = std::max( e - sg, 0.5 * e );
			const double reach  = std::min( D / B / std::tan( low ), kReachStrips / B );
			const double stride = reach / ShadowStepsFor( H ) * H;//pixels
			const int row = H / 2;

			//The darkness of each pixel, 0 lit to 1 in shadow: by coverage, so
			//its sum over a strip is the shadow's length in pixels.
			std::vector< double > dark01( W );
			for( int x = 0; x < W; ++x )
				dark01[ x ] = std::clamp( ( lit - at( out, W, x, row, 0 ) ) / ( lit - dark ), 0.0, 1.0 );
			double total = 0.0;
			for( double d : dark01 )
				total += d;
			const double strips   = W / stripPx;
			const double measured = total / strips;//pixels of shadow per strip
			//Count the shadows' onsets along the row: one per score crossed.
			int onsets = 0;
			for( int x = 1; x < W; ++x )
				if( dark01[ x ] >= 0.5 && dark01[ x - 1 ] < 0.5 )
					++onsets;

			if( c.size <= 0.0 )
			{
				const double expect = perturb.shadowFactor * D / ( D + std::tan( e ) ) * stripPx;
				//The march finds the wall's top to an eighth of a stride, which
				//can only shorten the shadow; four-sample coverage places each
				//edge to an eighth of a pixel either way.
				const double below = stride / 8.0 + 0.125, above = 0.125;
				Check( measured > expect - below && measured < expect + above,
				       fmt( "%dx%d D %.2f e %2.0f: shadow %.3f px a strip, closed form %.3f (-%.3f/+%.3f)", W, H, D,
				            c.elevation, measured, expect, below, above ) );
			}
			else
			{
				//The penumbra, 10% to 90% lamp: where the horizon over the
				//wall's top, beta( xi ) = atan( ( D - D xi ) / xi ) (strip
				//units), puts the disc lamp at 10% and 90% visible. Solved by
				//bisection; measured from the picture as crossings of V.
				auto xiAt = [ & ]( double level ) {
					double lo = 1.0e-6, hi = 1.0;
					for( int i = 0; i < 80; ++i )
					{
						const double mid  = 0.5 * ( lo + hi );
						const double beta = std::atan( ( D - D * mid ) / mid );
						( discVisible( e, sg, beta ) < level ? lo : hi ) = mid;
					}
					return 0.5 * ( lo + hi );
				};
				const double expect = perturb.penumbraFactor * ( xiAt( 0.9 ) - xiAt( 0.1 ) ) * stripPx;
				//V across one strip's worth of pixels, averaged over the strips.
				double widths = 0.0;
				int n         = 0;
				for( int x0 = 0; x0 + 1 < W; ++x0 )
					if( dark01[ x0 ] >= 0.5 && ( x0 == 0 || dark01[ x0 - 1 ] < 0.5 ) )
					{
						//From the onset, walk forward to where V reaches 0.1 then 0.9.
						double c10 = -1, c90 = -1;
						for( int x = x0; x + 1 < W && x < x0 + static_cast< int >( stripPx ); ++x )
						{
							const double v0 = 1.0 - dark01[ x ], v1 = 1.0 - dark01[ x + 1 ];
							if( c10 < 0 && v0 < 0.1 && v1 >= 0.1 )
								c10 = x + ( 0.1 - v0 ) / ( v1 - v0 );
							if( c90 < 0 && v0 < 0.9 && v1 >= 0.9 )
								c90 = x + ( 0.9 - v0 ) / ( v1 - v0 );
						}
						if( c10 >= 0 && c90 >= 0 )
						{
							widths += c90 - c10;
							++n;
						}
					}
				const double measuredWidth = n ? widths / n : -1.0;
				//Each crossing: an eighth of a stride from the march, and the
				//linear interpolation between pixel centres of a curve that
				//bends over a pixel -- a pixel either way, both ends.
				const double bound = 2.0 * ( stride / 8.0 + 0.5 );
				Check( n >= 6 && std::fabs( measuredWidth - expect ) < bound,
				       fmt( "%dx%d D %.2f e %2.0f size %.0f: penumbra %.3f px, closed form %.3f (bound %.3f, %d strips)", W, H, D,
				            c.elevation, c.size, measuredWidth, expect, bound, n ) );
			}
			//Scores crossed by the row, from the picture: the integers of
			//s = x B strictly between the first and last pixel centres.
			const double s0 = ( 0.5 - 0.5 * W ) / H * B, s1 = ( W - 0.5 - 0.5 * W ) / H * B;
			const int scores = static_cast< int >( std::ceil( s1 ) - std::floor( s0 ) - 1.0 ) + perturb.periodExtra;
			Check( onsets == scores, fmt( "%dx%d: %d shadow onsets on the row, %d scores crossed", W, H, onsets, scores ) );
		}
	return 0;
}

//===========================================================================
// --period: from the sheet shader's own band coordinate (TestView 1).
//===========================================================================
int wrapsAlong( const Floats& probe, int W, const std::vector< std::pair< int, int > >& path )
{
	//fract( s ) wraps 1 -> 0 crossing a score going up s, 0 -> 1 going down.
	//Signed, so the net count is the scores crossed: a path on whole pixels
	//staircases, and where the strips run nearly along it (Spiral) a jog
	//crosses a score and the next jog crosses it back.
	int wraps = 0;
	for( size_t k = 1; k < path.size(); ++k )
	{
		const double a = at( probe, W, path[ k - 1 ].first, path[ k - 1 ].second, 1 );
		const double b = at( probe, W, path[ k ].first, path[ k ].second, 1 );
		if( b - a < -0.5 )
			++wraps;
		else if( b - a > 0.5 )
			--wraps;
	}
	return std::abs( wraps );
}

int runPeriod( const Perturb& perturb )
{
	std::printf( "\n=== period: scores along a scanline, and per revolution, are exact integers\n" );
	for( const auto& size : kRasters )
	{
		const int W = size.first, H = size.second;
		auto probe = [ & ]( Layout layout, double bands, int count ) {
			Rig rig( false );
			rig.Init( W, H );
			rig.Quiet();
			rig.plugin.SetTestViewForTest( 1 );
			rig.Set( PT_LAYOUT, static_cast< float >( layout ) );
			rig.Set( PT_BANDS, ParamFromBands( bands ) );
			rig.Set( PT_BLADES, static_cast< float >( count ) );
			rig.Set( PT_ARMS, static_cast< float >( count ) );
			rig.Set( PT_CURVE, ParamFromCurve( 0.7 ) );
			rig.Render( 2 );
			return rig.Output();
		};
		const double bands = 7.3;
		const double B     = BandsFromParam( ParamFromBands( bands ) );
		//Lines: along the middle row.
		{
			const Floats p = probe( Layout::Lines, bands, 1 );
			std::vector< std::pair< int, int > > row;
			for( int x = 0; x < W; ++x )
				row.push_back( { x, H / 2 } );
			const double s0 = ( 0.5 - 0.5 * W ) / H * B, s1 = ( W - 0.5 - 0.5 * W ) / H * B;
			const int expect = static_cast< int >( std::floor( s1 ) - std::floor( s0 ) ) + perturb.periodExtra;
			const int got    = wrapsAlong( p, W, row );
			Check( got == expect, fmt( "%dx%d Lines, %.3f bands: %d scores on the row, %d expected", W, H, B, got, expect ) );
		}
		//Rings: from the centre to the right edge.
		{
			const Floats p = probe( Layout::Rings, bands, 1 );
			std::vector< std::pair< int, int > > row;
			for( int x = W / 2; x < W; ++x )
				row.push_back( { x, H / 2 } );
			const double r0 = ( W / 2 + 0.5 - 0.5 * W ) / H, r1 = ( W - 0.5 - 0.5 * W ) / H;
			const int expect = static_cast< int >( std::floor( r1 * B ) - std::floor( r0 * B ) ) + perturb.periodExtra;
			const int got    = wrapsAlong( p, W, row );
			Check( got == expect, fmt( "%dx%d Rings: %d scores centre to edge, %d expected", W, H, got, expect ) );
		}
		//Blades and Spiral: round a circle of radius 0.4 frame heights.
		for( Layout layout : { Layout::Blades, Layout::Spiral } )
			for( int count : { 5, 12 } )
			{
				const Floats p = probe( layout, bands, count );
				std::vector< std::pair< int, int > > circle;
				const int n = 4000;
				for( int k = 0; k <= n; ++k )
				{
					const double t = 2.0 * kPi * k / n;
					circle.push_back( { static_cast< int >( 0.5 * W + 0.4 * H * std::cos( t ) ),
					                    static_cast< int >( 0.5 * H + 0.4 * H * std::sin( t ) ) } );
				}
				const int got    = wrapsAlong( p, W, circle );
				const int expect = count + perturb.periodExtra;
				Check( got == expect, fmt( "%dx%d %s %d: %d scores in one revolution, %d expected", W, H, LayoutName( static_cast< int >( layout ) ),
				                           count, got, expect ) );
			}
	}
	return 0;
}

//===========================================================================
// --flow
//===========================================================================
int runFlow( const Perturb& perturb )
{
	std::printf( "\n=== flow: Flow f over T seconds moves the picture f T strips\n" );
	for( const auto& size : kRasters )
	{
		const int W = size.first, H = size.second;
		const double bands = 9.0;//40 px strips at 360 lines, 20 at 180
		const double f     = 0.75;
		auto setUp = [ & ]( Rig& rig ) {
			rig.Init( W, H );
			rig.Quiet();
			rig.Set( PT_LAYOUT, static_cast< float >( Layout::Lines ) );
			rig.Set( PT_PROFILE, static_cast< float >( Profile::Louvre ) );
			rig.Set( PT_BANDS, ParamFromBands( bands ) );
			rig.Set( PT_AZIMUTH, ParamFromAzimuth( 180.0 ) );
			rig.Set( PT_DEPTH, ParamFromDepth( 0.5 ) );
			rig.Set( PT_FLOW, ParamFromFlow( f ) );
		};
		const double rate = FlowFromParam( ParamFromFlow( f ) );
		const double stripPx = H / BandsFromParam( ParamFromBands( bands ) );
		//The first frame has no dt; after it, T = n / 60 s.
		Rig rig( false );
		setUp( rig );
		rig.Render( 1 );
		const Floats first = rig.Output();
		//A quarter strip first, not a half: a Louvre sheet moved half a strip
		//back is the one moved half a strip on, and the check would not see
		//Flow running backwards. A quarter is 10 px at 360 lines, 5 at 180.
		const double halfT = 0.25 / rate;
		const int halfN    = static_cast< int >( std::lround( halfT * 60.0 ) );
		rig.Render( halfN );
		const Floats half = rig.Output();
		const double moved = rig.plugin.LastFrame().flowTotal;
		Check( std::fabs( moved - rate * halfN / 60.0 ) < 1.0e-9,
		       fmt( "%dx%d: Flow %.4f strips/s for %d frames: %.9f strips, f T = %.9f", W, H, rate, halfN, moved, rate * halfN / 60.0 ) );
		//Shifted by (f T + extra) strips: whole pixels here (10 or 20).
		const double shiftPx = ( moved + perturb.flowExtra ) * stripPx;
		const int shift      = static_cast< int >( std::lround( shiftPx ) );
		size_t good = 0, n = 0;
		for( int y = 0; y < H; ++y )
			for( int x = shift; x < W; ++x )
			{
				++n;
				if( std::fabs( at( half, W, x, y, 0 ) - at( first, W, x - shift, y, 0 ) ) <= 2.0 * kStep )
					++good;
			}
		//Whole-pixel translation, so the picture is the same picture: the
		//only differences are where a march sample lands a float ulp the
		//other side of a wall. 99.5% within two 8-bit steps.
		Check( std::fabs( shiftPx - shift ) < 1.0e-3 && good >= 0.995 * n,
		       fmt( "%dx%d: after %.4f strips the picture is the first moved %d px: %.3f%% of pixels within 2 steps", W, H,
		            moved + perturb.flowExtra, shift, 100.0 * good / n ) );
		//On to two whole strips (the phase wraps at 2, as Alternate does).
		const int wholeN = static_cast< int >( std::lround( 2.0 / rate * 60.0 ) ) - halfN;
		rig.Render( wholeN );
		const double total = rig.plugin.LastFrame().flowTotal;
		const Floats whole = rig.Output();
		const double frac  = total + perturb.flowExtra - std::round( total + perturb.flowExtra );
		const double agree = agreement( whole, first, 2.0 * kStep );
		Check( std::fabs( frac ) < 1.0e-5 && agree >= 0.995,
		       fmt( "%dx%d: after %.6f strips (a whole number) the frame is the first: %.3f%% within 2 steps", W, H, total + perturb.flowExtra, 100.0 * agree ) );
	}
	return 0;
}

//===========================================================================
// --clock
//===========================================================================
int runClock( const Perturb& perturb )
{
	std::printf( "\n=== clock: a host clock at 5e8 ms draws what one near 0 draws\n" );
	const int W = 320, H = 180;
	auto run = [ & ]( double origin, Floats& out, FrameState& state ) {
		Rig rig( false );
		rig.Init( W, H );
		rig.plugin.SetClockScaleForTest( 0.001 );
		rig.plugin.SetTestFlagsForTest( perturb.pluginFlags & kTestFloatClock );
		rig.timeOrigin = origin;
		rig.timeScale  = 1000.0;
		rig.Set( PT_FLOW, ParamFromFlow( 0.37 ) );
		rig.Set( PT_SPIN, ParamFromTurnRate( 7.0 ) );
		rig.Set( PT_ORBIT, ParamFromTurnRate( 5.0 ) );
		rig.Set( PT_DRIFT, 0.4f );
		rig.Render( 150 );
		out   = rig.Output();
		state = rig.plugin.LastFrame();
	};
	Floats nearZero, late;
	FrameState a, b;
	run( 0.0, nearZero, a );
	run( 5.0e8, late, b );
	const double dPhase = std::fabs( a.phase - b.phase ), dTurn = std::fabs( a.layoutTurn - b.layoutTurn ),
	             dAz = std::fabs( a.azimuth - b.azimuth ), dWarp = std::fabs( a.warpX - b.warpX );
	//Every phase is integrated in double from frame-to-frame differences of
	//the host clock: at 5e8 ms one difference is good to ~1e-7 ms, so 150 of
	//them agree to far better than 1e-6.
	Check( dPhase < 1.0e-6 && dTurn < 1.0e-6 && dAz < 1.0e-6 && dWarp < 1.0e-6,
	       fmt( "phases agree: flow %.1e strips, spin %.1e deg, orbit %.1e deg, drift %.1e cells", dPhase, dTurn, dAz, dWarp ) );
	const double agree = agreement( nearZero, late, kStep );
	Check( agree >= 0.999, fmt( "the frames agree: %.3f%% of pixels within one step", 100.0 * agree ) );
	return 0;
}

//===========================================================================
// --resize
//===========================================================================
int runResize( const Perturb& perturb )
{
	std::printf( "\n=== resize: a raster change mid-run keeps the phase; the Over keeps its held luma\n" );
	//The source: 30 frames at 640x360, 30 at 480x270, against 60 at 480x270.
	{
		Rig moved( false ), fresh( false );
		moved.Init( 640, 360 );
		fresh.Init( 480, 270 );
		for( Rig* r : { &moved, &fresh } )
		{
			r->plugin.SetTestFlagsForTest( perturb.pluginFlags & kTestResetOnResize );
			r->Set( PT_FLOW, ParamFromFlow( 0.45 ) );
		}
		moved.Render( 30 );
		moved.Resize( 480, 270 );
		moved.Render( 30 );
		fresh.Render( 60 );
		const double dPhase = std::fabs( moved.plugin.LastFrame().phase - fresh.plugin.LastFrame().phase );
		const double agree  = agreement( moved.Output(), fresh.Output(), kStep );
		Check( dPhase < 1.0e-9 && agree >= 0.999,
		       fmt( "source: phase %.6f after the resize, %.6f without (diff %.1e); %.3f%% of pixels within a step",
		            moved.plugin.LastFrame().phase, fresh.plugin.LastFrame().phase, dPhase, 100.0 * agree ) );
	}
	//The Over: a clip of grey 0.2, settled; then 0.7 at a new size in the same
	//frame. One frame on, the held luma must be 0.2 + alpha 0.5, resampled.
	{
		Rig rig( true );
		const Floats a = uniformGrey( 640, 360, 0.2f );
		rig.Init( 640, 360, &a );
		rig.plugin.SetTestFlagsForTest( perturb.pluginFlags & kTestClearOnResize );
		rig.Set( PT_HOLD, ParamFromHold( 0.5 ) );
		rig.Render( 10 );
		const Floats b = uniformGrey( 480, 270, 0.7f );
		rig.Resize( 480, 270, &b );
		rig.Render( 1 );
		int w = 0, h = 0;
		const Floats held = rig.Held( w, h );
		const double alpha  = rig.plugin.LastFrame().alpha;
		const double expect = 0.2 + alpha * 0.5;
		double worst        = 0.0;
		for( size_t i = 3; i < held.size(); i += 4 )
			worst = std::max( worst, std::fabs( held[ i ] - expect ) );
		//Float arithmetic on values near 0.2: 1e-5 is many ulps; a reset reads
		//0.7 and a lost history 0.5 off.
		Check( w == 480 && worst < 1.0e-5,
		       fmt( "Over: held luma %dx%d one frame after the resize, expected %.6f (alpha %.5f), worst %.1e", w, h, expect, alpha, worst ) );
	}
	return 0;
}

//===========================================================================
// --state
//===========================================================================
int runState( const Perturb& )
{
	std::printf( "\n=== state: the host's GL state comes back as it went in\n" );
	for( bool over : { false, true } )
	{
		Rig rig( over );
		rig.Init( 320, 180 );
		GLuint vao = 0, dummy = 0;
		glGenVertexArrays( 1, &vao );
		glBindVertexArray( vao );
		glGenTextures( 1, &dummy );
		bool same = true;
		for( int i = 0; i < 3; ++i )
		{
			glActiveTexture( GL_TEXTURE0 + 2 );
			glBindTexture( GL_TEXTURE_2D, dummy );
			glActiveTexture( GL_TEXTURE0 );
			glBindTexture( GL_TEXTURE_2D, 0 );
			glClearColor( 0.1f, 0.2f, 0.3f, 0.4f );
			glEnable( GL_BLEND );
			glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
			const double seconds = rig.frame / 60.0;
			rig.plugin.SetTime( seconds );
			++rig.frame;
			glBindFramebuffer( GL_FRAMEBUFFER, rig.outputFBO );
			glViewport( 0, 0, 320, 180 );
			rig.plugin.ProcessOpenGL( &rig.process );
			GLint viewport[ 4 ], program, active, fbo, va, unit0, unit1, unit2, src, dst;
			GLfloat clear[ 4 ];
			glGetIntegerv( GL_VIEWPORT, viewport );
			glGetIntegerv( GL_CURRENT_PROGRAM, &program );
			glGetIntegerv( GL_ACTIVE_TEXTURE, &active );
			glGetIntegerv( GL_FRAMEBUFFER_BINDING, &fbo );
			glGetIntegerv( GL_VERTEX_ARRAY_BINDING, &va );
			glGetFloatv( GL_COLOR_CLEAR_VALUE, clear );
			glGetIntegerv( GL_BLEND_SRC_RGB, &src );
			glGetIntegerv( GL_BLEND_DST_RGB, &dst );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &unit0 );
			glActiveTexture( GL_TEXTURE1 );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &unit1 );
			glActiveTexture( GL_TEXTURE2 );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &unit2 );
			glActiveTexture( GL_TEXTURE0 );
			same = same && viewport[ 2 ] == 320 && viewport[ 3 ] == 180 && program == 0 && active == GL_TEXTURE0
			       && fbo == static_cast< GLint >( rig.outputFBO ) && va == static_cast< GLint >( vao ) && clear[ 2 ] == 0.3f
			       && glIsEnabled( GL_BLEND ) && src == GL_SRC_ALPHA && dst == GL_ONE_MINUS_SRC_ALPHA && unit0 == 0
			       && unit1 == 0 && unit2 == static_cast< GLint >( dummy ) && glGetError() == GL_NO_ERROR;
		}
		Check( same, fmt( "%s: viewport, program, framebuffer, vertex array, clear colour, blend, units 0-2, no GL error",
		                  over ? "Over" : "source" ) );
		glBindVertexArray( 0 );
		glDeleteVertexArrays( 1, &vao );
		glDeleteTextures( 1, &dummy );
	}
	return 0;
}

//===========================================================================
// The Over: --mix0, --ramp, --still, --hold
//===========================================================================
int runMix0( const Perturb& perturb )
{
	std::printf( "\n=== mix0: the Over at Mix 0 is the clip, exactly (alpha too)\n" );
	for( const auto& size : kRasters )
	{
		const Floats picture = portrait( size.first, size.second );
		Rig rig( true );
		rig.Init( size.first, size.second, &picture );
		rig.Set( PT_MIX, 0.0f );
		rig.Render( 3 );
		const Floats out = rig.Output();
		double worst     = 0.0;
		for( size_t i = 0; i < out.size(); ++i )
			worst = std::max( worst, std::fabs( out[ i ] - ( picture[ i ] + perturb.mixSlack ) ) );
		Check( worst < kStep, fmt( "%dx%d: worst %.2e from the clip, every channel (bound one 8-bit step)", size.first, size.second, worst ) );
	}
	return 0;
}

int runRamp( const Perturb& perturb )
{
	std::printf( "\n=== ramp: a luma ramp is Lines -- N strips, and the source's picture at N / aspect bands\n" );
	for( const auto& size : kRasters )
	{
		const int W = size.first, H = size.second;
		const double aspect = static_cast< double >( W ) / H;
		const int N         = 12;
		auto setUp = [ & ]( Rig& rig, double bands ) {
			rig.Quiet();
			rig.Set( PT_LAYOUT, static_cast< float >( Layout::Lines ) );
			rig.Set( PT_PROFILE, static_cast< float >( Profile::Louvre ) );
			rig.Set( PT_BANDS, ParamFromBands( bands ) );
			rig.Set( PT_AZIMUTH, ParamFromAzimuth( 160.0 ) );
			rig.Set( PT_ELEVATION, ParamFromElevation( 30.0 ) );
			rig.Set( PT_DEPTH, ParamFromDepth( 0.5 ) );
			rig.Set( PT_LAMP_SIZE, ParamFromLampSize( 2.0 ) );
			rig.Set( PT_SMOOTH, 0.0f );
			rig.Set( PT_HOLD, 0.0f );
		};
		const Floats ramp = lumaRamp( W, H );
		Rig over( true );
		over.Init( W, H, &ramp );
		setUp( over, N );
		over.plugin.SetTestViewForTest( 1 );
		over.Render( 2 );
		const Floats probe = over.Output();
		const double sFirst = at( probe, W, 0, H / 2, 0 ), sLast = at( probe, W, W - 1, H / 2, 0 );
		const int strips    = static_cast< int >( std::floor( sLast ) - std::floor( sFirst ) ) + 1;
		Check( strips == N + perturb.rampExtra,
		       fmt( "%dx%d: s runs %.4f to %.4f across the row: %d strips, Bands %d", W, H, sFirst, sLast, strips, N + perturb.rampExtra ) );
		over.plugin.SetTestViewForTest( 0 );
		over.Render( 1 );
		const Floats picture = over.Output();

		Rig source( false );
		source.Init( W, H );
		//s = N x / W from the ramp; the source's Lines are s = x_c B with x_c
		//from the frame's centre, so B = N / aspect and the two differ by N/2
		//strips -- six, an even number, so even Alternate's parity agrees.
		setUp( source, ( N + perturb.rampExtra ) / aspect );
		source.Render( 2 );
		const Floats reference = source.Output();
		//The clip ends at the frame's edge and the source's sheet does not:
		//the Over's luma is clamped there, so beyond the edge it has no
		//relief, and a wall that stands just outside casts no shadow in. The
		//lamp is on the left, so the first strip (and a pixel) on the left
		//and the last pixel column on the right, where the central
		//difference reaches the edge texel, are left out and counted apart.
		const int stripPx = W / N;
		size_t good = 0, n = 0, edgeBad = 0;
		double worst = 0.0;
		for( int y = 0; y < H; ++y )
			for( int x = 0; x < W; ++x )
			{
				double d = 0.0;
				for( int c = 0; c < 4; ++c )
					d = std::max( d, static_cast< double >( std::fabs( at( picture, W, x, y, c ) - at( reference, W, x, y, c ) ) ) );
				if( x <= stripPx || x >= W - 1 )
				{
					edgeBad += d > 2.0 * kStep;
					continue;
				}
				++n;
				worst = std::max( worst, d );
				good += d <= 2.0 * kStep;
			}
		const double agree = static_cast< double >( good ) / n;
		//The Over's gradient is a central difference on a bilinear texture,
		//exact on a ramp; its s is the clip's luma times Bands in float.
		//What is left is a march sample landing the other side of a wall.
		Check( agree >= 0.995, fmt( "%dx%d: inside the edges the Over on the ramp is the source's Lines at %.4f bands: %.3f%% within 2 steps "
		                            "(worst %.3f; %zu edge pixels differ, left out)",
		                            W, H, N / aspect, 100.0 * agree, worst, edgeBad ) );
	}
	return 0;
}

int runStill( const Perturb& perturb )
{
	std::printf( "\n=== still: a still clip with Flow 0 settles to identical frames\n" );
	const int W = 320, H = 180;
	const double tau = 0.5;
	Rig rig( true );
	const Floats first = uniformGrey( W, H, 0.5f ), still = portrait( W, H );
	rig.Init( W, H, &first );
	rig.Quiet();
	rig.Set( PT_GRAIN, 0.35f );
	rig.Set( PT_HOLD, ParamFromHold( tau ) );
	rig.Render( 2 );
	rig.SetInput( still, W, H );
	//The one-pole closes a step to e^(-t/tau): float32 resolves 2^-24 of the
	//luma, so by tau ln( 2^24 ) = 16.6 tau the held luma has stopped moving,
	//and from then on prev + alpha ( now - prev ) adds exactly 0.
	const double settle = perturb.stillEarly > 0.0 ? perturb.stillEarly : 17.0;
	rig.Render( static_cast< int >( std::ceil( settle * tau * 60.0 ) ) );
	Floats last = rig.Output();
	double worst = 0.0;
	for( int k = 0; k < 10; ++k )
	{
		rig.Render( 1 );
		const Floats next = rig.Output();
		agreement( next, last, 0.0, &worst );
		if( worst > 0.0 )
			break;
		last = next;
	}
	Check( worst == 0.0, fmt( "after %.1f tau (tau %.2f s), ten more frames identical bit for bit (worst %.2e)", settle, tau, worst ) );
	return 0;
}

int runHold( const Perturb& perturb )
{
	std::printf( "\n=== hold: a step in the clip settles with the Hold time constant\n" );
	for( double tau : { 0.25, 0.5 } )
	{
		const int W = 320, H = 180;
		Rig rig( true );
		const Floats lo = uniformGrey( W, H, 0.2f ), hi = uniformGrey( W, H, 0.7f );
		rig.Init( W, H, &lo );
		rig.Set( PT_HOLD, ParamFromHold( tau ) );
		rig.Render( 5 );
		rig.SetInput( hi, W, H );
		const double t = HoldFromParam( ParamFromHold( tau ) );
		auto heldAt    = [ & ]() {
			int w = 0, h = 0;
			const Floats held = rig.Held( w, h );
			return ( at( held, w, w / 2, h / 2, 3 ) - 0.2 ) / 0.5;
		};
		const int n = static_cast< int >( std::lround( tau * 60.0 ) );
		rig.Render( n );
		const double atTau = heldAt();
		rig.Render( n );
		const double at2Tau = heldAt();
		//At 60 fps alpha = 1 - e^(-dt/tau) exactly, so n frames close the
		//step to 1 - e^(-n dt / tau): the time constant of the plugin's tau
		//(a float parameter, read back). 1e-5 is float arithmetic on a 0.5
		//step; the difference from 0.5 at tau is 0.13.
		const double expect1 = perturb.holdLevel > 0.0 ? perturb.holdLevel : 1.0 - std::exp( -n / 60.0 / t );
		const double expect2 = 1.0 - std::exp( -2.0 * n / 60.0 / t );
		Check( std::fabs( atTau - expect1 ) < 1.0e-5 && std::fabs( at2Tau - expect2 ) < 1.0e-5,
		       fmt( "tau %.2f s: %.5f of the step at tau (1 - 1/e = %.5f), %.5f at 2 tau (%.5f)", tau, atTau, expect1, at2Tau, expect2 ) );
	}
	return 0;
}

//===========================================================================
// --negative: every check, against a wrong model.
//===========================================================================
int runNegative()
{
	struct Case
	{
		const char* name;
		std::function< int( const Perturb& ) > run;
		Perturb perturb;
		const char* what;
	};
	std::vector< Case > cases;
	auto add = [ & ]( const char* name, std::function< int( const Perturb& ) > run, auto edit, const char* what ) {
		Perturb p;
		edit( p );
		cases.push_back( { name, run, p, what } );
	};
	add( "flat", runFlat, []( Perturb& p ) { p.flatSlack = 1.5 * kStep; }, "expect Paper a step and a half brighter" );
	add( "lambert", runLambert, []( Perturb& p ) { p.lampTilt = 1.0; }, "expect the lamp one degree higher" );
	add( "shadow", runShadow, []( Perturb& p ) { p.shadowFactor = 1.15; }, "expect shadows 15% longer" );
	add( "shadow", runShadow, []( Perturb& p ) { p.penumbraFactor = 1.3; }, "expect the penumbra 30% wider" );
	add( "period", runPeriod, []( Perturb& p ) { p.periodExtra = 1; }, "expect one more score" );
	add( "flow", runFlow, []( Perturb& p ) { p.flowExtra = 0.1; }, "expect the strips a tenth further on" );
	add( "clock", runClock, []( Perturb& p ) { p.pluginFlags = kTestFloatClock; }, "the plugin: Flow from the absolute clock in float" );
	add( "resize", runResize, []( Perturb& p ) { p.pluginFlags = kTestResetOnResize | kTestClearOnResize; },
	     "the plugin: phase and held luma restart on a resize" );
	add( "mix0", runMix0, []( Perturb& p ) { p.mixSlack = 1.5 * kStep; }, "expect the clip a step and a half brighter" );
	add( "ramp", runRamp, []( Perturb& p ) { p.rampExtra = 1; }, "expect one more strip (and the source at N+1)" );
	add( "still", runStill, []( Perturb& p ) { p.stillEarly = 0.5; }, "compare frames half a tau after the change" );
	add( "hold", runHold, []( Perturb& p ) { p.holdLevel = 0.5; }, "expect half the step at tau" );

	std::printf( "\n=== negative: %zu wrong models, each must FAIL its check\n", cases.size() );
	int caught = 0;
	for( const Case& c : cases )
	{
		const int before = g_failures;
		std::FILE* saved = stdout;
		stdout           = std::fopen( "/dev/null", "w" );
		c.run( c.perturb );
		std::fclose( stdout );
		stdout           = saved;
		const bool failed = g_failures > before;
		g_failures        = before;
		std::printf( "  %s  --%-8s %s\n", failed ? "ok  " : "MISS", c.name, c.what );
		if( failed )
			++caught;
	}
	std::printf( "\n  %d of %zu wrong models caught\n", caught, cases.size() );
	if( caught != static_cast< int >( cases.size() ) )
		++g_failures;
	return 0;
}

//===========================================================================
// --bench
//===========================================================================
int runBench()
{
	std::printf( "\n=== bench: ms a frame, glFinish both sides, 20 warm-up frames then 60\n" );
	std::printf( "  %-26s %9s %9s %9s\n", "", "720p", "1080p", "4K" );
	struct Row
	{
		const char* name;
		bool over;
		std::vector< std::pair< unsigned int, float > > set;
	};
	const Row rows[] = {
		{ "source, defaults", false, {} },
		{ "source, Terrace on Rings", false, { { PT_LAYOUT, 1.0f }, { PT_PROFILE, 3.0f } } },
		{ "Over, defaults", true, {} },
		{ "Over, Layout Mix 0.5", true, { { PT_LAYOUT_MIX, 0.5f }, { PT_LAYOUT, 2.0f } } },
	};
	for( const Row& row : rows )
	{
		std::printf( "  %-26s", row.name );
		for( const auto& size : { std::pair< int, int > { 1280, 720 }, { 1920, 1080 }, { 3840, 2160 } } )
		{
			Rig rig( row.over );
			rig.Init( size.first, size.second );
			for( const auto& s : row.set )
				rig.Set( s.first, s.second );
			rig.Render( 20 );
			glFinish();
			const auto start = std::chrono::steady_clock::now();
			rig.Render( 60 );
			glFinish();
			const double ms = std::chrono::duration< double, std::milli >( std::chrono::steady_clock::now() - start ).count() / 60.0;
			std::printf( " %9.2f", ms );
			std::fflush( stdout );
		}
		std::printf( "\n" );
	}
	return 0;
}

//===========================================================================
// --pipe and --film: the fleet's frame format, which the video renders
// through. Raw RGBA, top row first, on the synthetic 60 fps clock, with a
// transport at --bpm (120 unless told otherwise; 0 sends none). --pipe reads
// a frame from stdin for every frame it writes (the Over's clip; the source
// reads it and only keeps the pace); --film N renders N frames (the Over on
// the harness's portrait, swaying).
//===========================================================================
using Track = std::vector< std::pair< int, float > >;

struct Cue
{
	Track track;
	bool ramp = true;
};

bool stepsBetweenCues( unsigned int type )
{
	return type == FF_TYPE_OPTION || type == FF_TYPE_BOOLEAN || type == FF_TYPE_EVENT || type == FF_TYPE_INTEGER;
}

float valueAt( const Track& track, int frame, bool ramp )
{
	if( frame <= track.front().first )
		return track.front().second;
	if( frame >= track.back().first )
		return track.back().second;
	for( size_t i = 0; i + 1 < track.size(); ++i )
	{
		const auto& a = track[ i ];
		const auto& b = track[ i + 1 ];
		if( frame >= a.first && frame < b.first )
		{
			if( !ramp )
				return a.second;
			const float t = static_cast< float >( frame - a.first ) / static_cast< float >( b.first - a.first );
			return a.second + ( b.second - a.second ) * t;
		}
	}
	return track.back().second;
}

/// A cue line is `frame  Name  value`: the name is the longest run of words
/// that is a parameter, the rest its value -- a number, or an option's
/// element by name. Anything else is refused, never read as 0.
bool bindScript( FanfoldPlugin& plugin, std::istream& in, const std::string& path, std::map< unsigned int, Cue >& out, std::string& error )
{
	const std::vector< NamedParameter > known = listParameters( plugin );
	std::string line;
	int lineNumber = 0;
	while( std::getline( in, line ) )
	{
		++lineNumber;
		const size_t hash = line.find( '#' );
		if( hash != std::string::npos )
			line.erase( hash );
		std::istringstream words( line );
		int frame = 0;
		if( !( words >> frame ) )
			continue;
		std::vector< std::string > parts;
		std::string word;
		while( words >> word )
			parts.push_back( word );
		const NamedParameter* found = nullptr;
		size_t used                 = 0;
		for( size_t n = parts.size() > 0 ? parts.size() - 1 : 0; n >= 1 && found == nullptr; --n )
		{
			std::string name = parts[ 0 ];
			for( size_t i = 1; i < n; ++i )
				name += " " + parts[ i ];
			for( const NamedParameter& p : known )
				if( p.name == name )
				{
					found = &p;
					used  = n;
				}
		}
		if( found == nullptr )
		{
			error = path + ":" + std::to_string( lineNumber ) + ": names no parameter (try --list)";
			return false;
		}
		std::string value = parts[ used ];
		for( size_t i = used + 1; i < parts.size(); ++i )
			value += " " + parts[ i ];
		float v      = 0.0f;
		bool matched = false;
		if( found->type == FF_TYPE_OPTION )
			for( unsigned int e = 0; e < plugin.GetNumParamElements( found->index ); ++e )
				if( value == plugin.GetParamElementName( found->index, e ) )
				{
					v       = static_cast< float >( e );
					matched = true;
				}
		if( !matched )
		{
			char* end = nullptr;
			v         = std::strtof( value.c_str(), &end );
			if( value.empty() || end == value.c_str() || *end != '\0' )
			{
				error = path + ":" + std::to_string( lineNumber ) + ": '" + value + "' is not a number" +
				        ( found->type == FF_TYPE_OPTION ? " or an option of " + found->name : "" );
				return false;
			}
		}
		Cue& cue = out[ found->index ];
		cue.ramp = !stepsBetweenCues( found->type );
		cue.track.emplace_back( frame, v );
	}
	for( auto& entry : out )
		std::stable_sort( entry.second.track.begin(), entry.second.track.end(),
		                  []( const std::pair< int, float >& a, const std::pair< int, float >& b ) { return a.first < b.first; } );
	return true;
}

int runPipe( bool over, int width, int height, double bpm, const std::string& scriptPath, int count, bool readStdin,
             const std::vector< std::string >& settings )
{
	Rig rig( over );
	if( !rig.Init( width, height ) )
		return 1;
	rig.bpm    = bpm;
	rig.moving = over && !readStdin;
	for( const std::string& setting : settings )
	{
		std::string error;
		if( !applySetting( rig.plugin, setting, error ) )
		{
			std::fprintf( stderr, "--set %s: %s\n", setting.c_str(), error.c_str() );
			return 2;
		}
	}
	std::map< unsigned int, Cue > automation;
	if( !scriptPath.empty() )
	{
		std::ifstream file( scriptPath );
		std::string error;
		if( !file )
			error = "cannot open " + scriptPath;
		else
			bindScript( rig.plugin, file, scriptPath, automation, error );
		if( !error.empty() )
		{
			std::fprintf( stderr, "%s\n", error.c_str() );
			return 2;
		}
	}

	Bytes in( static_cast< size_t >( width ) * height * 4 );
	Floats picture( in.size() );
	for( int index = 0; readStdin || index < count; ++index )
	{
		if( readStdin )
		{
			size_t filled = 0;
			while( filled < in.size() )
			{
				const ssize_t got = read( STDIN_FILENO, in.data() + filled, in.size() - filled );
				if( got <= 0 )
					break;
				filled += static_cast< size_t >( got );
			}
			//A partial frame is the end of the stream, never a frame.
			if( filled < in.size() )
			{
				if( filled > 0 )
					std::fprintf( stderr, "partial frame at the end (%zu of %zu bytes): dropped\n", filled, in.size() );
				break;
			}
			if( over )
			{
				for( int y = 0; y < height; ++y )
					for( int x = 0; x < width * 4; ++x )
						picture[ static_cast< size_t >( height - 1 - y ) * width * 4 + x ] = in[ static_cast< size_t >( y ) * width * 4 + x ] / 255.0f;
				rig.Upload( picture );
			}
		}
		//A track does nothing before its first key: a press cued at frame 30
		//must not be held from frame 0.
		for( const auto& cue : automation )
			if( index >= cue.second.track.front().first || cue.second.ramp )
				rig.plugin.SetFloatParameter( cue.first, valueAt( cue.second.track, index, cue.second.ramp ) );
		if( !rig.Render( 1 ) )
			return 1;

		const Floats out = rig.Output();
		Bytes bytes( in.size() );
		for( int y = 0; y < height; ++y )
			for( int x = 0; x < width * 4; ++x )
				bytes[ static_cast< size_t >( y ) * width * 4 + x ] = static_cast< unsigned char >(
					std::lround( std::clamp( out[ static_cast< size_t >( height - 1 - y ) * width * 4 + x ], 0.0f, 1.0f ) * 255.0f ) );
		size_t written = 0;
		while( written < bytes.size() )
		{
			const ssize_t put = write( STDOUT_FILENO, bytes.data() + written, bytes.size() - written );
			//The reader has gone. SIGPIPE is ignored in main(), so this is
			//EPIPE and not a silent 141: say so and stop.
			if( put <= 0 )
			{
				std::fprintf( stderr, "stdout closed at frame %d\n", index );
				return 1;
			}
			written += static_cast< size_t >( put );
		}
	}
	return 0;
}

} // namespace

int main( int argc, char** argv )
{
	std::string outPath = "/tmp/fanfold.png";
	std::vector< std::string > settings;
	int width = 1280, height = 720, frames = 3;
	bool over = false, beat = false, moving = false;
	double bpm = 120.0;
	int filmFrames = 0;
	std::string mode, scriptPath;

	for( int i = 1; i < argc; ++i )
	{
		const std::string argument = argv[ i ];
		const bool hasNext         = i + 1 < argc;
		if( argument == "--help" || argument == "-h" )
		{
			std::printf( "fftest -- render Fanfold offline and measure its folded sheet\n\n"
			             "  --out PATH        render and write a PNG here (default /tmp/fanfold.png)\n"
			             "  --over            the Over (SW Fanfold Over), on the harness's portrait\n"
			             "  --size WxH        render size (default 1280x720)\n"
			             "  --frames N        frames before reading back (default 3), at 60 fps\n"
			             "  --beat            drive a 120 BPM transport\n"
			             "  --moving          the Over's portrait sways side to side, once a second\n"
			             "  --set \"Name=V\"    a parameter by name; an option by number or element name\n"
			             "  --list            every parameter, kind and default, then exit\n"
			             "  --pipe            raw RGBA frames in on stdin, out on stdout (the Over's clip)\n"
			             "  --film N          N frames, raw RGBA on stdout (the Over on its swaying portrait)\n"
			             "  --script PATH     cues for --pipe/--film: 'frame Name value', ramped (options step)\n"
			             "  --bpm N           --pipe/--film's transport (default 120; 0 sends none)\n\n"
			             "  --offline --flat --lambert --shadow --period --flow --clock --resize --state\n"
			             "  --mix0 --ramp --still --hold --negative --bench\n" );
			return 0;
		}
		else if( argument == "--out" && hasNext )
			outPath = argv[ ++i ];
		else if( argument == "--set" && hasNext )
			settings.push_back( argv[ ++i ] );
		else if( argument == "--frames" && hasNext )
			frames = std::max( 1, std::atoi( argv[ ++i ] ) );
		else if( argument == "--over" )
			over = true;
		else if( argument == "--beat" )
			beat = true;
		else if( argument == "--moving" )
			moving = true;
		else if( argument == "--list" )
			mode = "list";
		else if( argument == "--pipe" )
			mode = "pipe";
		else if( argument == "--film" && hasNext )
		{
			mode       = "film";
			filmFrames = std::max( 1, std::atoi( argv[ ++i ] ) );
		}
		else if( argument == "--script" && hasNext )
			scriptPath = argv[ ++i ];
		else if( argument == "--bpm" && hasNext )
			bpm = std::strtod( argv[ ++i ], nullptr );
		else if( argument == "--size" && hasNext )
		{
			const std::string value = argv[ ++i ];
			const size_t cross      = value.find( 'x' );
			if( cross == std::string::npos || std::sscanf( value.c_str(), "%dx%d", &width, &height ) != 2 || width <= 0 || height <= 0 )
			{
				std::fprintf( stderr, "--size wants WxH, not '%s'\n", value.c_str() );
				return 2;
			}
		}
		else if( argument.rfind( "--", 0 ) == 0
		         && std::set< std::string > { "offline", "flat", "lambert", "shadow", "period", "flow", "clock", "resize", "state",
		                                      "mix0", "ramp", "still", "hold", "negative", "bench" }
		                .count( argument.substr( 2 ) ) )
			mode = argument.substr( 2 );
		else
		{
			std::fprintf( stderr, "unknown argument '%s' (try --help)\n", argument.c_str() );
			return 2;
		}
	}

	if( mode == "list" )
	{
		FanfoldPlugin plugin( over );
		std::printf( "%-3s %-16s %-9s %s\n", "id", "name", "kind", "default" );
		for( const NamedParameter& p : listParameters( plugin ) )
		{
			std::string extra;
			if( p.type == FF_TYPE_OPTION )
			{
				extra = "  (";
				for( unsigned int e = 0; e < plugin.GetNumParamElements( p.index ); ++e )
					extra += std::string( e ? ", " : "" ) + plugin.GetParamElementName( p.index, e );
				extra += ")";
			}
			const char* display = plugin.GetParameterDisplay( p.index );
			std::printf( "%-3u %-16s %-9s %.4f  %s%s\n", p.index, p.name.c_str(), kindName( p.type ), p.value,
			             display && p.type != FF_TYPE_TEXT ? display : "", extra.c_str() );
		}
		return 0;
	}
	if( mode == "offline" )
	{
		runOffline( Perturb {} );
		std::printf( "\n  %s\n", g_failures == 0 ? "PASS" : "FAIL" );
		return g_failures == 0 ? 0 : 1;
	}

	//A reader that hangs up must end --pipe/--film with exit 1 and a message,
	//not SIGPIPE's silent 141: ignored here, the write fails with EPIPE.
	std::signal( SIGPIPE, SIG_IGN );

	CGLContextObj context = createContext();
	if( context == nullptr )
	{
		std::fprintf( stderr, "could not create an OpenGL 4.1 core context\n" );
		return 1;
	}

	int result = 0;
	const Perturb none;
	if( mode == "pipe" || mode == "film" )
		result = runPipe( over, width, height, bpm, scriptPath, mode == "film" ? filmFrames : 0, mode == "pipe", settings );
	else if( mode.empty() )
	{
		Rig rig( over );
		if( !rig.Init( width, height ) )
			result = 1;
		else
		{
			rig.beat   = beat;
			rig.moving = moving;
			for( const std::string& setting : settings )
			{
				std::string error;
				if( !applySetting( rig.plugin, setting, error ) )
				{
					std::fprintf( stderr, "--set %s: %s\n", setting.c_str(), error.c_str() );
					return 2;
				}
			}
			if( !rig.Render( frames ) )
				result = 1;
			else if( writePng( outPath, width, height, rig.Output() ) )
				std::printf( "wrote %s -- %s, %dx%d, %d frames\n", outPath.c_str(), over ? "Over" : "source", width, height, frames );
			else
				result = 1;
		}
	}
	else
	{
		if( mode == "flat" )
			runFlat( none );
		else if( mode == "lambert" )
			runLambert( none );
		else if( mode == "shadow" )
			runShadow( none );
		else if( mode == "period" )
			runPeriod( none );
		else if( mode == "flow" )
			runFlow( none );
		else if( mode == "clock" )
			runClock( none );
		else if( mode == "resize" )
			runResize( none );
		else if( mode == "state" )
			runState( none );
		else if( mode == "mix0" )
			runMix0( none );
		else if( mode == "ramp" )
			runRamp( none );
		else if( mode == "still" )
			runStill( none );
		else if( mode == "hold" )
			runHold( none );
		else if( mode == "negative" )
			runNegative();
		else if( mode == "bench" )
			runBench();
		if( mode != "bench" )
			std::printf( "\n  %s\n", g_failures == 0 ? "PASS" : "FAIL" );
		result = g_failures == 0 ? 0 : 1;
	}

	CGLSetCurrentContext( nullptr );
	CGLDestroyContext( context );
	return result;
}
