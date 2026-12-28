#ifndef FALLOUT_PLIB_GNW_SVGA_TYPES_H_
#define FALLOUT_PLIB_GNW_SVGA_TYPES_H_

namespace fallout {

// NOTE: These typedefs always appear in this order in every implementation file
// with extended debug info. However `mouse.c` does not have DirectX types
// implying it does not include `svga.h` which does so to expose primary
// DirectDraw objects.

typedef void(UpdatePaletteFunc)();
typedef void(ResetModeFunc)();
typedef int(SetModeFunc)();
typedef void(ScreenTransBlitFunc)(unsigned char* srcBuf, unsigned int srcW, unsigned int srcH, unsigned int subX, unsigned int subY, unsigned int subW, unsigned int subH, unsigned int dstX, unsigned int dstY, unsigned char trans);
typedef void(ScreenBlitFunc)(unsigned char* srcBuf, unsigned int srcW, unsigned int srcH, unsigned int subX, unsigned int subY, unsigned int subW, unsigned int subH, unsigned int dstX, unsigned int dstY);

typedef enum FixedScreenMode {
    // Original size, black borders.
    FIXED_SCREEN_MODE_BORDERS,
    // Whole monitor, original proportions.
    FIXED_SCREEN_MODE_FILL,
    // Whole monitor, stretched.
    FIXED_SCREEN_MODE_STRETCH,
    FIXED_SCREEN_MODE_COUNT,
} FixedScreenMode;

typedef enum WindowMode {
    // Borderless window which covers the whole monitor.
    WINDOW_MODE_FULLSCREEN,
    WINDOW_MODE_WINDOWED,
    WINDOW_MODE_BORDERLESS,
    WINDOW_MODE_COUNT,
} WindowMode;

typedef struct VideoOptions {
    int width;
    int height;
    // PT-BR: see `WindowMode`.
    int windowMode;
    int scale;
    // PT-BR: monitor index (0 - primary), sharp scaling filter.
    int display;
    bool exclusive;
    bool sharpFilter;
    bool smoothMovies;
    // PT-BR: enlarge everything with the video card, see `hd.h`.
    bool hd;
    // PT-BR: how to show old fixed 640x480 screens, see `FixedScreenMode`.
    int fixedScreenMode;
    bool absoluteMouse;
} VideoOptions;

} // namespace fallout

#endif /* FALLOUT_PLIB_GNW_SVGA_TYPES_H_ */
