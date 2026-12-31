#include "plib/gnw/svga.h"

#if _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "plib/gnw/debug.h"
#include "plib/gnw/dxinput.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/grbuf.h"
#include "plib/gnw/hd.h"
#include "plib/gnw/hdtext.h"
#include "plib/gnw/textmap.h"
#include "plib/gnw/mouse.h"
#include "plib/gnw/smooth.h"
#include "plib/gnw/winmain.h"
#ifdef FALLOUT_SELFTEST
#include "selftest.h"
#endif

namespace fallout {

static bool createRenderer(int width, int height);
static void destroyRenderer();
static bool getOutputSize(int* width, int* height);

static int gFixedScreenMode = FIXED_SCREEN_MODE_BORDERS;

// High resolution picture under the game screen.
static unsigned char* gUnderlayData = NULL;
static bool gUnderlayIsNew = false;
static bool gUnderlayUsesColor[256];
static int gUnderlayWidth = 0;
static int gUnderlayHeight = 0;
static SDL_Texture* gSdlUnderlayTexture = NULL;
static SDL_Texture* gSdlTransparentTexture = NULL;
static SDL_Color gUnderlayColors[256];

// screen rect
Rect scr_size;

// PT-BR: visible part of the screen.
Rect scr_view;

// 0x6ACA18
ScreenBlitFunc* scr_blit = GNW95_ShowRect;

SDL_Window* gSdlWindow = NULL;
SDL_Surface* gSdlSurface = NULL;
SDL_Renderer* gSdlRenderer = NULL;
SDL_Surface* gSdlTextureSurface = NULL;

// TODO: Remove once migration to update-render cycle is completed.
FpsLimiter sharedFpsLimiter;

// 0x4CB310
void GNW95_SetPaletteEntries(unsigned char* palette, int start, int count)
{
    if (gSdlSurface != NULL && gSdlSurface->format->palette != NULL) {
        SDL_Color colors[256];

        if (count != 0) {
            for (int index = 0; index < count; index++) {
                colors[index].r = palette[index * 3] << 2;
                colors[index].g = palette[index * 3 + 1] << 2;
                colors[index].b = palette[index * 3 + 2] << 2;
                colors[index].a = 255;
            }
        }

        SDL_SetPaletteColors(gSdlSurface->format->palette, colors, start, count);
        SDL_BlitSurface(gSdlSurface, NULL, gSdlTextureSurface, NULL);
    }
}

// 0x4CB568
void GNW95_SetPalette(unsigned char* palette)
{
    if (gSdlSurface != NULL && gSdlSurface->format->palette != NULL) {
        SDL_Color colors[256];

        for (int index = 0; index < 256; index++) {
            colors[index].r = palette[index * 3] << 2;
            colors[index].g = palette[index * 3 + 1] << 2;
            colors[index].b = palette[index * 3 + 2] << 2;
            colors[index].a = 255;
        }

        SDL_SetPaletteColors(gSdlSurface->format->palette, colors, 0, 256);
        SDL_BlitSurface(gSdlSurface, NULL, gSdlTextureSurface, NULL);
    }
}

// 0x4CB850
void GNW95_ShowRect(unsigned char* src, unsigned int srcPitch, unsigned int a3, unsigned int srcX, unsigned int srcY, unsigned int srcWidth, unsigned int srcHeight, unsigned int destX, unsigned int destY)
{
    buf_to_buf(src + srcPitch * srcY + srcX, srcWidth, srcHeight, srcPitch, (unsigned char*)gSdlSurface->pixels + gSdlSurface->pitch * destY + destX, gSdlSurface->pitch);

    SDL_Rect srcRect;
    srcRect.x = destX;
    srcRect.y = destY;
    srcRect.w = srcWidth;
    srcRect.h = srcHeight;

    SDL_Rect destRect;
    destRect.x = destX;
    destRect.y = destY;
    SDL_BlitSurface(gSdlSurface, &srcRect, gSdlTextureSurface, &destRect);
}

// PT-BR: picture is first enlarged by an integer factor without filtering, then
// reduced to the final size with a linear filter. This keeps pixels sharp and
// even when the scale is not an integer (no jagged or uneven pixels).
static bool gSharpFilter = true;

// PT-BR: movies are enlarged with a smoothing filter, see `smooth.h`.
static bool gSmoothMovies = true;

// PT-BR: everything is enlarged by the video card, see `hd.h`.
static bool gHdEnabled = true;

// Texture which is created again when another size is needed.
typedef struct SizedTexture {
    SDL_Texture* texture;
    int width;
    int height;
} SizedTexture;

static SizedTexture gScreenTexture;
static SizedTexture gScaledTexture;
static SizedTexture gMovieTexture;
static std::vector<Uint32> gMovieFrame;

// What Alt+Enter switches to.
static int gLastWindowedMode = WINDOW_MODE_WINDOWED;

static int gWindowMode = WINDOW_MODE_FULLSCREEN;
static bool gExclusive = false;

// Rows of the window which are below the monitor, see `coverDisplay`.
static int gHiddenRows = 0;

void svgaResolveVideoOptions(VideoOptions* video_options)
{
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        return;
    }

    int displayCount = SDL_GetNumVideoDisplays();
    if (video_options->display < 0 || video_options->display >= displayCount) {
        video_options->display = 0;
    }

    int width = 1280;
    int height = 960;

    SDL_DisplayMode mode;
    if (SDL_GetDesktopDisplayMode(video_options->display, &mode) == 0) {
        width = mode.w;
        height = mode.h;
    }

    if (video_options->width <= 0 || video_options->height <= 0) {
        if (video_options->windowMode != WINDOW_MODE_FULLSCREEN) {
            // Leave some room for the task bar and window frame.
            width = width * 3 / 4;
            height = height * 3 / 4;
        }
        video_options->width = width;
        video_options->height = height;
    }

    if (video_options->scale <= 0) {
        // The largest integer factor which still shows a comfortable area.
        int scale = 1;
        while (video_options->width / (scale + 1) >= 800 && video_options->height / (scale + 1) >= 540) {
            scale++;
        }
        video_options->scale = scale;
    }

    video_options->width = std::max(video_options->width / video_options->scale, 640);
    video_options->height = std::max(video_options->height / video_options->scale, 480);
}

int svgaGetWindowMode()
{
    return gSdlWindow != NULL ? gWindowMode : WINDOW_MODE_FULLSCREEN;
}

// Usual window without frame which covers the whole monitor.
//
// PT-BR: OpenGL drivers on Windows take over the monitor when size of the window
// is exactly the same, then the game disappears after Alt+Tab. One more row,
// which is outside of the monitor, is enough to avoid it.
static void coverDisplay(int display)
{
#ifdef _WIN32
    SDL_Rect bounds;
    if (!gExclusive && SDL_GetDisplayBounds(display, &bounds) == 0) {
        gHiddenRows = 1;
        SDL_SetWindowBordered(gSdlWindow, SDL_FALSE);
        SDL_SetWindowPosition(gSdlWindow, bounds.x, bounds.y);
        SDL_SetWindowSize(gSdlWindow, bounds.w, bounds.h + gHiddenRows);
        SDL_SetWindowPosition(gSdlWindow, bounds.x, bounds.y);
        return;
    }
#endif
    SDL_SetWindowPosition(gSdlWindow, SDL_WINDOWPOS_CENTERED_DISPLAY(display), SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    SDL_SetWindowFullscreen(gSdlWindow, gExclusive ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_FULLSCREEN_DESKTOP);
}

// Makes the window as large as the monitor allows and puts it in the center.
static void placeWindow(int display)
{
    SDL_Rect bounds;
    if (SDL_GetDisplayUsableBounds(display, &bounds) == 0) {
        int width = scr_size.lrx + 1;
        int height = scr_size.lry + 1;
        double scale = std::min(bounds.w * 0.9 / width, bounds.h * 0.9 / height);
        if (scale >= 1.0) {
            scale = floor(scale * 4) / 4;
        }
        SDL_SetWindowSize(gSdlWindow, (int)(width * scale), (int)(height * scale));
        SDL_SetWindowPosition(gSdlWindow, SDL_WINDOWPOS_CENTERED_DISPLAY(display), SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    }
}

// The cursor is moved to the center of the window when it changes, this is not
// a movement of the mouse.
static void forgetMouseMotion()
{
    SDL_PumpEvents();
    SDL_GetRelativeMouseState(NULL, NULL);
}

void svgaSetWindowMode(int mode)
{
    if (mode != WINDOW_MODE_FULLSCREEN) {
        gLastWindowedMode = mode;
    }

    if (gSdlWindow == NULL || mode == gWindowMode) {
        return;
    }

    // The window was created with the size of the whole monitor.
    int display = std::max(SDL_GetWindowDisplayIndex(gSdlWindow), 0);
    gWindowMode = mode;
    if (mode == WINDOW_MODE_FULLSCREEN) {
        coverDisplay(display);
    } else {
        gHiddenRows = 0;
        SDL_SetWindowFullscreen(gSdlWindow, 0);
        SDL_SetWindowBordered(gSdlWindow, mode == WINDOW_MODE_BORDERLESS ? SDL_FALSE : SDL_TRUE);
        placeWindow(display);
    }
    forgetMouseMotion();
}

int svgaGetDisplay()
{
    return gSdlWindow != NULL ? std::max(SDL_GetWindowDisplayIndex(gSdlWindow), 0) : 0;
}

// Moves the game to another monitor.
void svgaSetDisplay(int display)
{
    if (gSdlWindow == NULL
        || display < 0
        || display >= SDL_GetNumVideoDisplays()
        || display == SDL_GetWindowDisplayIndex(gSdlWindow)) {
        return;
    }

    if (gWindowMode == WINDOW_MODE_FULLSCREEN) {
        if (gHiddenRows == 0) {
            SDL_SetWindowFullscreen(gSdlWindow, 0);
        }
        coverDisplay(display);
    } else {
        placeWindow(display);
    }
    forgetMouseMotion();
}

void svgaToggleFullscreen()
{
    svgaSetWindowMode(gWindowMode == WINDOW_MODE_FULLSCREEN ? gLastWindowedMode : WINDOW_MODE_FULLSCREEN);
}

void svgaSetSmoothMovies(bool enabled)
{
    gSmoothMovies = enabled;
}

void svgaSetSharpFilter(bool enabled)
{
    gSharpFilter = enabled;
}

void svgaSetHd(bool enabled)
{
    gHdEnabled = enabled;
    if (enabled) {
        hdInit(gSdlRenderer);
    }
}

bool svgaIsHdEnabled()
{
    return gHdEnabled;
}

// Is the video card fast enough at least for movies.
bool svgaIsHdAvailable()
{
    return hdGetCost(432, 320) < 40.0;
}

bool svga_init(VideoOptions* video_options)
{
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");

    // PT-BR: keep the game visible when the focus goes to another monitor.
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    gSharpFilter = video_options->sharpFilter;
    gSmoothMovies = video_options->smoothMovies;
    gHdEnabled = video_options->hd;
    gWindowMode = video_options->windowMode;
    gExclusive = video_options->exclusive;
    gHiddenRows = 0;
    gUseAbsoluteMouse = video_options->absoluteMouse;

    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        return false;
    }

    Uint32 windowFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI;

    if (video_options->windowMode == WINDOW_MODE_FULLSCREEN) {
        // PT-BR: borderless window at desktop resolution by default. It never
        // changes the monitor mode, which is what breaks the original engine
        // on Windows 10.
#ifdef _WIN32
        windowFlags |= gExclusive ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_BORDERLESS;
#else
        windowFlags |= gExclusive ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
    } else {
        gLastWindowedMode = video_options->windowMode;
        if (video_options->windowMode == WINDOW_MODE_BORDERLESS) {
            windowFlags |= SDL_WINDOW_BORDERLESS;
        }
    }

    int windowPosition = SDL_WINDOWPOS_CENTERED_DISPLAY(video_options->display);
    gSdlWindow = SDL_CreateWindow(GNW95_title, windowPosition, windowPosition,
        video_options->width * video_options->scale,
        video_options->height * video_options->scale,
        windowFlags);
    if (gSdlWindow == NULL) {
        return false;
    }

    if ((windowFlags & SDL_WINDOW_FULLSCREEN) == 0 && video_options->windowMode == WINDOW_MODE_FULLSCREEN) {
        coverDisplay(video_options->display);
    }

    if (!createRenderer(video_options->width, video_options->height)) {
        destroyRenderer();

        SDL_DestroyWindow(gSdlWindow);
        gSdlWindow = NULL;

        return false;
    }

    gSdlSurface = SDL_CreateRGBSurface(0,
        video_options->width,
        video_options->height,
        8,
        0,
        0,
        0,
        0);
    if (gSdlSurface == NULL) {
        destroyRenderer();

        SDL_DestroyWindow(gSdlWindow);
        gSdlWindow = NULL;
    }

    SDL_Color colors[256];
    for (int index = 0; index < 256; index++) {
        colors[index].r = index;
        colors[index].g = index;
        colors[index].b = index;
        colors[index].a = 255;
    }

    SDL_SetPaletteColors(gSdlSurface->format->palette, colors, 0, 256);

    SDL_RendererInfo rendererInfo;
    if (SDL_GetRendererInfo(gSdlRenderer, &rendererInfo) == 0) {
        debug_printf("video: monitor %d, screen %dx%d, scale %d, driver %s\n", video_options->display + 1, video_options->width, video_options->height, video_options->scale, rendererInfo.name);
    }

    scr_size.ulx = 0;
    scr_size.uly = 0;
    scr_size.lrx = video_options->width - 1;
    scr_size.lry = video_options->height - 1;
    scr_view = scr_size;
    gFixedScreenMode = video_options->fixedScreenMode;

    mouse_blit_trans = NULL;
    scr_blit = GNW95_ShowRect;
    mouse_blit = GNW95_ShowRect;

    return true;
}

// PT-BR: the window goes away at once, whatever there is still to be closed.
void svgaHideWindow()
{
    if (gSdlWindow != NULL) {
        SDL_HideWindow(gSdlWindow);
    }
}

void svga_exit()
{
    svgaHideWindow();
    destroyRenderer();

    if (gSdlWindow != NULL) {
        SDL_DestroyWindow(gSdlWindow);
        gSdlWindow = NULL;
    }

    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

int screenGetWidth()
{
    // TODO: Make it on par with _xres;
    return rectGetWidth(&scr_size);
}

int screenGetHeight()
{
    // TODO: Make it on par with _yres.
    return rectGetHeight(&scr_size);
}

// Size of the visible part of the window in pixels.
static bool getOutputSize(int* width, int* height)
{
    if (gSdlRenderer == NULL || SDL_GetRendererOutputSize(gSdlRenderer, width, height) != 0) {
        return false;
    }

    *height -= gHiddenRows;
    return *width > 0 && *height > 0;
}

static void destroySizedTexture(SizedTexture* sizedTexture)
{
    if (sizedTexture->texture != NULL) {
        SDL_DestroyTexture(sizedTexture->texture);
        sizedTexture->texture = NULL;
    }
}

static bool resizeTexture(SizedTexture* sizedTexture, int access, int width, int height, SDL_ScaleMode scaleMode)
{
    if (sizedTexture->texture != NULL && sizedTexture->width == width && sizedTexture->height == height) {
        return true;
    }

    destroySizedTexture(sizedTexture);
    sizedTexture->texture = SDL_CreateTexture(gSdlRenderer, SDL_PIXELFORMAT_ARGB8888, access, width, height);
    sizedTexture->width = width;
    sizedTexture->height = height;
    if (sizedTexture->texture == NULL) {
        return false;
    }

    SDL_SetTextureScaleMode(sizedTexture->texture, scaleMode);
    return true;
}

static bool createRenderer(int width, int height)
{
    gSdlRenderer = SDL_CreateRenderer(gSdlWindow, -1, 0);
    if (gSdlRenderer == NULL) {
        // PT-BR: no usable OpenGL driver, let SDL pick anything that works
        // (Direct3D or software).
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "");
        gSdlRenderer = SDL_CreateRenderer(gSdlWindow, -1, 0);
        if (gSdlRenderer == NULL) {
            return false;
        }
    }

    gSdlTextureSurface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGB888);
    if (gSdlTextureSurface == NULL) {
        return false;
    }

    return true;
}

static void destroyRenderer()
{
    svgaSetUnderlay(NULL, 0, 0);
    hdExit();
    hdTextExit();

    destroySizedTexture(&gScreenTexture);
    destroySizedTexture(&gScaledTexture);
    destroySizedTexture(&gMovieTexture);

    if (gSdlTextureSurface != NULL) {
        SDL_FreeSurface(gSdlTextureSurface);
        gSdlTextureSurface = NULL;
    }

    if (gSdlRenderer != NULL) {
        SDL_DestroyRenderer(gSdlRenderer);
        gSdlRenderer = NULL;
    }
}

void handleWindowSizeChanged()
{
    // PT-BR: textures and renderer survive window size changes in SDL2.
}

static bool gSplashIsShown = false;

typedef enum ViewKind {
    // The usual screen of the game.
    VIEW_KIND_GAME,
    // Old 640x480 screen with controls, there are metal plates on the sides.
    VIEW_KIND_SCREEN,
    // Movie or picture, it's continued on the sides.
    VIEW_KIND_PICTURE,
} ViewKind;

// Part of the screen which is currently shown and where it goes in the window.
static int gViewKind = VIEW_KIND_GAME;
static SDL_Rect gViewSource;
static SDL_Rect gViewDest;

// Columns of the picture with its own black border, they are covered.
static int gPictureEdges[2] = { 0, 0 };

static SideArtFunc* gSideArtFunc = NULL;

static std::string gSubtitle;

static const std::vector<RollingLine>* gRollingLines = NULL;
static double gRollingPosition = 0.0;

// While the screen fades to one color (or from it) the picture stays the same,
// that color is drawn over it.
static bool gFadeIsActive = false;
static SDL_Color gFadeColors[256];
static SDL_Color gFadeCover;
static std::vector<Uint32> gFadePixels;

// See `textmap.h`.
static std::vector<TextMapVisibleWord> gTextWords;
static std::vector<TextMapPixel> gTextPixels;

int svgaGetFixedScreenMode()
{
    return gFixedScreenMode;
}

void svgaSetFixedScreenMode(int mode)
{
    if (mode < 0 || mode >= FIXED_SCREEN_MODE_COUNT) {
        mode = FIXED_SCREEN_MODE_FILL;
    }

    gFixedScreenMode = mode;
    svgaUpdateView();
}

void svgaSetSplash(bool enabled)
{
    gSplashIsShown = enabled;
    svgaUpdateView();
}

void svgaSetSideArtFunc(SideArtFunc* func)
{
    gSideArtFunc = func;
}

void svgaSetPictureEdges(int left, int right)
{
    gPictureEdges[0] = left;
    gPictureEdges[1] = right;
}

void svgaSetSubtitle(const char* text)
{
    gSubtitle = text != NULL ? text : "";
}

// Number of rows of a fixed screen which fit in the monitor when it's enlarged
// to the whole width, but not less than `rows`.
int svgaGetFixedScreenVisibleRows(int rows)
{
    int outputWidth;
    int outputHeight;
    if (gFixedScreenMode != FIXED_SCREEN_MODE_FILL || !getOutputSize(&outputWidth, &outputHeight)) {
        return 480;
    }

    return std::min(std::max(640 * outputHeight / outputWidth, rows), 480);
}

// Difference in proportions nobody will notice.
#define VIEW_MAX_STRETCH 1.08

// Movies and pictures are not enlarged to the whole monitor when it's narrower
// than this.
#define PICTURE_MIN_PROPORTION 1.2

// Calculates what part of the screen to show and where.
void svgaUpdateView()
{
    int outputWidth;
    int outputHeight;
    if (gSdlTextureSurface == NULL || !getOutputSize(&outputWidth, &outputHeight)) {
        return;
    }

    int width = gSdlTextureSurface->w;
    int height = gSdlTextureSurface->h;

    int kind = VIEW_KIND_GAME;
    SDL_Rect source = { 0, 0, width, height };
    if (gFixedScreenMode != FIXED_SCREEN_MODE_BORDERS) {
        Rect area;
        bool isPicture;
        if (win_get_fixed_screen(&area, &isPicture)) {
            kind = isPicture ? VIEW_KIND_PICTURE : VIEW_KIND_SCREEN;
        } else if (gSplashIsShown) {
            if (win_any_visible()) {
                gSplashIsShown = false;
            } else {
                kind = VIEW_KIND_PICTURE;
                area.ulx = (width - 640) / 2;
                area.uly = (height - 480) / 2;
                area.lrx = area.ulx + 639;
                area.lry = area.uly + 479;
            }
        }

        if (kind != VIEW_KIND_GAME) {
            source.x = area.ulx;
            source.y = area.uly;
            source.w = rectGetWidth(&area);
            source.h = rectGetHeight(&area);
            if (kind == VIEW_KIND_SCREEN) {
                source.h = svgaGetFixedScreenVisibleRows(source.h);
            }
        }
    }

    SDL_Rect dest;
    if (kind != VIEW_KIND_GAME && gFixedScreenMode == FIXED_SCREEN_MODE_STRETCH) {
        dest.w = outputWidth;
        dest.h = outputHeight;
    } else if (kind == VIEW_KIND_PICTURE && (double)outputWidth / outputHeight > PICTURE_MIN_PROPORTION) {
        // See `drawPanorama`.
        dest.w = outputWidth;
        dest.h = outputHeight;
    } else {
        double scale = std::min((double)outputWidth / source.w, (double)outputHeight / source.h);
        dest.w = std::min((int)(source.w * scale + 0.5), outputWidth);
        dest.h = std::min((int)(source.h * scale + 0.5), outputHeight);

        // The usual screen has only tiny gaps which come from resolutions not
        // divisible by the scale.
        double maxStretch = kind == VIEW_KIND_GAME ? 1.01 : VIEW_MAX_STRETCH;
        if (outputWidth <= dest.w * maxStretch) dest.w = outputWidth;
        if (outputHeight <= dest.h * maxStretch) dest.h = outputHeight;
    }

    dest.x = (outputWidth - dest.w) / 2;
    dest.y = (outputHeight - dest.h) / 2;

    if (gViewKind == kind && SDL_RectEquals(&gViewSource, &source) && SDL_RectEquals(&gViewDest, &dest)) {
        return;
    }

    gViewKind = kind;
    gViewSource = source;
    gViewDest = dest;

    scr_view.ulx = source.x;
    scr_view.uly = source.y;
    scr_view.lrx = source.x + source.w - 1;
    scr_view.lry = source.y + source.h - 1;

    mouseSetWindowScale(((double)dest.w / source.w + (double)dest.h / source.h) / 2);
    mouseViewChanged();
}

// Converts position in the window into position on the game screen.
bool svgaWindowToScreen(int* x, int* y)
{
    int windowWidth;
    int windowHeight;
    int outputWidth;
    int outputHeight;
    if (gSdlWindow == NULL || gViewDest.w <= 0 || gViewDest.h <= 0 || !getOutputSize(&outputWidth, &outputHeight)) {
        return false;
    }

    SDL_GetWindowSize(gSdlWindow, &windowWidth, &windowHeight);
    windowHeight -= gHiddenRows;
    if (windowWidth <= 0 || windowHeight <= 0) {
        return false;
    }

    *x = gViewSource.x + (int)floor(((double)*x * outputWidth / windowWidth - gViewDest.x) * gViewSource.w / gViewDest.w);
    *y = gViewSource.y + (int)floor(((double)*y * outputHeight / windowHeight - gViewDest.y) * gViewSource.h / gViewDest.h);
    return true;
}

void svgaSetUnderlay(const unsigned char* data, int width, int height)
{
    if (gSdlUnderlayTexture != NULL) {
        SDL_DestroyTexture(gSdlUnderlayTexture);
        gSdlUnderlayTexture = NULL;
    }

    if (gSdlTransparentTexture != NULL) {
        SDL_DestroyTexture(gSdlTransparentTexture);
        gSdlTransparentTexture = NULL;
    }

    free(gUnderlayData);
    gUnderlayData = NULL;

    if (data == NULL || gSdlRenderer == NULL) {
        return;
    }

    gUnderlayData = (unsigned char*)malloc(width * height);
    if (gUnderlayData == NULL) {
        return;
    }

    memcpy(gUnderlayData, data, width * height);
    gUnderlayIsNew = true;
    memset(gUnderlayUsesColor, 0, sizeof(gUnderlayUsesColor));
    for (int index = 0; index < width * height; index++) {
        gUnderlayUsesColor[data[index]] = true;
    }
    gUnderlayWidth = width;
    gUnderlayHeight = height;
}

static Uint32 colorToPixel(const SDL_Color* color)
{
    return 0xFF000000 | (color->r << 16) | (color->g << 8) | color->b;
}

// Colors of the picture which is shown, without the fade.
static const SDL_Color* currentColors()
{
    return gFadeIsActive ? gFadeColors : gSdlSurface->format->palette->colors;
}

// `palette` is for the picture without fade, `color` is what it becomes.
void svgaBeginFade(const unsigned char* palette, const unsigned char* color)
{
    if (gSdlSurface == NULL || gSdlSurface->format->palette == NULL) {
        return;
    }

    Uint32 table[256];
    for (int index = 0; index < 256; index++) {
        gFadeColors[index].r = palette[index * 3] << 2;
        gFadeColors[index].g = palette[index * 3 + 1] << 2;
        gFadeColors[index].b = palette[index * 3 + 2] << 2;
        gFadeColors[index].a = 255;
        table[index] = colorToPixel(&(gFadeColors[index]));
    }

    int width = gSdlSurface->w;
    int height = gSdlSurface->h;
    gFadePixels.resize(width * height);
    for (int y = 0; y < height; y++) {
        const unsigned char* src = (unsigned char*)gSdlSurface->pixels + gSdlSurface->pitch * y;
        for (int x = 0; x < width; x++) {
            gFadePixels[width * y + x] = table[src[x]];
        }
    }

    gFadeCover.r = color[0] << 2;
    gFadeCover.g = color[1] << 2;
    gFadeCover.b = color[2] << 2;
    gFadeCover.a = 0;
    gFadeIsActive = true;
}

// From 0 (only the picture) to 1 (only the color).
void svgaSetFade(double value)
{
    gFadeCover.a = (Uint8)(std::min(std::max(value, 0.0), 1.0) * 255.0 + 0.5);
}

void svgaEndFade()
{
    gFadeIsActive = false;
}

// Time for one frame, in milliseconds.
#define HD_GAME_BUDGET 30.0
#define HD_SCREEN_BUDGET 35.0

// Enlarges the picture with the best method available for this computer. Result
// is `*scalePtr` times larger and should be drawn with the linear filter.
// Smallest rectangle with all pixels which are not the same as in the previous
// picture. Its width is 0 when there are none.
static SDL_Rect findChangedArea(const Uint32* pixels, int pitch, const Uint32* previous, int width, int height)
{
    int left = width;
    int right = 0;
    int top = height;
    int bottom = 0;
    for (int y = 0; y < height; y++) {
        const Uint32* row = pixels + pitch * y;
        const Uint32* old = previous + width * y;
        if (memcmp(row, old, width * 4) == 0) {
            continue;
        }

        int first = 0;
        while (row[first] == old[first]) first++;
        int last = width - 1;
        while (row[last] == old[last]) last--;

        left = std::min(left, first);
        right = std::max(right, last + 1);
        top = std::min(top, y);
        bottom = y + 1;
    }

    SDL_Rect area = { left, top, std::max(right - left, 0), std::max(bottom - top, 0) };
    return area;
}

// Updates `gMovieTexture`. The filter looks at neighbors, so a change is seen a
// bit further than where it was made.
static bool smoothEnlargeArea(const Uint32* pixels, int pitch, int width, int height, const SDL_Rect& changes)
{
    SDL_Rect screen = { 0, 0, width, height };
    SDL_Rect visible = { changes.x - SMOOTH_RADIUS, changes.y - SMOOTH_RADIUS, changes.w + SMOOTH_RADIUS * 2, changes.h + SMOOTH_RADIUS * 2 };
    SDL_IntersectRect(&visible, &screen, &visible);
    SDL_Rect source = { visible.x - SMOOTH_RADIUS, visible.y - SMOOTH_RADIUS, visible.w + SMOOTH_RADIUS * 2, visible.h + SMOOTH_RADIUS * 2 };
    SDL_IntersectRect(&source, &screen, &source);

    static std::vector<unsigned int> enlarged;
    enlarged.resize(source.w * source.h * 4);
    smoothEnlarge(pixels + pitch * source.y + source.x, pitch, source.w, source.h, enlarged.data(), source.w * 2);

    SDL_Rect dest = { visible.x * 2, visible.y * 2, visible.w * 2, visible.h * 2 };
    const unsigned int* first = enlarged.data() + source.w * 2 * (visible.y - source.y) * 2 + (visible.x - source.x) * 2;
    return SDL_UpdateTexture(gMovieTexture.texture, &dest, first, source.w * 2 * 4) == 0;
}

static SDL_Texture* enlargePicture(const Uint32* pixels, int pitch, int width, int height, double finalScale, int* scalePtr)
{
#ifdef FALLOUT_SELFTEST
    // Too slow without a real video card, and only letters are checked.
    bool gHdEnabled = fallout::gHdEnabled && !selftest_letters();
#endif
    if (gHdEnabled && hdGetCost(width, height) <= (gViewKind == VIEW_KIND_GAME ? HD_GAME_BUDGET : HD_SCREEN_BUDGET)) {
        SDL_Texture* texture = hdEnlarge(pixels, pitch, width, height, false);
        if (texture != NULL) {
            *scalePtr = HD_SCALE;
            return texture;
        }
    }

    if (gSmoothMovies && gViewKind == VIEW_KIND_PICTURE) {
        if (!resizeTexture(&gMovieTexture, SDL_TEXTUREACCESS_STREAMING, width * 2, height * 2, SDL_ScaleModeLinear)) {
            return NULL;
        }

        // The same frame is shown several times, or only a part of it changes, like
        // in credits.
        SDL_Rect changes = { 0, 0, width, height };
        if (gMovieFrame.size() == (size_t)(width * height)) {
            changes = findChangedArea(pixels, pitch, gMovieFrame.data(), width, height);
        }
        gMovieFrame.resize(width * height);

        if (changes.w > 0) {
            for (int y = changes.y; y < changes.y + changes.h; y++) {
                memcpy(&(gMovieFrame[width * y + changes.x]), pixels + pitch * y + changes.x, changes.w * 4);
            }
            if (!smoothEnlargeArea(pixels, pitch, width, height, changes)) {
                // Do not show an old picture as if it was the new one.
                gMovieFrame.clear();
                return NULL;
            }
        }

        *scalePtr = 2;
        return gMovieTexture.texture;
    }

    if (!resizeTexture(&gScreenTexture, SDL_TEXTUREACCESS_STREAMING, width, height, SDL_ScaleModeNearest)) {
        return NULL;
    }
    SDL_UpdateTexture(gScreenTexture.texture, NULL, pixels, pitch * 4);

    int scale = (int)ceil(finalScale - 0.001);
    if (gSharpFilter && fabs(finalScale - scale) > 0.001) {
        if (resizeTexture(&gScaledTexture, SDL_TEXTUREACCESS_TARGET, width * scale, height * scale, SDL_ScaleModeLinear)
            && SDL_SetRenderTarget(gSdlRenderer, gScaledTexture.texture) == 0) {
            SDL_RenderCopy(gSdlRenderer, gScreenTexture.texture, NULL, NULL);
            SDL_SetRenderTarget(gSdlRenderer, NULL);
            *scalePtr = scale;
            return gScaledTexture.texture;
        }
        // Not supported by this driver, use simple scaling from now on.
        gSharpFilter = false;
    }

    *scalePtr = 1;
    return gScreenTexture.texture;
}

// Old 640x480 screen becomes wide, with metal plates on both sides.
static bool drawScreenWithSides(const Uint32* pixels, int pitch)
{
    static std::vector<Uint32> wide;
    static std::vector<unsigned char> sides[2];
    static int sideWidth = 0;
    static int sideHeight = 0;

    int width = gViewSource.w;
    int height = gViewSource.h;
    double scale = (double)gViewDest.h / height;
    int side = (int)ceil(gViewDest.x / scale);
    int wideWidth = width + side * 2;

    if (sideWidth != side || sideHeight != height || sides[0].empty()) {
        sides[0].assign(side * height, 0);
        sides[1].assign(side * height, 0);
        if (!gSideArtFunc(side, height, sides[0].data(), sides[1].data())) {
            sides[0].clear();
            return false;
        }
        sideWidth = side;
        sideHeight = height;
    }

    // A bit darker, so they do not attract attention.
    Uint32 table[256];
    const SDL_Color* colors = currentColors();
    for (int index = 0; index < 256; index++) {
        SDL_Color color = colors[index];
        color.r = color.r * 13 / 16;
        color.g = color.g * 13 / 16;
        color.b = color.b * 13 / 16;
        table[index] = colorToPixel(&color);
    }

    wide.resize(wideWidth * height);
    for (int y = 0; y < height; y++) {
        Uint32* dest = &(wide[wideWidth * y]);
        const unsigned char* left = &(sides[0][side * y]);
        const unsigned char* right = &(sides[1][side * y]);
        const Uint32* src = pixels + pitch * y;
        for (int x = 0; x < side; x++) {
            dest[x] = table[left[x]];
            dest[side + width + x] = table[right[x]];
        }
        for (int x = 0; x < width; x++) {
            dest[side + x] = src[x] | 0xFF000000;
        }
    }

    int textureScale;
    SDL_Texture* texture = enlargePicture(wide.data(), wideWidth, wideWidth, height, scale, &textureScale);
    if (texture == NULL) {
        return false;
    }

    SDL_FRect dest;
    dest.x = (float)(gViewDest.x - side * scale);
    dest.y = (float)gViewDest.y;
    dest.w = (float)(wideWidth * scale);
    dest.h = (float)gViewDest.h;
    SDL_RenderCopyF(gSdlRenderer, texture, NULL, &dest);
    return true;
}

// How much of the source is to the left of this place on the monitor. Both
// values are from -1 to 1, 0 is the center.
//
// Local stretch is `center + (edge - center) * x^2`, so the middle of the
// picture is almost not changed and the edges take the rest, like in the
// panorama mode of TV sets.
#define PANORAMA_CENTER 0.36

static double panoramaPosition(double x, double stretch)
{
    double center = 1.0 + (stretch - 1.0) * PANORAMA_CENTER;
    double rest = stretch - center;
    return (center * x + rest * x * x * x) / stretch;
}

// Stretch of the picture which covers the whole view, without its empty edges.
static double pictureStretch()
{
    double width = gViewSource.w - gPictureEdges[0] - gPictureEdges[1];
    return ((double)gViewDest.w / width) / ((double)gViewDest.h / gViewSource.h);
}

// Converts position on the game screen into position in the window.
static double viewToWindowX(double x)
{
    if (gViewKind != VIEW_KIND_PICTURE || gFixedScreenMode != FIXED_SCREEN_MODE_FILL) {
        return gViewDest.x + (x - gViewSource.x) * gViewDest.w / gViewSource.w;
    }

    double width = gViewSource.w - gPictureEdges[0] - gPictureEdges[1];
    double position = (x - gViewSource.x - gPictureEdges[0]) / width * 2.0 - 1.0;
    double stretch = pictureStretch();
    if (stretch > 1.0) {
        position = panoramaPosition(position, stretch);
    }
    return gViewDest.x + (position + 1.0) / 2.0 * gViewDest.w;
}

// Covers the whole monitor with the picture, nothing is cut.
static bool drawPanorama(SDL_Texture* texture)
{
    const int columns = 96;
    SDL_Vertex vertices[(columns + 1) * 2];
    int indices[columns * 6];

    double left = gPictureEdges[0] != 0 ? gPictureEdges[0] + 0.5 : 0.0;
    double right = gViewSource.w - (gPictureEdges[1] != 0 ? gPictureEdges[1] + 0.5 : 0.0);
    for (int index = 0; index <= columns; index++) {
        double x = left + (right - left) * index / columns;
        for (int row = 0; row < 2; row++) {
            SDL_Vertex* vertex = &(vertices[index * 2 + row]);
            vertex->position.x = (float)viewToWindowX(gViewSource.x + x);
            vertex->position.y = (float)(gViewDest.y + row * gViewDest.h);
            vertex->tex_coord.x = (float)(x / gViewSource.w);
            vertex->tex_coord.y = (float)row;
            vertex->color.r = 255;
            vertex->color.g = 255;
            vertex->color.b = 255;
            vertex->color.a = 255;
        }
    }
    for (int row = 0; row < 2; row++) {
        vertices[row].position.x = (float)gViewDest.x;
        vertices[columns * 2 + row].position.x = (float)(gViewDest.x + gViewDest.w);
    }

    for (int index = 0; index < columns; index++) {
        static const int corners[6] = { 0, 1, 2, 2, 1, 3 };
        for (int corner = 0; corner < 6; corner++) {
            indices[index * 6 + corner] = index * 2 + corners[corner];
        }
    }

    return SDL_RenderGeometry(gSdlRenderer, texture, vertices, (columns + 1) * 2, indices, columns * 6) == 0;
}

// The screen without texts which are drawn separately.
static const Uint32* currentPixels(int* pitchPtr)
{
    const Uint32* pixels = gFadeIsActive ? gFadePixels.data() : (Uint32*)gSdlTextureSurface->pixels;
    int pitch = gFadeIsActive ? gSdlSurface->w : gSdlTextureSurface->pitch / 4;
    *pitchPtr = pitch;
    if (gTextPixels.empty()) {
        return pixels;
    }

    static std::vector<Uint32> copy;
    copy.assign(pixels, pixels + pitch * gSdlSurface->h);
    const SDL_Color* colors = currentColors();
    for (size_t index = 0; index < gTextPixels.size(); index++) {
        int y = gTextPixels[index].offset / gSdlSurface->pitch;
        int x = gTextPixels[index].offset % gSdlSurface->pitch;
        copy[pitch * y + x] = colorToPixel(&(colors[gTextPixels[index].color]));
    }
    return copy.data();
}

// The same as indexes in the palette.
static const unsigned char* currentIndexes()
{
    const unsigned char* pixels = (unsigned char*)gSdlSurface->pixels;
    if (gTextPixels.empty()) {
        return pixels;
    }

    static std::vector<unsigned char> copy;
    copy.assign(pixels, pixels + gSdlSurface->pitch * gSdlSurface->h);
    for (size_t index = 0; index < gTextPixels.size(); index++) {
        copy[gTextPixels[index].offset] = gTextPixels[index].color;
    }
    return copy.data();
}

// The text would not be better than it is.
#define HD_TEXT_MIN_SCALE 1.4

bool svgaIsHdTextActive(double* scalePtr)
{
    svgaUpdateView();
    if (gViewSource.h <= 0) {
        return false;
    }

    *scalePtr = (double)gViewDest.h / gViewSource.h;
    return gHdEnabled && *scalePtr >= HD_TEXT_MIN_SCALE;
}

void svgaSetRollingLines(const std::vector<RollingLine>* lines)
{
    gRollingLines = lines;
    gRollingPosition = 0.0;
}

void svgaSetRollingPosition(double rows)
{
    gRollingPosition = rows;
}

static void drawRollingLines()
{
    if (gRollingLines == NULL) {
        return;
    }

    const SDL_Color* colors = currentColors();
    double scale = (double)gViewDest.h / gViewSource.h;
    int start = gViewDest.y + gViewDest.h - (int)floor(gRollingPosition * scale + 0.5);
    double fadeHeight = gViewDest.h * 0.07;

    SDL_RenderSetClipRect(gSdlRenderer, &gViewDest);
    for (size_t index = 0; index < gRollingLines->size(); index++) {
        const RollingLine& line = (*gRollingLines)[index];
        int capHeight = (int)((line.bottom - line.top) * scale * hdTextGetScale(line.font) + 0.5);
        int baseline = start + (int)floor(line.bottom * scale + 0.5);
        if (baseline + capHeight < gViewDest.y || line.text.empty()) {
            continue;
        }
        if (baseline - capHeight * 2 > gViewDest.y + gViewDest.h) {
            break;
        }

        // Appears and disappears smoothly.
        double distance = std::min(baseline - capHeight - gViewDest.y, gViewDest.y + gViewDest.h - baseline);
        double light = std::min(std::max(distance / fadeHeight, 0.0), 1.0);

        // A bit wider than usual, small letters are easier to read.
        int width = hdTextGetWidth(line.font, line.text, capHeight) * 108 / 100;
        width = std::min(width, gViewDest.w * 96 / 100);
        int left = gViewDest.x + (gViewDest.w - width) / 2;
        hdTextDrawWord(gSdlRenderer, line.font, line.text, left, left + width, baseline, capHeight, false, &(colors[line.color]), (int)(light * 255));
    }
    SDL_RenderSetClipRect(gSdlRenderer, NULL);
}

static void findTexts()
{
    gTextWords.clear();
    gTextPixels.clear();
    if (gHdEnabled && (double)gViewDest.h / gViewSource.h >= HD_TEXT_MIN_SCALE) {
        textMapCollect((unsigned char*)gSdlSurface->pixels, gSdlSurface->pitch, gSdlSurface->w, gSdlSurface->h, gTextWords, gTextPixels);
    }
}

static void drawTexts()
{
    const SDL_Color* colors = currentColors();
    double scale = (double)gViewDest.h / gViewSource.h;
    if (gTextWords.empty()) {
        return;
    }

    // There can be something else on the sides.
    SDL_RenderSetClipRect(gSdlRenderer, &gViewDest);
    for (size_t index = 0; index < gTextWords.size(); index++) {
        const TextMapVisibleWord& word = gTextWords[index];
        const TextMapLayout& layout = *(word.layout);
        if (word.y >= gViewSource.y + gViewSource.h || word.y + word.height <= gViewSource.y
            || word.x >= gViewSource.x + gViewSource.w || word.x + word.width <= gViewSource.x) {
            continue;
        }

        double wordX = word.x;
        double wordWidth = word.width;
        float fontScale = hdTextGetScale(layout.font);
        if (layout.align != TEXT_MAP_ALIGN_NONE && word.word >= 0) {
            // The whole line becomes smaller, together with spaces.
            double offset = layout.words[word.word].left - layout.left;
            double origin = word.x - offset;
            double rest = layout.length * (1.0 - fontScale);
            if (layout.align == TEXT_MAP_ALIGN_CENTER) {
                origin += rest / 2;
            } else if (layout.align == TEXT_MAP_ALIGN_RIGHT) {
                origin += rest;
            }
            wordX = origin + offset * fontScale;
            wordWidth *= fontScale;
        }

        int left = (int)floor(viewToWindowX(wordX) + 0.5);
        int right = (int)floor(viewToWindowX(wordX + wordWidth) + 0.5);
        double top = gViewDest.y + (word.y - gViewSource.y) * scale;
        double fullHeight = (layout.bottom - layout.top) * scale;
        int capHeight = (int)(fullHeight * fontScale + 0.5);
        int baseline = (int)floor(top + layout.bottom * scale - (fullHeight - capHeight) / 2 + 0.5);
        const SDL_Color* color = &(colors[layout.color]);

        int pieces = word.parts.empty() ? 1 : (int)word.parts.size();
        for (int piece = 0; piece < pieces; piece++) {
            if (!word.parts.empty()) {
                // Mouse cursor or other window covers a part of the word.
                const TextMapPart& part = word.parts[piece];
                SDL_Rect clip;
                clip.x = part.left == -TEXT_MAP_OPEN ? gViewDest.x : (int)floor(viewToWindowX(word.x + part.left) + 0.5);
                clip.y = part.top == -TEXT_MAP_OPEN ? gViewDest.y : (int)floor(top + part.top * scale + 0.5);
                clip.w = (part.right == TEXT_MAP_OPEN ? gViewDest.x + gViewDest.w : (int)floor(viewToWindowX(word.x + part.right) + 0.5)) - clip.x;
                clip.h = (part.bottom == TEXT_MAP_OPEN ? gViewDest.y + gViewDest.h : (int)floor(top + part.bottom * scale + 0.5)) - clip.y;
                if (clip.w <= 0 || clip.h <= 0) {
                    continue;
                }
                SDL_RenderSetClipRect(gSdlRenderer, &clip);
            }

            if (word.word >= 0) {
                hdTextDrawWord(gSdlRenderer, layout.font, layout.words[word.word].text, left, right, baseline, capHeight, layout.outline, color, 255, &(layout.words[word.word]), layout.align);
            } else {
                int thickness = std::max((int)(scale * 0.7), 1);
                SDL_Rect line = { left, (int)floor(top + (word.height - 0.5) * scale) - thickness / 2, right - left, thickness };
                SDL_SetRenderDrawColor(gSdlRenderer, color->r, color->g, color->b, 255);
                SDL_RenderFillRect(gSdlRenderer, &line);
                SDL_SetRenderDrawColor(gSdlRenderer, 0, 0, 0, 255);
            }
        }
        if (!word.parts.empty()) {
            SDL_RenderSetClipRect(gSdlRenderer, &gViewDest);
        }
    }
    SDL_RenderSetClipRect(gSdlRenderer, NULL);
}

// The whole screen, or its part which is enlarged.
static void drawView()
{
    int pitch;
    const Uint32* pixels = currentPixels(&pitch);
    pixels += pitch * gViewSource.y + gViewSource.x;

    bool hasSides = gViewDest.x > 0 && gFixedScreenMode == FIXED_SCREEN_MODE_FILL;
    if (gViewKind == VIEW_KIND_SCREEN && hasSides && gSideArtFunc != NULL && drawScreenWithSides(pixels, pitch)) {
        return;
    }

    int scale;
    SDL_Texture* texture = enlargePicture(pixels, pitch, gViewSource.w, gViewSource.h, (double)gViewDest.h / gViewSource.h, &scale);
    if (texture == NULL) {
        return;
    }

    if (gViewKind == VIEW_KIND_PICTURE && gFixedScreenMode == FIXED_SCREEN_MODE_FILL && drawPanorama(texture)) {
        return;
    }

    SDL_FRect dest = { (float)gViewDest.x, (float)gViewDest.y, (float)gViewDest.w, (float)gViewDest.h };
    SDL_RenderCopyF(gSdlRenderer, texture, NULL, &dest);
}

// Converts 8-bit picture using current palette, color 0 is transparent.
static bool updateTransparentTexture(SDL_Texture* texture, const unsigned char* data, int pitch, int width, int height)
{
    Uint32 table[256];
    const SDL_Color* colors = currentColors();
    for (int index = 0; index < 256; index++) {
        table[index] = colorToPixel(&(colors[index]));
    }
    table[0] = 0;

    void* pixels;
    int texturePitch;
    if (SDL_LockTexture(texture, NULL, &pixels, &texturePitch) != 0) {
        return false;
    }

    for (int y = 0; y < height; y++) {
        const unsigned char* src = data + pitch * y;
        Uint32* dest = (Uint32*)((unsigned char*)pixels + texturePitch * y);
        for (int x = 0; x < width; x++) {
            dest[x] = table[src[x]];
        }
    }

    SDL_UnlockTexture(texture);
    return true;
}

// The picture has only 256 colors, the rest is imitated with noise. Mixes every
// pixel with neighbors of similar color.
static void removeNoise(std::vector<Uint32>& pixels, int width, int height)
{
    const int threshold = 38;
    std::vector<Uint32> source = pixels;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            Uint32 center = source[width * y + x];
            int red = (center >> 16) & 0xFF;
            int green = (center >> 8) & 0xFF;
            int blue = center & 0xFF;
            int sums[3] = { 0, 0, 0 };
            int total = 0;
            for (int offsetY = std::max(y - 2, 0); offsetY <= std::min(y + 2, height - 1); offsetY++) {
                for (int offsetX = std::max(x - 2, 0); offsetX <= std::min(x + 2, width - 1); offsetX++) {
                    Uint32 color = source[width * offsetY + offsetX];
                    int otherRed = (color >> 16) & 0xFF;
                    int otherGreen = (color >> 8) & 0xFF;
                    int otherBlue = color & 0xFF;
                    int difference = std::max(std::max(abs(otherRed - red), abs(otherGreen - green)), abs(otherBlue - blue));
                    int weight = threshold - difference;
                    if (weight > 0) {
                        sums[0] += otherRed * weight;
                        sums[1] += otherGreen * weight;
                        sums[2] += otherBlue * weight;
                        total += weight;
                    }
                }
            }
            pixels[width * y + x] = 0xFF000000 | ((sums[0] / total) << 16) | ((sums[1] / total) << 8) | (sums[2] / total);
        }
    }
}

// Some colors of the palette are always animated, most pictures do not have
// them.
static bool underlayColorsAreDifferent(const SDL_Color* colors)
{
    const SDL_Color* now = currentColors();
    for (int index = 0; index < 256; index++) {
        if (gUnderlayUsesColor[index] && memcmp(&(colors[index]), &(now[index]), sizeof(*colors)) != 0) {
            return true;
        }
    }
    return false;
}

// Texts and buttons over the high resolution picture. The network needs to see
// the picture under them, so there is a small copy of it.
static SDL_Texture* enlargeOverUnderlay(const SDL_Rect* source)
{
    static std::vector<Uint32> pixels;

    int width = gSdlSurface->w;
    int height = gSdlSurface->h;
    if (!gHdEnabled || hdGetCost(width, height) > HD_SCREEN_BUDGET) {
        return NULL;
    }

    // Most of the time only the mouse moves, so rows which are the same as in the
    // previous frame are skipped.
    static std::vector<unsigned char> lastIndexes;
    static SDL_Color lastColors[256];
    static SDL_Rect lastSource;
    const SDL_Color* colors = currentColors();
    int pitch = gSdlSurface->pitch;
    const unsigned char* indexes = currentIndexes();
    bool isNew = gUnderlayIsNew || lastIndexes.size() != (size_t)(pitch * height)
        || underlayColorsAreDifferent(lastColors)
        || !SDL_RectEquals(&lastSource, source);
    if (!isNew && memcmp(lastColors, colors, sizeof(lastColors)) != 0) {
        for (int index = 0; index < pitch * height && !isNew; index++) {
            isNew = memcmp(&(lastColors[indexes[index]]), &(colors[indexes[index]]), sizeof(lastColors[0])) != 0;
        }
    }
    if (isNew) {
        gUnderlayIsNew = false;
        lastIndexes.resize(pitch * height);
        memcpy(lastColors, colors, sizeof(lastColors));
        lastSource = *source;
    }

    Uint32 table[256];
    for (int index = 0; index < 256; index++) {
        table[index] = colorToPixel(&(colors[index]));
    }

    std::vector<int> columns(width);
    for (int x = 0; x < width; x++) {
        columns[x] = source->x + (x * 2 + 1) * source->w / (width * 2);
    }

    pixels.resize(width * height);
    for (int y = 0; y < height; y++) {
        const unsigned char* src = indexes + pitch * y;
        unsigned char* last = &(lastIndexes[pitch * y]);
        if (!isNew && memcmp(last, src, width) == 0) {
            continue;
        }
        memcpy(last, src, width);

        const unsigned char* underlay = gUnderlayData + gUnderlayWidth * (source->y + (y * 2 + 1) * source->h / (height * 2));
        for (int x = 0; x < width; x++) {
            pixels[width * y + x] = src[x] != 0 ? table[src[x]] : table[underlay[columns[x]]] & 0xFFFFFF;
        }
    }

    return hdEnlarge(pixels.data(), width, width, height, true);
}

static bool drawWithUnderlay()
{
    int width = gSdlSurface->w;
    int height = gSdlSurface->h;

    if (gSdlUnderlayTexture == NULL) {
        gSdlUnderlayTexture = SDL_CreateTexture(gSdlRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, gUnderlayWidth, gUnderlayHeight);
        gSdlTransparentTexture = SDL_CreateTexture(gSdlRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
        if (gSdlUnderlayTexture == NULL || gSdlTransparentTexture == NULL) {
            return false;
        }

        bool isInteger = gViewDest.w % width == 0 && gViewDest.h % height == 0;
        SDL_SetTextureScaleMode(gSdlUnderlayTexture, SDL_ScaleModeLinear);
        SDL_SetTextureScaleMode(gSdlTransparentTexture, isInteger ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
        SDL_SetTextureBlendMode(gSdlTransparentTexture, SDL_BLENDMODE_BLEND);
        memset(gUnderlayColors, 0, sizeof(gUnderlayColors));
    }

    if (underlayColorsAreDifferent(gUnderlayColors)) {
        memcpy(gUnderlayColors, currentColors(), sizeof(gUnderlayColors));

        std::vector<Uint32> pixels(gUnderlayWidth * gUnderlayHeight);
        for (size_t index = 0; index < pixels.size(); index++) {
            pixels[index] = colorToPixel(&(gUnderlayColors[gUnderlayData[index]]));
        }
        if (gHdEnabled) {
            removeNoise(pixels, gUnderlayWidth, gUnderlayHeight);
        }
        SDL_UpdateTexture(gSdlUnderlayTexture, NULL, pixels.data(), gUnderlayWidth * 4);
    }

    int outputWidth;
    int outputHeight;
    if (!getOutputSize(&outputWidth, &outputHeight)) {
        return false;
    }

    // Cover the whole window, cut what does not fit (from the bottom).
    SDL_Rect source = { 0, 0, gUnderlayWidth, gUnderlayHeight };
    if (gFixedScreenMode != FIXED_SCREEN_MODE_STRETCH) {
        if ((Sint64)gUnderlayWidth * outputHeight > (Sint64)gUnderlayHeight * outputWidth) {
            source.w = (int)((Sint64)gUnderlayHeight * outputWidth / outputHeight);
            source.x = (gUnderlayWidth - source.w) / 2;
        } else {
            source.h = (int)((Sint64)gUnderlayWidth * outputHeight / outputWidth);
        }
    }

    SDL_FRect whole = { 0.0f, 0.0f, (float)outputWidth, (float)outputHeight };
    SDL_FRect dest = { (float)gViewDest.x, (float)gViewDest.y, (float)gViewDest.w, (float)gViewDest.h };

    SDL_Texture* texture = enlargeOverUnderlay(&source);
    if (texture == NULL) {
        texture = gSdlTransparentTexture;
        if (!updateTransparentTexture(texture, currentIndexes(), gSdlSurface->pitch, width, height)) {
            return false;
        }
    }

    SDL_RenderCopyF(gSdlRenderer, gSdlUnderlayTexture, &source, &whole);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_RenderCopyF(gSdlRenderer, texture, NULL, &dest);
    SDL_SetTextureBlendMode(texture, texture == gSdlTransparentTexture ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
    return true;
}

// Writes real speed of the screen to the log.
static void measureFrames()
{
    if (!debug_is_active()) {
        return;
    }

    static Uint64 periodStart = 0;
    static Uint64 previous = 0;
    static Uint64 worst = 0;
    static int frames = 0;
    static int kind = -1;

    Uint64 now = SDL_GetPerformanceCounter();
    Uint64 frequency = SDL_GetPerformanceFrequency();
    if (kind != gViewKind || now - previous > frequency) {
        // Another screen, or something was loaded.
        kind = gViewKind;
        periodStart = now;
        worst = 0;
        frames = 0;
    } else {
        worst = std::max(worst, now - previous);
        frames++;
        if (now - periodStart >= frequency * 5) {
            debug_printf("video: %.1f frames per second, %.1f ms at worst, screen %d\n",
                (double)frames * frequency / (now - periodStart), worst * 1000.0 / frequency, kind);
            periodStart = now;
            worst = 0;
            frames = 0;
#if _WIN32
            // The launcher has to close itself after it starts the game.
            HWND launcher = FindWindowW(NULL, L"Fallout: A Post Nuclear Role Playing Game");
            if (launcher != NULL) {
                debug_printf("launcher: still open%s\n", IsHungAppWindow(launcher) ? ", not responding" : "");
            }
#endif
        }
    }
    previous = now;
}

void renderPresent()
{
#ifdef FALLOUT_SELFTEST
    static int counter = 0;
    static int period = getenv("SELFTEST_DRAW") != NULL ? atoi(getenv("SELFTEST_DRAW")) : 5000;
    if (selftest_letters() && gSdlTextureSurface != NULL) {
        double scale;
        if (svgaIsHdTextActive(&scale)) {
            findTexts();
            selftest_check_letters(currentIndexes(), gSdlSurface->pitch, gViewSource, currentColors());
        }
    }
    if (getenv("SELFTEST") != NULL && ++counter % period != 0) return;
#endif
    if (gSdlRenderer == NULL || gSdlTextureSurface == NULL) {
        return;
    }

    svgaUpdateView();

    int outputWidth;
    int outputHeight;
    if (gViewDest.w <= 0 || gViewDest.h <= 0 || !getOutputSize(&outputWidth, &outputHeight)) {
        return;
    }

#ifdef FALLOUT_SELFTEST
    static double cpuTime = 0.0;
    static int cpuFrames = 0;
    Uint64 cpuStart = SDL_GetPerformanceCounter();
#endif

    findTexts();

    SDL_RenderClear(gSdlRenderer);
    if (gUnderlayData != NULL && gViewKind == VIEW_KIND_GAME) {
        if (!drawWithUnderlay()) {
            svgaSetUnderlay(NULL, 0, 0);
            drawView();
        }
    } else {
        drawView();
    }

    drawTexts();
    drawRollingLines();

    if (!gSubtitle.empty() && gViewKind == VIEW_KIND_PICTURE) {
        hdTextDraw(gSdlRenderer, gSubtitle.c_str(), &gViewDest, outputWidth, outputHeight);
    }

    if (gFadeIsActive && gFadeCover.a != 0) {
        SDL_SetRenderDrawBlendMode(gSdlRenderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(gSdlRenderer, gFadeCover.r, gFadeCover.g, gFadeCover.b, gFadeCover.a);
        SDL_RenderFillRect(gSdlRenderer, NULL);
        SDL_SetRenderDrawColor(gSdlRenderer, 0, 0, 0, 255);
    }

#ifdef FALLOUT_SELFTEST
    cpuTime += (SDL_GetPerformanceCounter() - cpuStart) * 1000.0 / SDL_GetPerformanceFrequency();
    if (++cpuFrames == 200) {
        if (getenv("SELFTEST_TIME") != NULL) fprintf(stderr, "TIME kind %d underlay %d: %.2f ms\n", gViewKind, gUnderlayData != NULL ? 1 : 0, cpuTime / cpuFrames);
        cpuTime = 0.0;
        cpuFrames = 0;
    }
    selftest_frame(gSdlRenderer);
#endif
    SDL_RenderPresent(gSdlRenderer);

    measureFrames();
}

} // namespace fallout
