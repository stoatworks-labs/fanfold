#pragma once

#include "Controls.h"
#include "PassBuffer.h"

#include <FFGLSDK.h>

// After FFGLSDK.h, which is where FFUInt32 comes from.
#include "StoatworksAboutParams.h"

#include <string>

namespace fanfold
{
/// What a frame drew with, for the harness and the log.
struct FrameState
{
	double phase      = 0.0;///< Flow's strips, reduced modulo 2
	double flowTotal  = 0.0;///< Flow's strips, not reduced (Free only; for the harness)
	double layoutTurn = 0.0;///< degrees: Angle + Spin so far
	double azimuth    = 0.0;///< degrees: Azimuth + Orbit so far
	double warpX = 0.0, warpY = 0.0;
	int shadowSteps   = 0;
	int width = 0, height = 0;
	// The Over's blur and hold.
	int heldWidth = 0, heldHeight = 0, lod = 0, radius = 0;
	double sigmaTexels = 0.0, alpha = 1.0;
};

/// The march's step count, from the raster's height: about one step every
/// 24 lines, 16 to 48. The harness derives its shadow tolerance from it.
int ShadowStepsFor( int height );
/// The march never looks further than this many of the pixel's strip widths.
constexpr double kReachStrips = 3.0;

/// Test flags (harness only). Each makes the plugin wrong on purpose.
enum TestFlag : int
{
	kTestFloatClock   = 1,///< Flow's phase from the absolute clock, in float: the overflow bug
	kTestResetOnResize = 2,///< the phase restarts when the raster changes
	kTestClearOnResize = 4,///< the Over's held luma restarts when its size changes
};

/**
    The plugin: the source (`isEffect` false), a sheet of paper scored into
    strips, folded and lit; and the Over (`isEffect` true), the same sheet
    scored along the clip's own brightness. One class, two registrations; see
    SourcePlugin.cpp and EffectPlugin.cpp.

    Host indices are NOT ParamIds: each plugin declares its own dense list,
    `HostOrder( isEffect )`. The host-facing calls translate; everything
    inside works in ParamIds.

    Every phase is reduced in double on the CPU, relative to the frame:
    Resolume's clock has been seen at ~5e8 ms, where a float resolves 0.03 s.
*/
class FanfoldPlugin : public CFFGLPlugin
{
public:
	explicit FanfoldPlugin( bool isEffect );
	~FanfoldPlugin() override = default;

	FFResult InitGL( const FFGLViewportStruct* viewport ) override;
	FFResult ProcessOpenGL( ProcessOpenGLStruct* input ) override;
	FFResult DeInitGL() override;

	FFResult SetFloatParameter( unsigned int index, float value ) override;
	float GetFloatParameter( unsigned int index ) override;
	char* GetTextParameter( unsigned int index ) override;
	/// The base class's stub fails, and a failed default deletes the instance
	/// -- so without this no real host can load the plugin.
	FFResult SetTextParameter( unsigned int index, const char* value ) override;
	/// The value in its unit ("35°", "0.15 s"), resolved from the parameter
	/// array on demand: Arena asks before the first frame and before a new
	/// value reaches the render thread (fleet-notes, param surface).
	char* GetParameterDisplay( unsigned int index ) override;
	FFResult SetTime( double time ) override;
	void SetBeatInfo( float bpm, float barPhase ) override;

	bool IsEffect() const
	{
		return isEffect;
	}
	unsigned int ParamCount() const
	{
		return static_cast< unsigned int >( hostOrder.size() );
	}
	int HostIndexOf( unsigned int id ) const
	{
		return id < PT_COUNT ? idToHost[ id ] : -1;
	}
	void SetById( unsigned int id, float value );
	float GetById( unsigned int id ) const
	{
		return id < PT_COUNT ? params[ id ] : 0.0f;
	}

	//-------------------------------------------------------------------
	// For the harness. Nothing in the plugin's own operation calls these.
	//-------------------------------------------------------------------
	void SetClockScaleForTest( double scale )
	{
		clockScale = scale;
	}
	void SetTestFlagsForTest( int flags )
	{
		testFlags = flags;
	}
	/// 0 the picture; 1 (s, fract s, odd, strip width px) at each pixel's
	/// centre; 2 (shade, V, n.L) there. The sheet shader's own outputs.
	void SetTestViewForTest( int view )
	{
		testView = view;
	}
	const FrameState& LastFrame() const
	{
		return frameState;
	}
	GLuint HeldTextureID() const
	{
		return held[ heldCurrent ].TextureID();
	}

private:
	void UpdateClock();

	const bool isEffect;
	const std::vector< unsigned int >& hostOrder;
	int idToHost[ PT_COUNT ];
	float params[ PT_COUNT ] = {};
	std::string displayValue;

	ffglex::FFGLShader sheetShader, lumaShader, blurShader, holdShader;
	ffglex::FFGLScreenQuad quad;
	PassBuffer luma, blurred, held[ 2 ];
	int heldCurrent = 0;
	bool heldValid  = false;

	//Motion, in double.
	double flowPhase = 0.0, flowTotal = 0.0, spinAngle = 0.0, orbitAngle = 0.0;
	double warpX = 0.0, warpY = 0.0;
	int lastWidth = 0, lastHeight = 0;

	//The host's tempo: its bars counted from the bar phase wrapping.
	bool beatSeen       = false;
	float hostBpm       = 120.0f;
	double lastBarPhase = -1.0;
	double barsCounted  = 0.0;
	double hostBarPhase = 0.0;
	double ownBeats     = 0.0;

	//Time. Resolume sends milliseconds, harnesses seconds: voted on.
	double hostTime = -1.0, lastRawTime = -1.0, lastWallTime = -1.0, wallStart = -1.0;
	double clockScale = 0.0;
	int secondsVotes = 0, millisVotes = 0;
	double now = 0.0, lastNow = -1.0;
	bool settledJump = false;

	FrameState frameState;
	int testFlags = 0;
	int testView  = 0;
};

} // namespace fanfold
