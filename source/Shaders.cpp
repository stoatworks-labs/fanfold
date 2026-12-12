#include "Shaders.h"

namespace fanfold::shaders
{
const char* const kVersion = "#version 410 core\n";

const char* const kOverDefine = "#define FANFOLD_OVER 1\n";

const char* const kQuadVertex = R"(
layout( location = 0 ) in vec4 vPosition;
layout( location = 1 ) in vec2 vUV;
out vec2 uv;
void main()
{
	gl_Position = vPosition;
	uv          = vUV;
}
)";

//===========================================================================
// The library: the sheet as a height field, in closed form. No main.
//
// Frame points p are in frame heights from the frame's centre, y up.
// Randomness is integer (the PCG output mix): exact in 32 bits on any GPU,
// never fract( sin( ... ) ).
//===========================================================================
const char* const kLibrary = R"(
const float PI  = 3.14159265358979;
const float TAU = 6.28318530717959;

uniform vec2 Raster;     //the picture in pixels
uniform vec2 ViewOrigin; //where it starts in the framebuffer

uniform int Layout;      //0 Lines, 1 Rings, 2 Blades, 3 Spiral, 4 Waves, 5 Polygon
uniform int Profile;     //0 Concertina, 1 Louvre, 2 Curl, 3 Terrace
uniform float Bands;     //strips per frame height
uniform float LayoutTurn;//radians: Angle plus Spin's turn so far
uniform float BladeCount;
uniform float CurveTan;
uniform float ArmCount;
uniform float SideCount;
uniform float Amplitude;
uniform float Wavelength;
uniform vec2 Centre;
uniform float Depth;     //the slope of a face
uniform float Bend;
uniform float Bevel;
uniform float WarpAmount;//strips
uniform float WarpScale; //frame heights
uniform vec2 WarpOffset; //cells, reduced on the CPU modulo the lattice's period
uniform float Phase;     //Flow's strips so far, reduced modulo 2 on the CPU

//---------------------------------------------------------------------------
// Hashing and value noise. The warp's lattice repeats every 256 cells, so
// Drift's offset can wrap there without a jump; the grain's does not repeat.
//---------------------------------------------------------------------------
uint pcg( uint v )
{
	uint state = v * 747796405u + 2891336453u;
	uint word  = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

float lattice( ivec2 c, uint seed, bool wraps )
{
	if( wraps )
		c &= ivec2( 255 );
	return float( pcg( uint( c.x ) + pcg( uint( c.y ) + seed ) ) ) * ( 1.0 / 4294967295.0 );
}

//Value noise in -1..1 and its gradient, quintic between lattice points.
vec3 valueNoise( vec2 x, uint seed, bool wraps )
{
	vec2 i  = floor( x );
	vec2 f  = x - i;
	vec2 w  = f * f * f * ( f * ( f * 6.0 - 15.0 ) + 10.0 );
	vec2 dw = 30.0 * f * f * ( f * ( f - 2.0 ) + 1.0 );
	ivec2 c = ivec2( i );
	float a = lattice( c, seed, wraps );
	float b = lattice( c + ivec2( 1, 0 ), seed, wraps );
	float d = lattice( c + ivec2( 0, 1 ), seed, wraps );
	float e = lattice( c + ivec2( 1, 1 ), seed, wraps );
	float k = a - b - d + e;
	float v = a + ( b - a ) * w.x + ( d - a ) * w.y + k * w.x * w.y;
	vec2 g  = dw * vec2( ( b - a ) + k * w.y, ( d - a ) + k * w.x );
	return vec3( 2.0 * v - 1.0, 2.0 * g );
}

//The warp field, two octaves, in -1..1 with its gradient in frame units.
vec3 warpField( vec2 p )
{
	vec2 x  = p / WarpScale + WarpOffset;
	vec3 n1 = valueNoise( x, 17u, true );
	vec3 n2 = valueNoise( 2.0 * x + vec2( 17.25, 9.5 ), 71u, true );
	vec3 n  = ( n1 + vec3( 0.5 * n2.x, n2.yz ) ) / 1.5;
	return vec3( n.x, n.yz / WarpScale );
}

vec2 turn( vec2 v, float a )
{
	float c = cos( a ), s = sin( a );
	return vec2( c * v.x - s * v.y, s * v.x + c * v.y );
}

float wrapAngle( float a )
{
	return a - TAU * floor( ( a + PI ) / TAU );
}

//---------------------------------------------------------------------------
// The band coordinate. s counts strips; g is its gradient (per frame
// height); L is the strip's width in the frame, which scales the height so
// that a slope is Depth whatever the strip's size; gL is L's gradient.
//
// Blades and Spiral have theta in them, and the atan cut at +-pi. Blades and
// Arms are integers, so s jumps by a whole number of strips there and every
// periodic profile is continuous across it. Terrace and Alternate are not
// periodic in one strip: for those the cut is placed BEHIND the pixel being
// shaded -- theta is measured from the pixel's own angle (thetaRef), so the
// shadow march, which only ever looks a few strips away, never crosses it.
//---------------------------------------------------------------------------
struct Band
{
	float s;
	vec2 g;
	float L;
	vec2 gL;
};

float thetaOf( vec2 p )
{
	vec2 q = turn( p - Centre, -LayoutTurn );
	return atan( q.y, q.x );
}

Band layoutBand( vec2 p, float thetaRef )
{
	vec2 q = turn( p - Centre, -LayoutTurn );
	float r     = max( length( q ), 1.0e-6 );
	vec2 radial = q / r;
	vec2 around = vec2( -radial.y, radial.x );
	float theta = thetaRef + wrapAngle( atan( q.y, q.x ) - thetaRef );

	Band b;
	b.L  = 1.0 / Bands;
	b.gL = vec2( 0.0 );
	vec2 g  = vec2( Bands, 0.0 );
	vec2 gL = vec2( 0.0 );
	if( Layout == 0 )
		b.s = q.x * Bands;
	else if( Layout == 1 )
	{
		b.s = r * Bands;
		g   = radial * Bands;
	}
	else if( Layout == 2 )
	{
		//s = k ( theta + c ln( r / r0 ) ), k = Blades / 2 pi. Then
		//|grad s| = k sqrt( 1 + c^2 ) / r, and L = 1 / |grad s| keeps every
		//blade's slope at Depth, the way a paper fan's folds are.
		float k    = BladeCount / TAU;
		float root = sqrt( 1.0 + CurveTan * CurveTan );
		b.s  = k * ( theta + CurveTan * log( r / 0.5 ) );
		g    = k * ( around + CurveTan * radial ) / r;
		b.L  = r / ( k * root );
		gL   = radial / ( k * root );
	}
	else if( Layout == 3 )
	{
		b.s = r * Bands + ArmCount * theta / TAU;
		g   = radial * Bands + around * ( ArmCount / ( TAU * r ) );
	}
	else if( Layout == 4 )
	{
		float w = TAU / Wavelength;
		b.s = ( q.x + Amplitude * sin( w * q.y ) ) * Bands;
		g   = Bands * vec2( 1.0, Amplitude * w * cos( w * q.y ) );
	}
	else
	{
		//The n-gon's own distance: the largest projection on its n edge
		//normals, which is the projection on the nearest one.
		float sector = TAU / SideCount;
		float phi    = sector * floor( atan( q.y, q.x ) / sector + 0.5 );
		vec2 m       = vec2( cos( phi ), sin( phi ) );
		b.s = dot( q, m ) * Bands;
		g   = m * Bands;
	}
	b.g  = turn( g, LayoutTurn );
	b.gL = turn( gL, LayoutTurn );

	if( WarpAmount > 0.0 )
	{
		vec3 w = warpField( p );
		b.s += WarpAmount * w.x;
		b.g += WarpAmount * w.yz;
	}
	return b;
}

//---------------------------------------------------------------------------
// The fold profile of one strip, u = fract( s ):
//   x  the strip's own height, in strip widths
//   y  its slope, dP/du
//   z  the level (Terrace: the step count; 0 for the rest)
//---------------------------------------------------------------------------
const float kCurlLimit = 0.995;//the roll's last 0.5% goes on straight, not vertical

vec3 profile( float s )
{
	float level = floor( s );
	float u     = s - level;
	if( Profile == 0 )
		return vec3( 0.5 - abs( u - 0.5 ), u < 0.5 ? 1.0 : -1.0, 0.0 );
	if( Profile == 1 )
		return vec3( u, 1.0, 0.0 );
	if( Profile == 2 )
	{
		if( Bend <= 0.0 )
			return vec3( 0.0 );
		float t = ( u - ( 1.0 - Bend ) ) / Bend;
		if( t <= 0.0 )
			return vec3( 0.0 );
		float tc    = min( t, kCurlLimit );
		float root  = sqrt( 1.0 - tc * tc );
		float slope = tc / root;
		return vec3( Bend * ( 1.0 - root ) + Bend * ( t - tc ) * slope, slope, 0.0 );
	}
	//Terrace: flat, one level up per strip, the rise taken over a rounded
	//bevel of Bevel strips (a wall at Bevel 0).
	if( Bevel > 0.0 && u < Bevel )
	{
		float t = u / Bevel;
		return vec3( -( 1.0 - t ) * ( 1.0 - t ), 2.0 * ( 1.0 - t ) / Bevel, level );
	}
	return vec3( 0.0, 0.0, level );
}

//The most a strip rises above its own lowest point, in strip widths.
float profileTop()
{
	if( Profile == 0 )
		return 0.5;
	if( Profile == 2 )
		return Bend;
	return 1.0;
}
)";

//===========================================================================
// The sheet: light, shadow, paper. One shader for both plugins; the Over
// compiles it with FANFOLD_OVER.
//===========================================================================
const char* const kSheetFragment = R"(
uniform vec3 Lamp;           //unit, towards the lamp
uniform float LampElevation; //radians
uniform float LampSize;      //radians, the lamp's angular radius
uniform float Ambient;
uniform int ShadowSteps;
uniform float ReachStrips;   //the march never looks further than this

uniform vec3 Shadow0, Paper0, High0; //the strips' ramp, sRGB
uniform vec3 Shadow1, Paper1, High1; //Alternate's, for the odd strips
uniform float Alternate;
uniform float Grain;

uniform int TestView;        //0 the picture; 1 s at the pixel; 2 the light at the pixel

#ifdef FANFOLD_OVER
uniform sampler2D Held;      //rgb the clip's colour, a its luma: blurred, held
uniform vec2 HeldTexel;      //one held texel, in its own uv
uniform sampler2D ClipIn;
uniform vec2 ClipMaxUV;
uniform float LayoutMix;
uniform float MixAmount;
uniform int PrintMode;
#endif

in vec2 uv;
out vec4 fragColour;

float aspect()
{
	return Raster.x / Raster.y;
}

#ifdef FANFOLD_OVER
vec2 uvOf( vec2 p )
{
	return vec2( p.x / aspect() + 0.5, p.y + 0.5 );
}

//s from the clip: Bands times the held luma, plus Layout Mix of the layout.
//The luma's gradient is a central difference across one held texel, half a
//texel either side: on a bilinear texture that is the slope averaged over a
//texel, which is continuous, so the light has no facets at texel edges.
Band bandAt( vec2 p, float thetaRef )
{
	vec2 at = uvOf( p );
	vec2 dx = vec2( 0.5 * HeldTexel.x, 0.0 ), dy = vec2( 0.0, 0.5 * HeldTexel.y );
	float y = texture( Held, at ).a;
	vec2 dy_dp = vec2( ( texture( Held, at + dx ).a - texture( Held, at - dx ).a ) / ( HeldTexel.x * aspect() ),
	                   ( texture( Held, at + dy ).a - texture( Held, at - dy ).a ) / HeldTexel.y );
	Band b;
	b.s = Bands * y;
	b.g = Bands * dy_dp;
	if( LayoutMix > 0.0 )
	{
		Band l = layoutBand( p, thetaRef );
		b.s += LayoutMix * l.s;
		b.g += LayoutMix * l.g;
	}
	//The strip is as wide as the clip makes it here, and no wider than the
	//frame: where the picture is flat the paper is flat.
	b.L  = 1.0 / max( length( b.g ), 1.0 );
	b.gL = vec2( 0.0 );
	return b;
}
#else
Band bandAt( vec2 p, float thetaRef )
{
	return layoutBand( p, thetaRef );
}
#endif

//The height of the sheet at q, relative to the levels at the pixel: a
//terrace's level counts in the pixel's own strip width Lp.
float heightAt( vec2 q, float Lp, float thetaRef )
{
	Band b = bandAt( q, thetaRef );
	vec3 P = profile( b.s - Phase );
	return Depth * ( b.L * P.x + Lp * P.z );
}

//---------------------------------------------------------------------------
// The lamp's visible fraction. March towards the lamp over the height field,
// keeping the steepest rise seen: that is the horizon's elevation beta in the
// lamp's azimuth. A disc lamp of angular radius LampSize centred at the
// lamp's elevation is cut by that horizon in a straight line, so the visible
// fraction is the disc's segment above it. At Lamp Size 0 it is a step.
//
// The march is ShadowSteps even samples, then three halvings about the
// steepest. It is bounded: no further than the tallest the sheet can stand
// above this point over tan( elevation - size ), and never more than
// ReachStrips of this strip's width. A terrace further up than that casts
// nothing here.
//---------------------------------------------------------------------------
float visibility( vec2 p, float h0, float Lp, float thetaRef )
{
	float flatLen = length( Lamp.xy );
	if( Depth <= 0.0 || flatLen < 1.0e-5 )
		return 1.0;
	vec2 towards = Lamp.xy / flatLen;
	float low    = max( LampElevation - LampSize, 0.5 * LampElevation );
	float relief = Depth * Lp * ( Profile == 3 ? ReachStrips : profileTop() );
	float reach  = min( relief / tan( low ), ReachStrips * Lp );
	if( reach <= 0.0 )
		return 1.0;

	float stride = reach / float( ShadowSteps );
	float rise   = -1.0e9;
	float best   = stride;
	for( int i = 1; i <= ShadowSteps; ++i )
	{
		float t = stride * float( i );
		float r = ( heightAt( p + towards * t, Lp, thetaRef ) - h0 ) / t;
		if( r > rise )
		{
			rise = r;
			best = t;
		}
	}
	//A sharp edge (a louvre's wall, a terrace's step) falls between two
	//samples. Climb towards it, halving the stride three times: the horizon
	//is then found to an eighth of a step.
	for( int j = 0; j < 3; ++j )
	{
		stride *= 0.5;
		for( int side = -1; side <= 1; side += 2 )
		{
			float t = best + float( side ) * stride;
			if( t <= 0.0 || t > reach )
				continue;
			float r = ( heightAt( p + towards * t, Lp, thetaRef ) - h0 ) / t;
			if( r > rise )
			{
				rise = r;
				best = t;
			}
		}
	}
	float beta = atan( rise );
	if( LampSize <= 0.0 )
		return beta < LampElevation ? 1.0 : 0.0;
	float x = clamp( ( LampElevation - beta ) / LampSize, -1.0, 1.0 );
	return 1.0 - ( acos( x ) - x * sqrt( 1.0 - x * x ) ) / PI;
}

//---------------------------------------------------------------------------
// Paper fibre: a fixed-scale noise in frame heights, so it is the same paper
// at any raster. It perturbs the albedo, and (at a fraction) the slope.
//---------------------------------------------------------------------------
const float kGrainCells = 700.0;   //cells per frame height, for the slope
const float kGrainSlope = 0.00012; //height per unit noise, frame heights

vec2 grainSlope( vec2 p )
{
	return kGrainSlope * kGrainCells * valueNoise( p * kGrainCells, 5u, false ).yz;
}

float grainAlbedo( vec2 p )
{
	float speck = valueNoise( p * 1100.0, 9u, false ).x;
	float fibre = valueNoise( vec2( p.x * 260.0, p.y * 1300.0 ), 13u, false ).x;
	return 0.55 * speck + 0.45 * fibre;
}

struct Lit
{
	float shade; //normalised: flat paper is exactly 1
	float V;     //the lamp's visible fraction
	float nl;    //n . L
	float s;     //the band coordinate after Flow
	float odd;   //1 on an odd strip
	float width; //the strip's width in pixels
};

float flatShade()
{
	return Ambient + ( 1.0 - Ambient ) * sin( LampElevation );
}

Lit light( vec2 p )
{
	float thetaRef = thetaOf( p );
	Band b  = bandAt( p, thetaRef );
	float s = b.s - Phase;
	vec3 P  = profile( s );
	vec2 gh = Depth * ( b.L * P.y * b.g + P.x * b.gL );
	if( Grain > 0.0 )
		gh += Grain * grainSlope( p );
	vec3 n = normalize( vec3( -gh, 1.0 ) );

	Lit l;
	l.nl    = max( dot( n, Lamp ), 0.0 );
	//TestView 1 reads the band coordinate alone: no march for it.
	l.V     = l.nl > 0.0 && TestView != 1 ? visibility( p, Depth * b.L * ( P.x + P.z ), b.L, thetaRef ) : 1.0;
	l.shade = ( Ambient + ( 1.0 - Ambient ) * l.nl * l.V ) / flatShade();
	l.s     = s;
	l.odd   = float( int( P.z == 0.0 ? floor( s ) : P.z ) & 1 );
	l.width = Raster.y / max( length( b.g ), 1.0e-6 );
	return l;
}

//The three-stop ramp: 0 the Shadow colour, 1 the Paper, the brightest shade
//the lamp can give (a face square on to it) the Highlight.
vec3 ramp( float shade, vec3 lo, vec3 mid, vec3 hi )
{
	if( shade <= 1.0 )
		return mix( lo, mid, clamp( shade, 0.0, 1.0 ) );
	float top = 1.0 / flatShade();
	return mix( mid, hi, clamp( ( shade - 1.0 ) / max( top - 1.0, 1.0e-4 ), 0.0, 1.0 ) );
}

//Rotated-grid supersampling, four samples a pixel: scores and shadow edges
//are antialiased by coverage, the AA the checks measure.
const vec2 kSamples[ 4 ] = vec2[ 4 ]( vec2( 0.125, 0.375 ), vec2( 0.375, -0.125 ), vec2( -0.125, -0.375 ),
                                      vec2( -0.375, 0.125 ) );

void main()
{
	vec2 pixel = gl_FragCoord.xy - ViewOrigin;
	vec2 p0    = ( pixel - 0.5 * Raster ) / Raster.y;

	vec3 s0 = Shadow0, m0 = Paper0, h0 = High0, s1 = Shadow1, m1 = Paper1, h1 = High1;
#ifdef FANFOLD_OVER
	vec4 clip = texture( ClipIn, ( pixel / Raster ) * ClipMaxUV );
	if( PrintMode != 0 )
	{
		vec3 c = clamp( texture( Held, uvOf( p0 ) ).rgb, 0.0, 1.0 );
		s0 = 0.18 * c;
		m0 = c;
		h0 = mix( c, vec3( 1.0 ), 0.55 );
		s1 = 0.1 * c;
		m1 = 0.55 * c;
		h1 = h0;
	}
#endif

	if( TestView != 0 )
	{
		Lit l      = light( p0 );
		fragColour = TestView == 1 ? vec4( l.s, fract( l.s ), l.odd, l.width ) : vec4( l.shade, l.V, l.nl, 1.0 );
		return;
	}

	vec3 sum = vec3( 0.0 );
	vec3 plain = mix( m0, m1, 0.5 * Alternate );
	for( int k = 0; k < 4; ++k )
	{
		Lit l    = light( ( pixel + kSamples[ k ] - 0.5 * Raster ) / Raster.y );
		vec3 c   = mix( ramp( l.shade, s0, m0, h0 ), ramp( l.shade, s1, m1, h1 ), Alternate * l.odd );
		//A strip under a pixel and a half wide can only alias: it fades to
		//the paper's own colour by three.
		sum += mix( plain, c, smoothstep( 1.5, 3.0, l.width ) );
	}
	vec3 colour = 0.25 * sum;
	if( Grain > 0.0 )
		colour *= 1.0 + 0.12 * Grain * grainAlbedo( p0 );
	colour = clamp( colour, 0.0, 1.0 );

#ifdef FANFOLD_OVER
	fragColour = vec4( mix( clip.rgb, colour, MixAmount ), mix( clip.a, 1.0, MixAmount ) );
#else
	fragColour = vec4( colour, 1.0 );
#endif
}
)";

//===========================================================================
// The Over's three passes before the sheet.
//===========================================================================

//The clip, and its luma (Rec. 709 weights on the values as delivered), at
//the blur's level: 2^lod clip texels on a side are averaged into one, Box
//bilinear taps a side each landing on a texel corner, so each tap is the
//exact mean of a 2x2 block. Box 0 reads the clip once (lod 0). Luma is linear
//in rgb, so the mean's luma is the mean luma.
const char* const kLumaFragment = R"(
uniform sampler2D ClipIn;
uniform vec2 ClipMaxUV;
uniform vec2 ClipTexel;
uniform int Box;
in vec2 uv;
out vec4 fragColour;
void main()
{
	vec2 at = uv * ClipMaxUV;
	vec4 c  = vec4( 0.0 );
	if( Box == 0 )
		c = texture( ClipIn, at );
	else
	{
		for( int j = 0; j < Box; ++j )
			for( int i = 0; i < Box; ++i )
				c += texture( ClipIn, at + ClipTexel * vec2( float( 2 * i + 1 - Box ), float( 2 * j + 1 - Box ) ) );
		c /= float( Box * Box );
	}
	fragColour = vec4( c.rgb, dot( c.rgb, vec3( 0.2126, 0.7152, 0.0722 ) ) );
}
)";

//Horizontal Gaussian at the level's own size. Radius 0 is a copy.
const char* const kBlurFragment = R"(
uniform sampler2D Source;
uniform float Lod;
uniform vec2 Step;
uniform int Radius;
uniform float Sigma;
in vec2 uv;
out vec4 fragColour;
void main()
{
	if( Radius == 0 )
	{
		fragColour = textureLod( Source, uv, Lod );
		return;
	}
	vec4 sum   = vec4( 0.0 );
	float total = 0.0;
	for( int i = -Radius; i <= Radius; ++i )
	{
		float w = exp( -0.5 * float( i * i ) / ( Sigma * Sigma ) );
		sum += w * textureLod( Source, uv + Step * float( i ), Lod );
		total += w;
	}
	fragColour = sum / total;
}
)";

//Vertical Gaussian, then the one-pole: held = held + Alpha ( now - held ).
//Previous is read by uv, so after a resize it is resampled, not lost.
const char* const kHoldFragment = R"(
uniform sampler2D Source;
uniform sampler2D Previous;
uniform vec2 Step;
uniform int Radius;
uniform float Sigma;
uniform float Alpha;
in vec2 uv;
out vec4 fragColour;
void main()
{
	vec4 now = vec4( 0.0 );
	if( Radius == 0 )
		now = texture( Source, uv );
	else
	{
		float total = 0.0;
		for( int i = -Radius; i <= Radius; ++i )
		{
			float w = exp( -0.5 * float( i * i ) / ( Sigma * Sigma ) );
			now += w * texture( Source, uv + Step * float( i ) );
			total += w;
		}
		now /= total;
	}
	//Written as prev + Alpha ( now - prev ), not mix(): when the clip is
	//still, now - prev is exactly 0 and the held luma stops moving, bit for
	//bit, instead of wandering by an ulp a frame.
	if( Alpha >= 1.0 )
		fragColour = now;
	else
	{
		vec4 prev  = texture( Previous, uv );
		fragColour = prev + Alpha * ( now - prev );
	}
}
)";

std::string SheetSource( bool over )
{
	std::string text = kVersion;
	if( over )
		text += kOverDefine;
	return text + kLibrary + kSheetFragment;
}

std::string PassSource( const char* piece )
{
	return std::string( kVersion ) + piece;
}

} // namespace fanfold::shaders
