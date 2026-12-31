#ifndef FALLOUT_GAME_MODCFG_H_
#define FALLOUT_GAME_MODCFG_H_

#include "plib/gnw/svga_types.h"

namespace fallout {

// PT-BR: settings of this version of the game, stored in `fallout-ptbr.ini`.
// All of them can be changed in the game itself, see `modopt.cc`.
typedef struct ModSettings {
    int monitor;
    int width;
    int height;
    int scale;
    int windowMode;
    bool exclusive;
    bool sharpFilter;
    bool clearText;
    bool smoothMovies;
    bool hd;
    int fixedScreens;
    int ifaceBarWidth;
    int ifaceSideArt;
    bool ifaceSidesFromEdge;
    bool absoluteMouse;
    bool autosave;
    bool highlight;
    bool skipIntro;
    bool tips;
    int tipsSeen;
    bool log;
} ModSettings;

extern ModSettings gModSettings;

void modSettingsLoad();
bool modSettingsSave();
void modSettingsGetVideoOptions(VideoOptions* video_options);

// Turns on high definition if the video card is good enough.
void modSettingsStartHd();

} // namespace fallout

#endif /* FALLOUT_GAME_MODCFG_H_ */
