#ifndef FALLOUT_PLIB_GNW_SVGA_H_
#define FALLOUT_PLIB_GNW_SVGA_H_

#include <string>
#include <vector>

#include <SDL.h>

#include "fps_limiter.h"
#include "plib/gnw/rect.h"
#include "plib/gnw/svga_types.h"

namespace fallout {

extern Rect scr_size;
extern ScreenBlitFunc* scr_blit;

extern SDL_Window* gSdlWindow;
extern SDL_Surface* gSdlSurface;
extern SDL_Renderer* gSdlRenderer;
extern SDL_Surface* gSdlTextureSurface;
extern FpsLimiter sharedFpsLimiter;

void GNW95_SetPaletteEntries(unsigned char* a1, int a2, int a3);
void GNW95_SetPalette(unsigned char* palette);
void GNW95_ShowRect(unsigned char* src, unsigned int src_pitch, unsigned int a3, unsigned int src_x, unsigned int src_y, unsigned int src_width, unsigned int src_height, unsigned int dest_x, unsigned int dest_y);

bool svga_init(VideoOptions* video_options);
void svgaHideWindow();
void svga_exit();
int screenGetWidth();
int screenGetHeight();
void handleWindowSizeChanged();
void renderPresent();

// PT-BR: resolves automatic values (0) in video options using actual monitor.
void svgaResolveVideoOptions(VideoOptions* video_options);
void svgaToggleFullscreen();
void svgaSetWindowMode(int mode);
int svgaGetWindowMode();
void svgaSetDisplay(int display);
int svgaGetDisplay();
void svgaSetSharpFilter(bool enabled);
void svgaSetSmoothMovies(bool enabled);
void svgaSetHd(bool enabled);
bool svgaIsHdEnabled();
bool svgaIsHdAvailable();

// PT-BR: high resolution picture which is shown under the game screen, pixels
// with color 0 are transparent. `NULL` removes it.
void svgaSetUnderlay(const unsigned char* data, int width, int height);

// PT-BR: area of the screen available for the mouse, it's smaller than
// `scr_size` when an old fixed screen is enlarged.
extern Rect scr_view;

// PT-BR: old 640x480 screens (menu, movies, character creation).
void svgaUpdateView();
int svgaGetFixedScreenMode();
void svgaSetFixedScreenMode(int mode);
int svgaGetFixedScreenVisibleRows(int rows);
void svgaSetSplash(bool enabled);
bool svgaWindowToScreen(int* x, int* y);

// PT-BR: draws what is on the sides of old screens on a wide monitor.
typedef bool(SideArtFunc)(int width, int height, unsigned char* left, unsigned char* right);
void svgaSetSideArtFunc(SideArtFunc* func);

// PT-BR: number of black columns in the movie itself.
void svgaSetPictureEdges(int left, int right);

// PT-BR: subtitle over a movie or a picture, `NULL` removes it.
void svgaSetSubtitle(const char* text);

// PT-BR: lines which go up over a picture, like credits. They are drawn at the
// resolution of the monitor.
struct RollingLine {
    std::string text;
    int font;
    // Index in the palette.
    int color;
    // Rows with capital letters, relative to the first line.
    int top;
    int bottom;
};

// Texts are drawn at the resolution of the monitor, `scalePtr` is the size of one
// pixel of the game.
bool svgaIsHdTextActive(double* scalePtr);
// `NULL` removes lines. They have to exist while they are shown.
void svgaSetRollingLines(const std::vector<RollingLine>* lines);
// Number of rows since the first line appeared at the bottom.
void svgaSetRollingPosition(double rows);

// PT-BR: fades the picture to a single color and back without drawing it again.
void svgaBeginFade(const unsigned char* palette, const unsigned char* color);
void svgaSetFade(double value);
void svgaEndFade();

} // namespace fallout

#endif /* FALLOUT_PLIB_GNW_SVGA_H_ */
