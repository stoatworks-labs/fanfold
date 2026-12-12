#include "Fanfold.h"

/**
    The source: a sheet of paper scored into strips, folded, under a lamp.

    Listed directly in the FanfoldSource target, not in fanfold_core: both
    plugins share the class and not the `CFFGLPluginInfo` below, and putting
    either registration in the shared library would register both plugins
    into both bundles. The core is an OBJECT library because this registers
    itself from a file-scope constructor nothing references (see
    CMakeLists.txt).

    `SW Fanfold` is ten characters; the FFGL name field is char[ 16 ] and not
    null-terminated. `oxbow probe` reads it back the way a host does.
*/
namespace
{
class FanfoldSource : public fanfold::FanfoldPlugin
{
public:
	FanfoldSource() :
		FanfoldPlugin( false )
	{
	}
};
} // namespace

static CFFGLPluginInfo PluginInfo(
	PluginFactory< FanfoldSource >,// Create method
	"FN01",                        // Plugin unique ID of maximum length 4
	"SW Fanfold",                  // Plugin name
	2,                             // API major version number
	1,                             // API minor version number
	0,                             // Plugin major version number
	1,                             // Plugin minor version number
	FF_SOURCE,                     // Plugin type
	"A sheet of paper scored into strips and folded, under one raking lamp: spirals, fans, rings, waves and "
	"stacked terraces of shaded paper.\n\n"
	"Nothing is painted. Each strip's light-to-dark ramp is Lambert's law on a tilted face, and each hard dark "
	"step is the shadow one strip's raised edge casts on the next. Layout says how the scores run, Profile how "
	"each strip is folded, the Lamp where the light comes from, and the Palette what the paper is.",
	"Fanfold FFGL source"          // About
);

extern "C" const char* FanfoldSourceBuildStamp()
{
	return "fanfold " FANFOLD_VERSION " source, built " __DATE__ " " __TIME__;
}
