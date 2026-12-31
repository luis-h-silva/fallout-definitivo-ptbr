#include "game/mainmenu.h"

#include <ctype.h>
#include <limits.h>
#include <string.h>

#include "game/art.h"
#include "game/game.h"
#include "game/gsound.h"
#include "game/modopt.h"
#include "game/options.h"
#include "game/palette.h"
#include "game/version.h"
#include "plib/color/color.h"
#include "plib/gnw/button.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/grbuf.h"
#include "plib/gnw/input.h"
#include "plib/gnw/memory.h"
#include "plib/gnw/svga.h"
#include "plib/gnw/text.h"

namespace fallout {

#define MAIN_MENU_WINDOW_WIDTH 640
#define MAIN_MENU_WINDOW_HEIGHT 480

typedef enum MainMenuButton {
    MAIN_MENU_BUTTON_INTRO,
    MAIN_MENU_BUTTON_NEW_GAME,
    MAIN_MENU_BUTTON_LOAD_GAME,
    MAIN_MENU_BUTTON_OPTIONS,
    MAIN_MENU_BUTTON_CREDITS,
    MAIN_MENU_BUTTON_EXIT,
    MAIN_MENU_BUTTON_COUNT,
} MainMenuButton;

// PT-BR: position of the panel with buttons in the original picture.
#define MAIN_MENU_PANEL_X 401
#define MAIN_MENU_PANEL_Y 21
#define MAIN_MENU_PANEL_WIDTH 219
#define MAIN_MENU_PANEL_HEIGHT 281

static int main_menu_fatal_error();
static bool main_menu_load_high_resolution_art();
static void main_menu_free_high_resolution_art();
static void main_menu_draw_footer(const char* text, int x, int y, int pitch);
static void main_menu_play_sound(const char* fileName);

// 0x505A84
static int main_window = -1;

// 0x505A88
static unsigned char* main_window_buf = NULL;

// 0x505A8C
static unsigned char* background_data = NULL;

// 0x505A90
static unsigned char* button_up_data = NULL;

// 0x505A94
static unsigned char* button_down_data = NULL;

// PT-BR: art from the high resolution patch which is a part of Steam and GOG
// versions: full picture without frame and panel with buttons.
static Art* high_resolution_background = NULL;
static Art* high_resolution_panel = NULL;

// 0x505A98
bool in_main_menu = false;

// 0x505A9C
static bool main_menu_created = false;

// 0x505AA0
static unsigned int main_menu_timeout = 120000;

// 0x505AA4
static int button_values[MAIN_MENU_BUTTON_COUNT] = {
    KEY_LOWERCASE_I,
    KEY_LOWERCASE_N,
    KEY_LOWERCASE_L,
    KEY_LOWERCASE_O,
    KEY_LOWERCASE_C,
    KEY_LOWERCASE_E,
};

// 0x505AB8
static int return_values[MAIN_MENU_BUTTON_COUNT] = {
    MAIN_MENU_INTRO,
    MAIN_MENU_NEW_GAME,
    MAIN_MENU_LOAD_GAME,
    MAIN_MENU_OPTIONS,
    MAIN_MENU_CREDITS,
    MAIN_MENU_EXIT,
};

// 0x612DC8
static int buttons[MAIN_MENU_BUTTON_COUNT];

// 0x612DC0
static bool main_menu_is_hidden;

// 0x612DC4
static CacheEntry* button_up_key;

// 0x612DDC
static CacheEntry* button_down_key;

// 0x612DE0
static CacheEntry* background_key;

// 0x472F80
int main_menu_create()
{
    int fid;
    MessageListItem msg;
    int len;

    if (main_menu_created) {
        return 0;
    }

    loadColorTable("color.pal");

    const char* options_text = mod_options_button_text(true);
    bool use_high_resolution_art = svgaGetFixedScreenMode() != FIXED_SCREEN_MODE_BORDERS
        && main_menu_load_high_resolution_art();

    int window_width = use_high_resolution_art ? screenGetWidth() : MAIN_MENU_WINDOW_WIDTH;
    int window_height = use_high_resolution_art ? screenGetHeight() : MAIN_MENU_WINDOW_HEIGHT;
    main_window = win_add((screenGetWidth() - window_width) / 2,
        (screenGetHeight() - window_height) / 2,
        window_width,
        window_height,
        0,
        WINDOW_HIDDEN | WINDOW_MOVE_ON_TOP);
    if (main_window == -1) {
        // NOTE: Uninline.
        return main_menu_fatal_error();
    }

    main_window_buf = win_get_buf(main_window);

    int panel_x = MAIN_MENU_PANEL_X;
    int panel_y = MAIN_MENU_PANEL_Y;
    int footer_y = 460;
    if (use_high_resolution_art) {
        // Everything except the panel is transparent.
        panel_x = window_width - MAIN_MENU_PANEL_WIDTH - 30;
        panel_y = 26;
        footer_y = window_height - 20;
        buf_fill(main_window_buf, window_width, window_height, window_width, 0);
        trans_buf_to_buf(art_frame_data(high_resolution_panel, 0, 0),
            MAIN_MENU_PANEL_WIDTH,
            MAIN_MENU_PANEL_HEIGHT,
            MAIN_MENU_PANEL_WIDTH,
            main_window_buf + window_width * panel_y + panel_x,
            window_width);
    } else {
        int visible_rows = panel_y + MAIN_MENU_PANEL_HEIGHT + 10;
        win_set_fixed_screen(main_window, visible_rows);
        footer_y = svgaGetFixedScreenVisibleRows(visible_rows) - 20;

        // mainmenu.frm
        int backgroundFid = art_id(OBJ_TYPE_INTERFACE, 140, 0, 0, 0);
        background_data = art_ptr_lock_data(backgroundFid, 0, 0, &background_key);
        if (background_data == NULL) {
            // NOTE: Uninline.
            return main_menu_fatal_error();
        }

        buf_to_buf(background_data, MAIN_MENU_WINDOW_WIDTH,
            MAIN_MENU_WINDOW_HEIGHT,
            MAIN_MENU_WINDOW_WIDTH,
            main_window_buf,
            MAIN_MENU_WINDOW_WIDTH);

        // PT-BR: the original panel has place for 5 buttons only, one more row
        // is made from the fourth one.
        if (options_text != NULL) {
            int x = 398;
            int width = 220;
            int last_row = 201;
            int bottom = 262;
            buf_to_buf(background_data + MAIN_MENU_WINDOW_WIDTH * last_row + x,
                width,
                bottom - last_row,
                MAIN_MENU_WINDOW_WIDTH,
                main_window_buf + MAIN_MENU_WINDOW_WIDTH * (last_row + 41) + x,
                MAIN_MENU_WINDOW_WIDTH);
            buf_to_buf(background_data + MAIN_MENU_WINDOW_WIDTH * (last_row - 41) + x,
                width,
                41,
                MAIN_MENU_WINDOW_WIDTH,
                main_window_buf + MAIN_MENU_WINDOW_WIDTH * last_row + x,
                MAIN_MENU_WINDOW_WIDTH);
        }
        art_ptr_unlock(background_key);
    }

    int oldFont = text_curr();
    text_font(100);

    // Copyright.
    msg.num = 14;
    if (message_search(&misc_message_file, &msg)) {
        main_menu_draw_footer(msg.text, 15, footer_y, window_width);
    }

    // Version.
    char version[VERSION_MAX];
    getverstr(version, sizeof(version));
    len = text_width(version);
    main_menu_draw_footer(version, window_width - 25 - len, footer_y, window_width);

    // menuup.frm
    fid = art_id(OBJ_TYPE_INTERFACE, 299, 0, 0, 0);
    button_up_data = art_ptr_lock_data(fid, 0, 0, &button_up_key);
    if (button_up_data == NULL) {
        // NOTE: Uninline.
        return main_menu_fatal_error();
    }

    // menudown.frm
    fid = art_id(OBJ_TYPE_INTERFACE, 300, 0, 0, 0);
    button_down_data = art_ptr_lock_data(fid, 0, 0, &button_down_key);
    if (button_down_data == NULL) {
        // NOTE: Uninline.
        return main_menu_fatal_error();
    }

    for (int index = 0; index < MAIN_MENU_BUTTON_COUNT; index++) {
        buttons[index] = -1;
    }

    // Without the translation there is no text for options, leave the last row
    // empty like in the original.
    int rows[MAIN_MENU_BUTTON_COUNT];
    int row = 0;
    for (int index = 0; index < MAIN_MENU_BUTTON_COUNT; index++) {
        rows[index] = index == MAIN_MENU_BUTTON_OPTIONS && options_text == NULL ? -1 : row++;
    }

    for (int index = 0; index < MAIN_MENU_BUTTON_COUNT; index++) {
        if (rows[index] == -1) {
            continue;
        }

        buttons[index] = win_register_button(main_window,
            panel_x + 24,
            panel_y + 24 + 41 * rows[index],
            26,
            26,
            -1,
            -1,
            1111,
            button_values[index],
            button_up_data,
            button_down_data,
            NULL,
            BUTTON_FLAG_TRANSPARENT);
        if (buttons[index] == -1) {
            // NOTE: Uninline.
            return main_menu_fatal_error();
        }

        win_register_button_mask(buttons[index], button_up_data);

        // PT-BR: the whole row reacts to mouse, not only the red button.
        win_button_set_label(buttons[index], 153);
    }

    text_font(104);

    for (int index = 0; index < MAIN_MENU_BUTTON_COUNT; index++) {
        if (rows[index] == -1) {
            continue;
        }

        const char* text = options_text;
        if (index != MAIN_MENU_BUTTON_OPTIONS) {
            msg.num = index < MAIN_MENU_BUTTON_OPTIONS ? 9 + index : 8 + index;
            if (!message_search(&misc_message_file, &msg)) {
                continue;
            }
            text = msg.text;
        }

        int text_x = panel_x + 119 - text_width(text) / 2;
        text_to_buf(main_window_buf + window_width * (panel_y + 25 + 41 * rows[index]) + text_x,
            text,
            window_width - text_x - 1,
            window_width,
            colorTable[21091]);
    }

    text_font(oldFont);

    main_menu_created = true;
    main_menu_is_hidden = true;

    return 0;
}

// 0x473298
void main_menu_destroy()
{
    if (!main_menu_created) {
        return;
    }

    for (int index = 0; index < MAIN_MENU_BUTTON_COUNT; index++) {
        // FIXME: Why it tries to free only invalid buttons?
        if (buttons[index] == -1) {
            win_delete_button(buttons[index]);
        }
    }

    if (button_down_data) {
        art_ptr_unlock(button_down_key);
        button_down_key = NULL;
        button_down_data = NULL;
    }

    if (button_up_data) {
        art_ptr_unlock(button_up_key);
        button_up_key = NULL;
        button_up_data = NULL;
    }

    if (main_window != -1) {
        win_delete(main_window);
        main_window = -1;
    }

    main_menu_free_high_resolution_art();

    main_menu_created = false;
}

// 0x473330
void main_menu_hide(bool animate)
{
    if (!main_menu_created) {
        return;
    }

    if (main_menu_is_hidden) {
        return;
    }

    soundUpdate();

    if (animate) {
        palette_fade_to(black_palette);
        soundUpdate();
    }

    win_hide(main_window);
    svgaSetUnderlay(NULL, 0, 0);

    main_menu_is_hidden = true;
}

// 0x473378
void main_menu_show(bool animate)
{
    if (!main_menu_created) {
        return;
    }

    if (!main_menu_is_hidden) {
        return;
    }

    if (high_resolution_background != NULL) {
        svgaSetUnderlay(art_frame_data(high_resolution_background, 0, 0),
            art_frame_width(high_resolution_background, 0, 0),
            art_frame_length(high_resolution_background, 0, 0));
    }

    win_show(main_window);

    if (animate) {
        loadColorTable("color.pal");
        palette_fade_to(cmap);
    }

    main_menu_is_hidden = false;
}

// 0x4733BC
int main_menu_is_shown()
{
    return main_menu_created ? main_menu_is_hidden == 0 : 0;
}

// 0x4733D8
int main_menu_is_enabled()
{
    return 1;
}

// 0x4733E0
void main_menu_set_timeout(unsigned int timeout)
{
    main_menu_timeout = 60000 * timeout;
}

// 0x473400
unsigned int main_menu_get_timeout()
{
    return main_menu_timeout / 1000 / 60;
}

// 0x47341C
int main_menu_loop()
{
    in_main_menu = true;

    bool oldCursorIsHidden = mouse_hidden();
    if (oldCursorIsHidden) {
        mouse_show();
    }

    unsigned int tick = get_time();

    int rc = -1;
    while (rc == -1) {
        sharedFpsLimiter.mark();

        int keyCode = get_input();

        for (int buttonIndex = 0; buttonIndex < MAIN_MENU_BUTTON_COUNT; buttonIndex++) {
            if (keyCode == button_values[buttonIndex] || keyCode == toupper(button_values[buttonIndex])) {
                // NOTE: Uninline.
                main_menu_play_sound("nmselec1");

                rc = return_values[buttonIndex];

                if (buttonIndex == MAIN_MENU_BUTTON_CREDITS && (keys[SDL_SCANCODE_RSHIFT] != KEY_STATE_UP || keys[SDL_SCANCODE_LSHIFT] != KEY_STATE_UP)) {
                    rc = MAIN_MENU_QUOTES;
                }

                break;
            }
        }

        if (rc == -1) {
            if (keyCode == KEY_CTRL_R) {
                rc = MAIN_MENU_SELFRUN;
                continue;
            } else if (keyCode == KEY_PLUS || keyCode == KEY_EQUAL) {
                IncGamma();
            } else if (keyCode == KEY_MINUS || keyCode == KEY_UNDERSCORE) {
                DecGamma();
            } else if (keyCode == KEY_UPPERCASE_D || keyCode == KEY_LOWERCASE_D) {
                rc = MAIN_MENU_SCREENSAVER;
                continue;
            } else if (keyCode == 1111) {
                if (!(mouse_get_buttons() & MOUSE_EVENT_LEFT_BUTTON_REPEAT)) {
                    // NOTE: Uninline.
                    main_menu_play_sound("nmselec0");
                }
                continue;
            }
        }

        if (keyCode == KEY_ESCAPE || game_user_wants_to_quit == 3) {
            rc = MAIN_MENU_EXIT;

            // NOTE: Uninline.
            main_menu_play_sound("nmselec1");
            break;
        } else if (game_user_wants_to_quit == 2) {
            game_user_wants_to_quit = 0;
        } else {
            if (elapsed_time(tick) >= main_menu_timeout) {
                rc = MAIN_MENU_TIMEOUT;
            }
        }

        renderPresent();
        sharedFpsLimiter.throttle();
    }

    if (oldCursorIsHidden) {
        mouse_hide();
    }

    in_main_menu = false;

    return rc;
}

// 0x4735B8
static int main_menu_fatal_error()
{
    main_menu_destroy();

    return -1;
}

// PT-BR: small texts at the bottom are over bright parts of the picture, so they
// have an outline.
static void main_menu_draw_footer(const char* text, int x, int y, int pitch)
{
    unsigned char* dest = main_window_buf + pitch * y + x;
    int length = pitch - x - 1;
    if (svgaIsHdEnabled()) {
        text_to_buf(dest, text, length, pitch, colorTable[21204] | FONT_SHADOW);
        return;
    }

    // Very dark gray, black is transparent here.
    int color = colorTable[(2 << 10) | (2 << 5) | 2];
    for (int offset_y = -1; offset_y <= 1; offset_y++) {
        for (int offset_x = -1; offset_x <= 1; offset_x++) {
            text_to_buf(dest + pitch * offset_y + offset_x, text, length - offset_x, pitch, color);
        }
    }
    text_to_buf(dest, text, length, pitch, colorTable[21204]);
}

static bool main_menu_load_high_resolution_art()
{
    high_resolution_background = load_frame("art\\intrface\\HR_MAINMENU.frm");
    high_resolution_panel = load_frame("art\\intrface\\HR_MENU_BG.FRM");

    if (high_resolution_background != NULL
        && high_resolution_panel != NULL
        && art_frame_width(high_resolution_background, 0, 0) >= MAIN_MENU_WINDOW_WIDTH
        && art_frame_length(high_resolution_background, 0, 0) >= MAIN_MENU_WINDOW_HEIGHT
        && art_frame_width(high_resolution_panel, 0, 0) == MAIN_MENU_PANEL_WIDTH
        && art_frame_length(high_resolution_panel, 0, 0) == MAIN_MENU_PANEL_HEIGHT) {
        return true;
    }

    main_menu_free_high_resolution_art();
    return false;
}

static void main_menu_free_high_resolution_art()
{
    svgaSetUnderlay(NULL, 0, 0);

    if (high_resolution_background != NULL) {
        mem_free(high_resolution_background);
        high_resolution_background = NULL;
    }

    if (high_resolution_panel != NULL) {
        mem_free(high_resolution_panel);
        high_resolution_panel = NULL;
    }
}

// 0x4735C4
static void main_menu_play_sound(const char* fileName)
{
    gsound_play_sfx_file(fileName);
}

} // namespace fallout
