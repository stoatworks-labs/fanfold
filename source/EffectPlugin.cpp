#include "Fanfold.h"

/**
    The Over: the same folded sheet, scored along the clip's own brightness.
    A face or a body becomes stacked, shaded paper strips following its shape.

    Listed directly in the FanfoldEffect target, not in fanfold_core (see
    SourcePlugin.cpp). `SW Fanfold Over` is fifteen characters of the sixteen.
*/
namespace
{
class FanfoldOver : public fanfold::FanfoldPlugin
{
public:
	FanfoldOver() :
		FanfoldPlugin( true )
	{
	}
};
} // namespace

static CFFGLPluginInfo PluginInfo(
	PluginFactory< FanfoldOver >,// Create method
	"FN02",                      // Plugin unique ID of maximum length 4
	"SW Fanfold Over",           // Plugin name
	2,                           // API major version number
	1,                           // API minor version number
	0,                           // Plugin major version number
	1,                           // Plugin minor version number
	FF_EFFECT,                   // Plugin type
	"The clip, usually a live camera, decides where paper folds fall. Its brightness, smoothed, is the map the "
	"sheet was scored along, so a face or a body becomes stacked strips of shaded paper following its shape, "
	"lit by one raking lamp.\n\n"
	"Bands is the strips from black to white; Smooth blurs the picture first and Hold steadies it against "
	"camera noise. Layout Mix adds the source's own pattern through the figure. Print tints the paper with "
	"the clip's colour. Mix 0 is the clip untouched.",
	"Fanfold Over FFGL effect"   // About
);

extern "C" const char* FanfoldOverBuildStamp()
{
	return "fanfold " FANFOLD_VERSION " Over, built " __DATE__ " " __TIME__;
}
