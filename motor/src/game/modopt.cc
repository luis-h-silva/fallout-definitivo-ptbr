#include "game/modopt.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>

#include <SDL.h>

#include "audio_engine.h"
#include "game/art.h"
#include "game/bmpdlog.h"
#include "game/cycle.h"
#include "game/fontmgr.h"
#include "game/game.h"
#include "game/gmouse.h"
#include "game/gsound.h"
#include "game/guide.h"
#include "game/loadsave.h"
#include "game/map.h"
#include "game/message.h"
#include "game/modcfg.h"
#include "game/options.h"
#include "game/palette.h"
#include "game/wordwrap.h"
#include "platform_compat.h"
#include "plib/color/color.h"
#include "plib/gnw/button.h"
#include "plib/gnw/dxinput.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/grbuf.h"
#include "plib/gnw/input.h"
#include "plib/gnw/svga.h"
#include "plib/gnw/text.h"

namespace fallout {

#define MOD_OPTIONS_WINDOW_WIDTH 640
#define MOD_OPTIONS_WINDOW_HEIGHT 480

// Dark panel on the left.
#define MOD_OPTIONS_PANEL_X 48
#define MOD_OPTIONS_PANEL_Y 49
#define MOD_OPTIONS_PANEL_WIDTH 244
#define MOD_OPTIONS_PANEL_HEIGHT 399

#define MOD_OPTIONS_LEFT 62
#define MOD_OPTIONS_WIDTH 216
#define MOD_OPTIONS_TOP 66

#define MOD_OPTIONS_BOX_HEIGHT 18
#define MOD_OPTIONS_CHECK_SIZE 11

#define MOD_OPTIONS_INFO_X 397
#define MOD_OPTIONS_INFO_Y 254
#define MOD_OPTIONS_INFO_WIDTH 164
#define MOD_OPTIONS_INFO_HEIGHT 60

// Only what players really change. Everything else is in `fallout-ptbr.ini`.
typedef enum ModOption {
    MOD_OPTION_WINDOW_MODE,
    MOD_OPTION_MONITOR,
    MOD_OPTION_SCALE,
    MOD_OPTION_HD,
    MOD_OPTION_CLEAR_TEXT,
    MOD_OPTION_HIGHLIGHT,
    MOD_OPTION_AUTOSAVE,
    MOD_OPTION_SKIP_INTRO,
    MOD_OPTION_TIPS,
    MOD_OPTION_PREFERENCES,
    MOD_OPTION_GUIDE,
    MOD_OPTION_COUNT,
} ModOption;

typedef enum ControlType {
    CONTROL_LIST,
    CONTROL_CHECK,
    CONTROL_LINK,
} ControlType;

typedef struct Control {
    ControlType type;
    bool visible;
    // Area which reacts to the mouse.
    Rect area;
    // Box with the value.
    Rect box;
} Control;

#define MOD_OPTIONS_MAX_CHOICES 8

typedef struct Popup {
    int option; // -1 - closed
    int count;
    int selected;
    int current;
    Rect rect;
} Popup;

typedef enum ModOptionsFrm {
    MOD_OPTIONS_FRM_BACKGROUND,
    MOD_OPTIONS_FRM_COVER,
    MOD_OPTIONS_FRM_BUTTON_UP,
    MOD_OPTIONS_FRM_BUTTON_DOWN,
    MOD_OPTIONS_FRM_COUNT,
} ModOptionsFrm;

static MessageList mod_message_file;
static MessageListItem mod_message;

static bool load_messages()
{
    if (!message_init(&mod_message_file)) {
        return false;
    }

    char path[COMPAT_MAX_PATH];
    snprintf(path, sizeof(path), "%s%s", msg_path, "modptbr.msg");
    if (!message_load(&mod_message_file, path)) {
        message_exit(&mod_message_file);
        return false;
    }

    return true;
}

const char* mod_options_button_text(bool from_main_menu)
{
    static char text[2][40];
    if (!load_messages()) {
        return NULL;
    }

    char* dest = text[from_main_menu ? 1 : 0];
    snprintf(dest, sizeof(text[0]), "%s", getmsg(&mod_message_file, &mod_message, from_main_menu ? 103 : 104));
    message_exit(&mod_message_file);
    return dest;
}

static int get_max_scale()
{
    SDL_DisplayMode mode;
    if (SDL_GetDesktopDisplayMode(gModSettings.monitor - 1, &mode) != 0
        && SDL_GetDesktopDisplayMode(0, &mode) != 0) {
        return 1;
    }
    return std::max(std::min(mode.w / 640, mode.h / 480), 1);
}

static int get_automatic_scale()
{
    VideoOptions video_options;
    modSettingsGetVideoOptions(&video_options);
    video_options.scale = 0;
    svgaResolveVideoOptions(&video_options);
    return video_options.scale;
}

static bool* get_flag(int option)
{
    switch (option) {
    case MOD_OPTION_HD:
        return &(gModSettings.hd);
    case MOD_OPTION_CLEAR_TEXT:
        return &(gModSettings.clearText);
    case MOD_OPTION_HIGHLIGHT:
        return &(gModSettings.highlight);
    case MOD_OPTION_AUTOSAVE:
        return &(gModSettings.autosave);
    case MOD_OPTION_SKIP_INTRO:
        return &(gModSettings.skipIntro);
    case MOD_OPTION_TIPS:
        return &(gModSettings.tips);
    }
    return NULL;
}

// Lists show choices in this order.
static const int window_modes[WINDOW_MODE_COUNT] = {
    WINDOW_MODE_FULLSCREEN,
    WINDOW_MODE_BORDERLESS,
    WINDOW_MODE_WINDOWED,
};

static int get_choices_count(int option)
{
    switch (option) {
    case MOD_OPTION_WINDOW_MODE:
        return WINDOW_MODE_COUNT;
    case MOD_OPTION_MONITOR:
        return std::min(std::max(SDL_GetNumVideoDisplays(), 1), MOD_OPTIONS_MAX_CHOICES);
    case MOD_OPTION_SCALE:
        return std::min(get_max_scale() + 1, MOD_OPTIONS_MAX_CHOICES);
    }
    return 0;
}

static int get_choice(int option)
{
    int choice = 0;
    switch (option) {
    case MOD_OPTION_WINDOW_MODE:
        while (choice < WINDOW_MODE_COUNT - 1 && window_modes[choice] != gModSettings.windowMode) {
            choice++;
        }
        break;
    case MOD_OPTION_MONITOR:
        choice = gModSettings.monitor - 1;
        break;
    case MOD_OPTION_SCALE:
        choice = gModSettings.scale;
        break;
    }
    return std::min(std::max(choice, 0), get_choices_count(option) - 1);
}

static void get_choice_text(int option, int choice, char* dest, size_t size)
{
    switch (option) {
    case MOD_OPTION_WINDOW_MODE:
        snprintf(dest, size, "%s", getmsg(&mod_message_file, &mod_message, 300 + window_modes[choice]));
        break;
    case MOD_OPTION_MONITOR: {
        // Names can have letters which are not in the font.
        const char* name = SDL_GetDisplayName(choice);
        bool is_simple = name != NULL && *name != '\0' && strlen(name) <= 20;
        for (const char* ch = name; is_simple && *ch != '\0'; ch++) {
            is_simple = *ch >= ' ' && *ch < 127;
        }
        if (is_simple) {
            snprintf(dest, size, "%d: %s", choice + 1, name);
        } else {
            snprintf(dest, size, getmsg(&mod_message_file, &mod_message, 310), choice + 1);
        }
        break;
    }
    case MOD_OPTION_SCALE:
        if (choice == 0) {
            snprintf(dest, size, getmsg(&mod_message_file, &mod_message, 320), get_automatic_scale());
        } else {
            snprintf(dest, size, "%dx", choice);
        }
        break;
    }
}

// Makes settings which do not need restart work right away.
static void apply_settings()
{
    const ModSettings* s = &gModSettings;
    svgaSetFixedScreenMode(s->fixedScreens);
    svgaSetSharpFilter(s->sharpFilter);
    if (FMtext_get_clear() != s->clearText) {
        FMtext_set_clear(s->clearText);
        // Labels on pictures change when they are loaded again.
        art_flush();
    }
    svgaSetSmoothMovies(s->smoothMovies);
    svgaSetHd(s->hd);
    svgaSetDisplay(s->monitor - 1);
    svgaSetWindowMode(s->windowMode);
    dxinput_set_absolute_mouse(s->absoluteMouse);
}

static void set_choice(int option, int choice)
{
    switch (option) {
    case MOD_OPTION_WINDOW_MODE:
        gModSettings.windowMode = window_modes[choice];
        break;
    case MOD_OPTION_MONITOR:
        gModSettings.monitor = choice + 1;
        gModSettings.scale = std::min(gModSettings.scale, get_max_scale());
        break;
    case MOD_OPTION_SCALE:
        gModSettings.scale = choice;
        break;
    }
    apply_settings();
}

static void set_rect(Rect* rect, int x, int y, int width, int height)
{
    rect->ulx = x;
    rect->uly = y;
    rect->lrx = x + width - 1;
    rect->lry = y + height - 1;
}

static bool is_inside(const Rect* rect, int x, int y)
{
    return x >= rect->ulx && x <= rect->lrx && y >= rect->uly && y <= rect->lry;
}

// Places controls and returns positions of section titles.
static void place_controls(Control* controls, int titles[2])
{
    int y = MOD_OPTIONS_TOP;
    for (int option = 0; option < MOD_OPTION_COUNT; option++) {
        Control* control = &(controls[option]);
        control->type = option <= MOD_OPTION_SCALE ? CONTROL_LIST : (option >= MOD_OPTION_PREFERENCES ? CONTROL_LINK : CONTROL_CHECK);
        control->visible = option != MOD_OPTION_MONITOR || get_choices_count(option) > 1;
        if (!control->visible) {
            continue;
        }

        if (option == MOD_OPTION_WINDOW_MODE) {
            titles[0] = y;
            y += 21;
        } else if (option == MOD_OPTION_HD) {
            y += 4;
        } else if (option == MOD_OPTION_HIGHLIGHT) {
            y += 14;
            titles[1] = y;
            y += 19;
        } else if (option == MOD_OPTION_PREFERENCES) {
            y += 12;
        }

        switch (control->type) {
        case CONTROL_LIST:
            set_rect(&(control->area), MOD_OPTIONS_LEFT, y, MOD_OPTIONS_WIDTH, 13 + MOD_OPTIONS_BOX_HEIGHT);
            set_rect(&(control->box), MOD_OPTIONS_LEFT, y + 13, MOD_OPTIONS_WIDTH, MOD_OPTIONS_BOX_HEIGHT);
            y += 13 + MOD_OPTIONS_BOX_HEIGHT + 8;
            break;
        case CONTROL_CHECK:
            set_rect(&(control->area), MOD_OPTIONS_LEFT, y, MOD_OPTIONS_WIDTH, 21);
            set_rect(&(control->box), MOD_OPTIONS_LEFT, y + 5, MOD_OPTIONS_CHECK_SIZE, MOD_OPTIONS_CHECK_SIZE);
            y += 21;
            break;
        case CONTROL_LINK:
            set_rect(&(control->area), MOD_OPTIONS_LEFT, y, MOD_OPTIONS_WIDTH, MOD_OPTIONS_BOX_HEIGHT);
            control->box = control->area;
            y += MOD_OPTIONS_BOX_HEIGHT + 6;
            break;
        }
    }
}

static void open_popup(Popup* popup, const Control* control, int option)
{
    popup->option = option;
    popup->count = get_choices_count(option);
    popup->current = get_choice(option);
    popup->selected = popup->current;

    int height = popup->count * MOD_OPTIONS_BOX_HEIGHT + 4;
    int y = control->box.lry + 2;
    if (y + height > MOD_OPTIONS_PANEL_Y + MOD_OPTIONS_PANEL_HEIGHT) {
        y = control->box.uly - 1 - height;
    }
    set_rect(&(popup->rect), control->box.ulx, y, MOD_OPTIONS_WIDTH, height);
}

static void fill_rect(unsigned char* buf, const Rect* rect, int color)
{
    buf_fill(buf + MOD_OPTIONS_WINDOW_WIDTH * rect->uly + rect->ulx, rectGetWidth(rect), rectGetHeight(rect), MOD_OPTIONS_WINDOW_WIDTH, color);
}

static void frame_rect(unsigned char* buf, const Rect* rect, int color)
{
    int width = rectGetWidth(rect);
    int height = rectGetHeight(rect);
    unsigned char* dest = buf + MOD_OPTIONS_WINDOW_WIDTH * rect->uly + rect->ulx;
    buf_fill(dest, width, 1, MOD_OPTIONS_WINDOW_WIDTH, color);
    buf_fill(dest + MOD_OPTIONS_WINDOW_WIDTH * (height - 1), width, 1, MOD_OPTIONS_WINDOW_WIDTH, color);
    buf_fill(dest, 1, height, MOD_OPTIONS_WINDOW_WIDTH, color);
    buf_fill(dest + width - 1, 1, height, MOD_OPTIONS_WINDOW_WIDTH, color);
}

static void draw_text(unsigned char* buf, int x, int y, int width, const char* text, int color)
{
    text_to_buf(buf + MOD_OPTIONS_WINDOW_WIDTH * y + x, text, width, MOD_OPTIONS_WINDOW_WIDTH, color);
}

static void draw_icon(unsigned char* buf, int x, int y, const char* const* rows, int color)
{
    for (int index = 0; rows[index] != NULL; index++) {
        unsigned char* dest = buf + MOD_OPTIONS_WINDOW_WIDTH * (y + index) + x;
        for (const char* ch = rows[index]; *ch != '\0'; ch++, dest++) {
            if (*ch == '#') {
                *dest = color;
            }
        }
    }
}

static const char* const tick_icon[] = {
    "......#",
    ".....##",
    "#...##.",
    "##.##..",
    ".###...",
    "..#....",
    NULL,
};

static const char* const down_icon[] = {
    "#######",
    ".#####.",
    "..###..",
    "...#...",
    NULL,
};

static const char* const right_icon[] = {
    "#...",
    "##..",
    "###.",
    "####",
    "###.",
    "##..",
    "#...",
    NULL,
};

static void draw_window(int win, unsigned char* background, const Control* controls, const int titles[2], const Popup* popup, int selected)
{
    int title_color = colorTable[29448]; // amber
    int label_color = colorTable[576]; // green
    int value_color = colorTable[992]; // bright green
    int line_color = colorTable[384]; // dark green
    int focus_color = colorTable[32747]; // light yellow
    int focus_background = colorTable[256]; // very dark green

    unsigned char* buf = win_get_buf(win);
    int offset = MOD_OPTIONS_WINDOW_WIDTH * MOD_OPTIONS_PANEL_Y + MOD_OPTIONS_PANEL_X;
    buf_to_buf(background + offset, MOD_OPTIONS_PANEL_WIDTH, MOD_OPTIONS_PANEL_HEIGHT, MOD_OPTIONS_WINDOW_WIDTH, buf + offset, MOD_OPTIONS_WINDOW_WIDTH);

    text_font(101);
    int text_offset = (MOD_OPTIONS_BOX_HEIGHT - text_height()) / 2 + 1;
    char text[256];

    for (int index = 0; index < 2; index++) {
        snprintf(text, sizeof(text), "%s", getmsg(&mod_message_file, &mod_message, 120 + index));
        draw_text(buf, MOD_OPTIONS_LEFT, titles[index], MOD_OPTIONS_WIDTH, text, title_color);
        int line_y = titles[index] + text_height() / 2;
        int line_x = MOD_OPTIONS_LEFT + text_width(text) + 8;
        buf_fill(buf + MOD_OPTIONS_WINDOW_WIDTH * line_y + line_x, MOD_OPTIONS_LEFT + MOD_OPTIONS_WIDTH - line_x, 1, MOD_OPTIONS_WINDOW_WIDTH, line_color);
    }

    for (int option = 0; option < MOD_OPTION_COUNT; option++) {
        const Control* control = &(controls[option]);
        if (!control->visible) {
            continue;
        }

        bool is_selected = option == selected;
        const Rect* box = &(control->box);
        snprintf(text, sizeof(text), "%s", getmsg(&mod_message_file, &mod_message, 200 + option));

        switch (control->type) {
        case CONTROL_LIST:
            draw_text(buf, control->area.ulx, control->area.uly, MOD_OPTIONS_WIDTH, text, is_selected ? focus_color : label_color);
            if (is_selected) fill_rect(buf, box, focus_background);
            frame_rect(buf, box, is_selected ? focus_color : line_color);
            get_choice_text(option, get_choice(option), text, sizeof(text));
            draw_text(buf, box->ulx + 8, box->uly + text_offset, MOD_OPTIONS_WIDTH - 28, text, is_selected ? focus_color : value_color);
            draw_icon(buf, box->lrx - 14, box->uly + 7, down_icon, is_selected ? focus_color : value_color);
            break;
        case CONTROL_CHECK: {
            bool is_on = *get_flag(option);
            if (is_selected) fill_rect(buf, box, focus_background);
            frame_rect(buf, box, is_selected ? focus_color : (is_on ? label_color : line_color));
            if (is_on) draw_icon(buf, box->ulx + 2, box->uly + 3, tick_icon, is_selected ? focus_color : value_color);
            draw_text(buf, box->lrx + 8, control->area.uly + (21 - text_height()) / 2 + 1, MOD_OPTIONS_WIDTH - 20, text, is_selected ? focus_color : (is_on ? value_color : label_color));
            break;
        }
        case CONTROL_LINK:
            if (is_selected) fill_rect(buf, box, focus_background);
            frame_rect(buf, box, is_selected ? focus_color : line_color);
            draw_text(buf, box->ulx + 8, box->uly + text_offset, MOD_OPTIONS_WIDTH - 28, text, is_selected ? focus_color : value_color);
            draw_icon(buf, box->lrx - 12, box->uly + 6, right_icon, is_selected ? focus_color : value_color);
            break;
        }
    }

    if (popup->option != -1) {
        Rect rect = popup->rect;
        fill_rect(buf, &rect, colorTable[1057]);
        frame_rect(buf, &rect, focus_color);
        for (int choice = 0; choice < popup->count; choice++) {
            Rect row;
            set_rect(&row, rect.ulx + 2, rect.uly + 2 + MOD_OPTIONS_BOX_HEIGHT * choice, rectGetWidth(&rect) - 4, MOD_OPTIONS_BOX_HEIGHT);
            bool is_selected = choice == popup->selected;
            if (is_selected) fill_rect(buf, &row, focus_background);
            int color = is_selected ? focus_color : value_color;
            if (choice == popup->current) draw_icon(buf, row.ulx + 5, row.uly + 6, tick_icon, color);
            get_choice_text(popup->option, choice, text, sizeof(text));
            draw_text(buf, row.ulx + 18, row.uly + text_offset, rectGetWidth(&row) - 20, text, color);
        }
    }

    int info_offset = MOD_OPTIONS_WINDOW_WIDTH * MOD_OPTIONS_INFO_Y + MOD_OPTIONS_INFO_X;
    buf_to_buf(background + info_offset,
        MOD_OPTIONS_INFO_WIDTH,
        MOD_OPTIONS_INFO_HEIGHT,
        MOD_OPTIONS_WINDOW_WIDTH,
        buf + info_offset,
        MOD_OPTIONS_WINDOW_WIDTH);

    snprintf(text, sizeof(text), "%s", getmsg(&mod_message_file, &mod_message, selected == MOD_OPTION_HD && gModSettings.hd && !svgaIsHdAvailable() ? 520 : 500 + selected));
    short beginnings[WORD_WRAP_MAX_COUNT];
    short count;
    if (word_wrap(text, MOD_OPTIONS_INFO_WIDTH, beginnings, &count) == 0) {
        for (int index = 0; index < count - 1; index++) {
            int y = index * (text_height() + 1);
            if (y + text_height() > MOD_OPTIONS_INFO_HEIGHT) {
                break;
            }

            char* beginning = text + beginnings[index];
            char* ending = text + beginnings[index + 1];
            char ch = *ending;
            *ending = '\0';
            draw_text(buf, MOD_OPTIONS_INFO_X, MOD_OPTIONS_INFO_Y + y, MOD_OPTIONS_INFO_WIDTH, beginning, value_color);
            *ending = ch;
        }
    }

    win_draw(win);
}

static int get_option_at(const Control* controls, int x, int y)
{
    for (int option = 0; option < MOD_OPTION_COUNT; option++) {
        if (controls[option].visible && is_inside(&(controls[option].area), x, y)) {
            return option;
        }
    }
    return -1;
}

static int get_popup_choice_at(const Popup* popup, int x, int y)
{
    if (!is_inside(&(popup->rect), x, y)) {
        return -1;
    }
    return std::min(std::max((y - popup->rect.uly - 2) / MOD_OPTIONS_BOX_HEIGHT, 0), popup->count - 1);
}

// Tells that there is no sound because of the computer, once per run.
void mod_options_audio_warning()
{
    static bool is_shown = false;
    if (is_shown || !audioEngineIsSilent() || !load_messages()) {
        return;
    }
    is_shown = true;

    char title[128];
    char lines[3][128];
    const char* body[3];
    snprintf(title, sizeof(title), "%s", getmsg(&mod_message_file, &mod_message, 109));
    for (int index = 0; index < 3; index++) {
        snprintf(lines[index], sizeof(lines[index]), "%s", getmsg(&mod_message_file, &mod_message, 110 + index));
        body[index] = lines[index];
    }
    message_exit(&mod_message_file);

    int old_font = text_curr();
    gmouse_set_cursor(MOUSE_CURSOR_ARROW);
    dialog_out(title, body, 3, 169, 116, colorTable[32328], NULL, colorTable[32328], DIALOG_BOX_LARGE);
    text_font(old_font);
}

void mod_options_screen(bool from_main_menu)
{
    static const int graphic_ids[MOD_OPTIONS_FRM_COUNT] = {
        237, // lsgame.frm - load/save game
        239, // lscover.frm - load/save game
        8, // lilredup.frm - little red button up
        9, // lilreddn.frm - little red button down
    };

    if (!load_messages()) {
        return;
    }

    CacheEntry* handles[MOD_OPTIONS_FRM_COUNT];
    unsigned char* graphics[MOD_OPTIONS_FRM_COUNT];
    Size sizes[MOD_OPTIONS_FRM_COUNT];
    for (int index = 0; index < MOD_OPTIONS_FRM_COUNT; index++) {
        int fid = art_id(OBJ_TYPE_INTERFACE, graphic_ids[index], 0, 0, 0);
        graphics[index] = art_lock(fid, &(handles[index]), &(sizes[index].width), &(sizes[index].height));
        if (graphics[index] == NULL) {
            while (--index >= 0) {
                art_ptr_unlock(handles[index]);
            }
            message_exit(&mod_message_file);
            return;
        }
    }

    int old_font = text_curr();
    int win = win_add((screenGetWidth() - MOD_OPTIONS_WINDOW_WIDTH) / 2,
        (screenGetHeight() - MOD_OPTIONS_WINDOW_HEIGHT) / 2,
        MOD_OPTIONS_WINDOW_WIDTH,
        MOD_OPTIONS_WINDOW_HEIGHT,
        256,
        WINDOW_MODAL | WINDOW_DONT_MOVE_TOP);
    if (win == -1) {
        for (int index = 0; index < MOD_OPTIONS_FRM_COUNT; index++) {
            art_ptr_unlock(handles[index]);
        }
        message_exit(&mod_message_file);
        return;
    }

    win_set_fixed_screen(win, MOD_OPTIONS_WINDOW_HEIGHT);

    bool cursor_was_hidden = mouse_hidden();
    if (cursor_was_hidden) {
        mouse_show();
    }
    gmouse_set_cursor(MOUSE_CURSOR_ARROW);

    unsigned char* buf = win_get_buf(win);
    unsigned char* background = graphics[MOD_OPTIONS_FRM_BACKGROUND];
    buf_to_buf(background, MOD_OPTIONS_WINDOW_WIDTH, MOD_OPTIONS_WINDOW_HEIGHT, MOD_OPTIONS_WINDOW_WIDTH, buf, MOD_OPTIONS_WINDOW_WIDTH);
    buf_to_buf(graphics[MOD_OPTIONS_FRM_COVER],
        sizes[MOD_OPTIONS_FRM_COVER].width,
        sizes[MOD_OPTIONS_FRM_COVER].height,
        sizes[MOD_OPTIONS_FRM_COVER].width,
        buf + MOD_OPTIONS_WINDOW_WIDTH * 39 + 340,
        MOD_OPTIONS_WINDOW_WIDTH);

    text_font(103);
    text_to_buf(buf + MOD_OPTIONS_WINDOW_WIDTH * 27 + 48, getmsg(&mod_message_file, &mod_message, 100), MOD_OPTIONS_WINDOW_WIDTH, MOD_OPTIONS_WINDOW_WIDTH, colorTable[18979] | FONT_ALIGN_LEFT);
    text_to_buf(buf + MOD_OPTIONS_WINDOW_WIDTH * 348 + 410, getmsg(&mod_message_file, &mod_message, 101), MOD_OPTIONS_WINDOW_WIDTH, MOD_OPTIONS_WINDOW_WIDTH, colorTable[18979] | FONT_ALIGN_LEFT);
    text_to_buf(buf + MOD_OPTIONS_WINDOW_WIDTH * 348 + 515, getmsg(&mod_message_file, &mod_message, 102), MOD_OPTIONS_WINDOW_WIDTH, MOD_OPTIONS_WINDOW_WIDTH, colorTable[18979] | FONT_ALIGN_LEFT);

    int buttons[2];
    for (int index = 0; index < 2; index++) {
        int btn = win_register_button(win,
            index == 0 ? 391 : 495,
            349,
            sizes[MOD_OPTIONS_FRM_BUTTON_DOWN].width,
            sizes[MOD_OPTIONS_FRM_BUTTON_DOWN].height,
            -1,
            -1,
            -1,
            500 + index,
            graphics[MOD_OPTIONS_FRM_BUTTON_UP],
            graphics[MOD_OPTIONS_FRM_BUTTON_DOWN],
            NULL,
            BUTTON_FLAG_TRANSPARENT);
        buttons[index] = btn;
        if (btn != -1) {
            win_button_set_label(btn, 82);
            win_register_button_sound_func(btn, gsound_red_butt_press, gsound_red_butt_release);
        }
    }

    // Could be changed with Alt+Enter or by moving the window.
    gModSettings.windowMode = svgaGetWindowMode();
    gModSettings.monitor = svgaGetDisplay() + 1;

    ModSettings old_settings = gModSettings;
    Control controls[MOD_OPTION_COUNT];
    int titles[2];
    place_controls(controls, titles);

    Popup popup;
    popup.option = -1;

    int selected = 0;
    int old_mouse_x = -1;
    int old_mouse_y = -1;
    bool redraw = true;
    int rc = -1;
    while (rc == -1) {
        sharedFpsLimiter.mark();

        int key_code = get_input();
        convertMouseWheelToArrowKey(&key_code);

        int mouse_x;
        int mouse_y;
        mouse_get_position(&mouse_x, &mouse_y);
        mouse_x -= (screenGetWidth() - MOD_OPTIONS_WINDOW_WIDTH) / 2;
        mouse_y -= (screenGetHeight() - MOD_OPTIONS_WINDOW_HEIGHT) / 2;
        int option_at = get_option_at(controls, mouse_x, mouse_y);

        // What is under the cursor becomes selected when mouse moves.
        if (mouse_x != old_mouse_x || mouse_y != old_mouse_y) {
            if (old_mouse_x != -1) {
                if (popup.option != -1) {
                    int choice = get_popup_choice_at(&popup, mouse_x, mouse_y);
                    if (choice != -1 && choice != popup.selected) {
                        popup.selected = choice;
                        redraw = true;
                    }
                } else if (option_at != -1 && option_at != selected) {
                    selected = option_at;
                    redraw = true;
                }
            }
            old_mouse_x = mouse_x;
            old_mouse_y = mouse_y;
        }

        bool activate = false;
        bool click = (mouse_get_buttons() & (MOUSE_EVENT_LEFT_BUTTON_DOWN | MOUSE_EVENT_LEFT_BUTTON_REPEAT)) == MOUSE_EVENT_LEFT_BUTTON_DOWN;
        if (click) {
            if (popup.option != -1) {
                int choice = get_popup_choice_at(&popup, mouse_x, mouse_y);
                if (choice != -1) {
                    popup.selected = choice;
                    activate = true;
                } else {
                    key_code = KEY_ESCAPE;
                }
            } else if (option_at != -1) {
                selected = option_at;
                activate = true;
            }
        }

        switch (key_code) {
        case 500:
            if (popup.option == -1) rc = 1;
            break;
        case 501:
            if (popup.option == -1) rc = 0;
            break;
        case KEY_ESCAPE:
            if (popup.option != -1) {
                popup.option = -1;
                gsound_play_sfx_file("ib1p1xx1");
                redraw = true;
            } else {
                rc = 0;
            }
            break;
        case KEY_ARROW_UP:
        case KEY_ARROW_DOWN: {
            int delta = key_code == KEY_ARROW_UP ? -1 : 1;
            if (popup.option != -1) {
                popup.selected = std::min(std::max(popup.selected + delta, 0), popup.count - 1);
            } else {
                do {
                    selected = (selected + delta + MOD_OPTION_COUNT) % MOD_OPTION_COUNT;
                } while (!controls[selected].visible);
            }
            redraw = true;
            break;
        }
        case KEY_ARROW_LEFT:
        case KEY_ARROW_RIGHT:
            if (popup.option == -1 && controls[selected].type == CONTROL_LIST) {
                int count = get_choices_count(selected);
                set_choice(selected, (get_choice(selected) + (key_code == KEY_ARROW_LEFT ? count - 1 : 1)) % count);
                gsound_play_sfx_file("ib1p1xx1");
                redraw = true;
            }
            break;
        case KEY_RETURN:
        case KEY_SPACE:
            activate = true;
            break;
        case KEY_F12:
            dump_screen();
            break;
        }

        if (game_user_wants_to_quit != 0) {
            rc = 0;
        }

        if (activate && rc == -1) {
            gsound_play_sfx_file("ib1p1xx1");
            if (popup.option != -1) {
                int option = popup.option;
                popup.option = -1;
                if (popup.selected != popup.current) {
                    set_choice(option, popup.selected);
                }
            } else if (controls[selected].type == CONTROL_LIST) {
                open_popup(&popup, &(controls[selected]), selected);
            } else if (controls[selected].type == CONTROL_CHECK) {
                bool* flag = get_flag(selected);
                *flag = !*flag;
                if (selected == MOD_OPTION_TIPS && *flag) {
                    // Show all of them again.
                    gModSettings.tipsSeen = 0;
                }
                apply_settings();
            } else {
                if (selected == MOD_OPTION_GUIDE) {
                    guide_screen();
                } else {
                    show_preferences(from_main_menu);
                }
                gmouse_set_cursor(MOUSE_CURSOR_ARROW);
            }
            redraw = true;
        }

        if (redraw) {
            redraw = false;
            // A click beside the list only closes it.
            for (int index = 0; index < 2; index++) {
                if (buttons[index] != -1) {
                    if (popup.option != -1) {
                        win_disable_button(buttons[index]);
                    } else {
                        win_enable_button(buttons[index]);
                    }
                }
            }
            draw_window(win, background, controls, titles, &popup, selected);
        }

        renderPresent();
        sharedFpsLimiter.throttle();
    }

    if (rc == 1) {
        bool saved = modSettingsSave();
        bool need_restart = gModSettings.scale != old_settings.scale;
        if (!saved || need_restart) {
            char title[128];
            char line[128];
            snprintf(title, sizeof(title), "%s", getmsg(&mod_message_file, &mod_message, saved ? 105 : 107));
            snprintf(line, sizeof(line), "%s", getmsg(&mod_message_file, &mod_message, saved ? 106 : 108));
            const char* body[] = { line };
            dialog_out(title, body, 1, 169, 116, colorTable[32328], NULL, colorTable[32328], DIALOG_BOX_LARGE);
        }
    } else {
        gModSettings = old_settings;
        apply_settings();
    }

    win_delete(win);
    text_font(old_font);

    if (cursor_was_hidden) {
        mouse_hide();
    }

    for (int index = 0; index < MOD_OPTIONS_FRM_COUNT; index++) {
        art_ptr_unlock(handles[index]);
    }
    message_exit(&mod_message_file);
}

} // namespace fallout
