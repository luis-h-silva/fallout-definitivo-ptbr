#include "game/credits.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "game/art.h"
#include "game/cycle.h"
#include "game/fontmgr.h"
#include "game/gconfig.h"
#include "game/gmouse.h"
#include "game/message.h"
#include "game/palette.h"
#include "int/sound.h"
#include "platform_compat.h"
#include "plib/color/color.h"
#include "plib/db/db.h"
#include "plib/gnw/debug.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/grbuf.h"
#include "plib/gnw/input.h"
#include "plib/gnw/memory.h"
#include "plib/gnw/svga.h"
#include "plib/gnw/text.h"

namespace fallout {

#define CREDITS_WINDOW_SCROLLING_DELAY 38

static bool credits_get_next_line(char* dest, int* font, int* color);
static bool rollLines(int window);

// 0x56BEE0
static DB_FILE* credits_file;

// PT-BR: see `rollLines`.
static std::vector<RollingLine> rolling_lines;

// 0x56BEE4
static int name_color;

// 0x56BEE8
static int title_font;

// 0x56BEEC
static int name_font;

// 0x56BEF0
static int title_color;

// 0x426FE0
void credits(const char* filePath, int backgroundFid, bool useReversedStyle)
{
    int oldFont = text_curr();

    loadColorTable("color.pal");

    if (useReversedStyle) {
        title_color = colorTable[18917];
        name_font = 103;
        title_font = 104;
        name_color = colorTable[13673];
    } else {
        title_color = colorTable[13673];
        name_font = 104;
        title_font = 103;
        name_color = colorTable[18917];
    }

    soundUpdate();

    char localizedPath[COMPAT_MAX_PATH];
    if (message_make_path(localizedPath, sizeof(localizedPath), filePath)) {
        credits_file = db_fopen(localizedPath, "rt");
        if (credits_file != NULL) {
            soundUpdate();

            cycle_disable();
            gmouse_set_cursor(MOUSE_CURSOR_NONE);

            bool cursorWasHidden = mouse_hidden();
            if (cursorWasHidden) {
                mouse_show();
            }

            int windowWidth = screenGetWidth();
            int windowHeight = screenGetHeight();
            int window = win_add(0, 0, windowWidth, windowHeight, colorTable[0], 20);
            soundUpdate();
            if (window != -1) {
                win_set_fixed_picture(window, NULL);

                unsigned char* windowBuffer = win_get_buf(window);
                if (windowBuffer != NULL && (backgroundFid != -1 || !rollLines(window))) {
                    unsigned char* backgroundBuffer = (unsigned char*)mem_malloc(windowWidth * windowHeight);
                    if (backgroundBuffer) {
                        soundUpdate();

                        memset(backgroundBuffer, colorTable[0], windowWidth * windowHeight);

                        if (backgroundFid != -1) {
                            CacheEntry* backgroundFrmHandle;
                            Art* frm = art_ptr_lock(backgroundFid, &backgroundFrmHandle);
                            if (frm != NULL) {
                                int width = art_frame_width(frm, 0, 0);
                                int height = art_frame_length(frm, 0, 0);
                                unsigned char* backgroundFrmData = art_frame_data(frm, 0, 0);
                                buf_to_buf(backgroundFrmData,
                                    width,
                                    height,
                                    width,
                                    backgroundBuffer + windowWidth * ((windowHeight - height) / 2) + (windowWidth - width) / 2,
                                    windowWidth);
                                art_ptr_unlock(backgroundFrmHandle);
                            }
                        }

                        unsigned char* intermediateBuffer = (unsigned char*)mem_malloc(windowWidth * windowHeight);
                        if (intermediateBuffer != NULL) {
                            memset(intermediateBuffer, 0, windowWidth * windowHeight);

                            text_font(title_font);
                            int titleFontLineHeight = text_height();

                            text_font(name_font);
                            int nameFontLineHeight = text_height();

                            int lineHeight = nameFontLineHeight + (titleFontLineHeight >= nameFontLineHeight ? titleFontLineHeight - nameFontLineHeight : 0);
                            int stringBufferSize = windowWidth * lineHeight;
                            unsigned char* stringBuffer = (unsigned char*)mem_malloc(stringBufferSize);
                            if (stringBuffer != NULL) {
                                const char* boom = "boom";
                                int exploding_head_frame = 0;
                                int exploding_head_cycle = 0;
                                int violence_level = 0;

                                config_get_value(&game_config, GAME_CONFIG_PREFERENCES_KEY, GAME_CONFIG_VIOLENCE_LEVEL_KEY, &violence_level);

                                buf_to_buf(backgroundBuffer,
                                    windowWidth,
                                    windowHeight,
                                    windowWidth,
                                    windowBuffer,
                                    windowWidth);

                                win_draw(window);

                                palette_fade_to(cmap);

                                unsigned char* v40 = intermediateBuffer + windowWidth * windowHeight - windowWidth;
                                char str[260];
                                int font;
                                int color;
                                unsigned int tick = 0;
                                bool stop = false;
                                while (credits_get_next_line(str, &font, &color)) {
                                    text_font(font);

                                    int v19 = text_width(str);
                                    if (v19 >= windowWidth) {
                                        continue;
                                    }

                                    buf_fill(stringBuffer, windowWidth, lineHeight, windowWidth, 0);
                                    text_to_buf(stringBuffer, str, windowWidth, windowWidth, color);

                                    unsigned char* dest = intermediateBuffer + windowWidth * windowHeight - windowWidth + (windowWidth - v19) / 2;
                                    unsigned char* src = stringBuffer;
                                    for (int index = 0; index < lineHeight; index++) {
                                        sharedFpsLimiter.mark();

                                        int input = get_input();
                                        if (input != -1) {
                                            if (input != *boom) {
                                                stop = true;
                                                break;
                                            }

                                            boom++;
                                            if (*boom == '\0') {
                                                exploding_head_frame = 1;
                                                boom = "boom";
                                            }
                                        }

                                        buf_to_buf(intermediateBuffer + windowWidth, windowWidth, windowHeight - 1, windowWidth, intermediateBuffer, windowWidth);
                                        buf_to_buf(src, v19, 1, windowWidth, dest, windowWidth);

                                        buf_to_buf(backgroundBuffer,
                                            windowWidth,
                                            windowHeight,
                                            windowWidth,
                                            windowBuffer,
                                            windowWidth);

                                        trans_buf_to_buf(intermediateBuffer,
                                            windowWidth,
                                            windowHeight,
                                            windowWidth,
                                            windowBuffer,
                                            windowWidth);

                                        if (violence_level != VIOLENCE_LEVEL_NONE) {
                                            if (exploding_head_frame != 0) {
                                                CacheEntry* exploding_head_key;
                                                int exploding_head_fid = art_id(OBJ_TYPE_INTERFACE, 39, 0, 0, 0);
                                                Art* exploding_head_frm = art_ptr_lock(exploding_head_fid, &exploding_head_key);
                                                if (exploding_head_frm != NULL && exploding_head_frame - 1 < art_frame_max_frame(exploding_head_frm)) {
                                                    int width = art_frame_width(exploding_head_frm, exploding_head_frame - 1, 0);
                                                    int height = art_frame_length(exploding_head_frm, exploding_head_frame - 1, 0);
                                                    unsigned char* logoData = art_frame_data(exploding_head_frm, exploding_head_frame - 1, 0);
                                                    trans_buf_to_buf(logoData,
                                                        width,
                                                        height,
                                                        width,
                                                        windowBuffer + windowWidth * (windowHeight - height) + (windowWidth - width) / 2,
                                                        windowWidth);
                                                    art_ptr_unlock(exploding_head_key);

                                                    if (exploding_head_cycle) {
                                                        exploding_head_frame++;
                                                    }

                                                    exploding_head_cycle = 1 - exploding_head_cycle;
                                                } else {
                                                    exploding_head_frame = 0;
                                                }
                                            }
                                        }

                                        while (elapsed_time(tick) < CREDITS_WINDOW_SCROLLING_DELAY) {
                                        }

                                        tick = get_time();

                                        win_draw(window);

                                        src += windowWidth;

                                        sharedFpsLimiter.throttle();
                                        renderPresent();
                                    }

                                    if (stop) {
                                        break;
                                    }
                                }

                                if (!stop) {
                                    for (int index = 0; index < windowHeight; index++) {
                                        sharedFpsLimiter.mark();

                                        if (get_input() != -1) {
                                            break;
                                        }

                                        buf_to_buf(intermediateBuffer + windowWidth, windowWidth, windowHeight - 1, windowWidth, intermediateBuffer, windowWidth);
                                        memset(intermediateBuffer + windowWidth * windowHeight - windowWidth, 0, windowWidth);

                                        buf_to_buf(backgroundBuffer,
                                            windowWidth,
                                            windowHeight,
                                            windowWidth,
                                            windowBuffer,
                                            windowWidth);

                                        trans_buf_to_buf(intermediateBuffer,
                                            windowWidth,
                                            windowHeight,
                                            windowWidth,
                                            windowBuffer,
                                            windowWidth);

                                        while (elapsed_time(tick) < CREDITS_WINDOW_SCROLLING_DELAY) {
                                        }

                                        tick = get_time();

                                        win_draw(window);

                                        sharedFpsLimiter.throttle();
                                        renderPresent();
                                    }
                                }

                                mem_free(stringBuffer);
                            }
                            mem_free(intermediateBuffer);
                        }
                        mem_free(backgroundBuffer);
                    }
                }

                soundUpdate();
                palette_fade_to(black_palette);
                soundUpdate();
                svgaSetRollingLines(NULL);
                rolling_lines.clear();
                win_delete(window);
            }

            if (cursorWasHidden) {
                mouse_hide();
            }

            gmouse_set_cursor(MOUSE_CURSOR_ARROW);
            cycle_enable();
            db_fclose(credits_file);
        }
    }

    text_font(oldFont);
}

// PT-BR: draws the next frame of the exploding head, which appears when "boom" is
// typed. Returns `false` when there are no more frames.
static bool drawExplodingHead(int window, int frame)
{
    static Rect rect;

    int windowWidth = win_width(window);
    unsigned char* windowBuffer = win_get_buf(window);
    if (frame > 0) {
        buf_fill(windowBuffer + windowWidth * rect.uly + rect.ulx, rectGetWidth(&rect), rectGetHeight(&rect), windowWidth, colorTable[0]);
    }

    bool isDrawn = false;
    CacheEntry* key;
    Art* art = art_ptr_lock(art_id(OBJ_TYPE_INTERFACE, 39, 0, 0, 0), &key);
    if (art != NULL) {
        if (frame < art_frame_max_frame(art)) {
            int width = art_frame_width(art, frame, 0);
            int height = art_frame_length(art, frame, 0);
            rect.ulx = (windowWidth - width) / 2;
            rect.uly = win_height(window) - height;
            rect.lrx = rect.ulx + width - 1;
            rect.lry = rect.uly + height - 1;
            trans_buf_to_buf(art_frame_data(art, frame, 0), width, height, width, windowBuffer + windowWidth * rect.uly + rect.ulx, windowWidth);
            isDrawn = true;
        }
        art_ptr_unlock(key);
    }

    win_draw(window);
    return isDrawn;
}

// PT-BR: originally the whole picture is moved by one row every 38 ms, so the text
// jumps, and it's seen at the edges how every line becomes a sharp one. Here lines
// are drawn by the video card and move by whole pixels of the monitor on every
// frame.
//
// Returns `false` when texts are not drawn at the resolution of the monitor.
static bool rollLines(int window)
{
    double scale;
    if (!svgaIsHdTextActive(&scale)) {
        return false;
    }

    text_font(title_font);
    int titleTop;
    int titleBottom;
    FMtext_capital_rows(&titleTop, &titleBottom);
    int lineHeight = text_height();

    text_font(name_font);
    int nameTop;
    int nameBottom;
    FMtext_capital_rows(&nameTop, &nameBottom);
    lineHeight = std::max(lineHeight, text_height());

    rolling_lines.clear();
    char str[260];
    int font;
    int color;
    int position = 0;
    while (credits_get_next_line(str, &font, &color)) {
        str[strcspn(str, "\r\n")] = '\0';

        RollingLine line;
        line.text = str;
        line.font = font;
        // Brown is almost invisible over black.
        line.color = color == colorTable[13673] ? colorTable[20014] : FMtext_clear_color(color);
        line.top = position + (font == title_font ? titleTop : nameTop);
        line.bottom = position + (font == title_font ? titleBottom : nameBottom);
        rolling_lines.push_back(line);
        position += lineHeight;
    }

    svgaSetRollingLines(&rolling_lines);
    win_draw(window);
    palette_fade_to(cmap);

    int violenceLevel = VIOLENCE_LEVEL_NONE;
    config_get_value(&game_config, GAME_CONFIG_PREFERENCES_KEY, GAME_CONFIG_VIOLENCE_LEVEL_KEY, &violenceLevel);

    const char* boom = "boom";
    int headFrame = -1;
    unsigned int headTime = 0;

    double rows = 0.0;
    unsigned int previous = get_time();
    while (rows < position + win_height(window)) {
        sharedFpsLimiter.mark();

        int input = get_input();
        if (input != -1) {
            if (input != *boom) {
                break;
            }

            boom++;
            if (*boom == '\0') {
                boom = "boom";
                if (violenceLevel != VIOLENCE_LEVEL_NONE) {
                    headFrame = 0;
                    headTime = 0;
                }
            }
        }

        if (headFrame != -1 && elapsed_time(headTime) >= CREDITS_WINDOW_SCROLLING_DELAY * 2) {
            headTime = get_time();
            headFrame = drawExplodingHead(window, headFrame) ? headFrame + 1 : -1;
        }

        svgaSetRollingPosition(rows);
        renderPresent();
        sharedFpsLimiter.throttle();
        soundUpdate();

        // The window can be changed at any time.
        svgaIsHdTextActive(&scale);

        // The same number of pixels in every frame, otherwise it's not smooth.
        unsigned int now = get_time();
        int frames = std::min(std::max((int)(now - previous + 8) / 16, 1), 6);
        previous = now;
        int pixels = std::max((int)(1000.0 / CREDITS_WINDOW_SCROLLING_DELAY * scale * 0.016 + 0.5), 1);
        rows += pixels * frames / scale;
    }

    return true;
}

// 0x42777C
static bool credits_get_next_line(char* dest, int* font, int* color)
{
    char string[256];
    while (db_fgets(string, 256, credits_file)) {
        char* pch;
        if (string[0] == ';') {
            continue;
        } else if (string[0] == '@') {
            *font = title_font;
            *color = title_color;
            pch = string + 1;
        } else if (string[0] == '#') {
            *font = name_font;
            *color = colorTable[17969];
            pch = string + 1;
        } else {
            *font = name_font;
            *color = name_color;
            pch = string;
        }

        strcpy(dest, pch);

        return true;
    }

    return false;
}

} // namespace fallout
