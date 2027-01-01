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
    bool isNew;
} ModSettings;

extern ModSettings gModSettings;

// Everything of the mod, except for the program itself, is in this folder of the
// game. Deleting the folder is the way to remove the mod.
#define MOD_FOLDER "Versao Definitiva PT-BR"

// The same number is in `os/windows/fallout-ce.rc`.
#define MOD_VERSION "1.1.0"

// Returns the path of a file of the mod. Files are next to the game if there is
// no such folder. The result is valid until the next call.
const char* modGetPath(const char* name);

// Tells the game where are the texts and pictures of the mod.
void modUseFiles();

// Changes settings of the game which do not fit this version. The language stays
// in memory only, see `gconfig_set_language`.
void modPrepareGame();
void modLogFiles();

void modSettingsLoad();
bool modSettingsSave();
void modSettingsGetVideoOptions(VideoOptions* video_options);

// Turns on high definition if the video card is good enough.
void modSettingsStartHd();

} // namespace fallout

#endif /* FALLOUT_GAME_MODCFG_H_ */
