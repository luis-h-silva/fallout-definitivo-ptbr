#include "game/guide.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "game/anim.h"
#include "game/art.h"
#include "game/combat.h"
#include "game/critter.h"
#include "game/cycle.h"
#include "game/display.h"
#include "game/game.h"
#include "game/gdialog.h"
#include "game/gmouse.h"
#include "game/graphlib.h"
#include "game/gsound.h"
#include "game/intface.h"
#include "game/inventry.h"
#include "game/item.h"
#include "game/map.h"
#include "game/message.h"
#include "game/modcfg.h"
#include "game/object.h"
#include "game/options.h"
#include "game/party.h"
#include "game/proto_types.h"
#include "game/stat.h"
#include "game/tile.h"
#include "game/wordwrap.h"
#include "platform_compat.h"
#include "plib/color/color.h"
#include "plib/gnw/button.h"
#include "plib/gnw/debug.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/grbuf.h"
#include "plib/gnw/input.h"
#include "plib/gnw/kb.h"
#include "plib/gnw/svga.h"
#include "plib/gnw/text.h"

namespace fallout {

#define GUIDE_WINDOW_WIDTH 640
#define GUIDE_WINDOW_HEIGHT 480

// Text, dark panel on the left.
#define GUIDE_PANEL_X 48
#define GUIDE_PANEL_Y 49
#define GUIDE_PANEL_WIDTH 244
#define GUIDE_PANEL_HEIGHT 399
#define GUIDE_TEXT_X 62
#define GUIDE_TEXT_Y 62
#define GUIDE_TEXT_WIDTH 218
#define GUIDE_TEXT_BOTTOM 440

// Subjects, in place of the picture of a saved game.
#define GUIDE_LIST_X 366
#define GUIDE_LIST_Y 58
#define GUIDE_LIST_WIDTH 224
#define GUIDE_LIST_HEIGHT 133
#define GUIDE_ROW_HEIGHT 20

#define GUIDE_INFO_X 397
#define GUIDE_INFO_Y 254
#define GUIDE_INFO_WIDTH 164

// Window with perks, it's the source of cards.
#define GUIDE_CARD_FRAME_WIDTH 573
#define GUIDE_CARD_FRAME_HEIGHT 230
#define GUIDE_CARD_PICTURE_X 413
#define GUIDE_CARD_PICTURE_Y 64

// Time without tips after the last one.
#define GUIDE_TIP_PAUSE 15000

#define GUIDE_CARD_X 10
#define GUIDE_CARD_Y 10
#define GUIDE_CARD_TEXT_X 25
#define GUIDE_CARD_BUTTON_HEIGHT 24

// Messages. Subjects are 610, 611 and so on until the first missing one. Text
// of a subject starts at 700 + 20 * index, titles begin with `*`.
#define GUIDE_MAX_PAGES 6
#define GUIDE_MESSAGE_TITLE 600
#define GUIDE_MESSAGE_KEYS 601
#define GUIDE_MESSAGE_INFO 602
#define GUIDE_MESSAGE_SUBJECT 610
#define GUIDE_MESSAGE_TIP 640
#define GUIDE_MESSAGE_TIP_TEXT 650
// Tips after the first ten.
#define GUIDE_MESSAGE_MORE_TIPS 680
#define GUIDE_MESSAGE_MORE_TIPS_TEXT 690
// Replace the text when the player does not have the item from it.
#define GUIDE_MESSAGE_TIP_NO_STIMPAK 670
#define GUIDE_MESSAGE_TIP_NO_ANTIDOTE 671
#define GUIDE_MESSAGE_BUTTON_GUIDE 660
#define GUIDE_MESSAGE_BUTTON_CLOSE 661
#define GUIDE_MESSAGE_BUTTON_NO_TIPS 662
#define GUIDE_MESSAGE_TIPS_ARE_OFF 663
#define GUIDE_MESSAGE_TEXT 700
// Title and text of later tips.
#define GUIDE_MESSAGE_LATER_TIPS 900
#define GUIDE_MESSAGE_SHAFT_ROPE 930
#define GUIDE_MESSAGES_PER_PAGE 20

// The order is the priority. Shown ones are bits of `TIPS_SEEN`, so do not
// change numbers.
typedef enum GuideTip {
    GUIDE_TIP_WOUNDED,
    GUIDE_TIP_POISON,
    GUIDE_TIP_TURN,
    GUIDE_TIP_NO_AMMO,
    GUIDE_TIP_NO_POINTS,
    GUIDE_TIP_LEVEL,
    GUIDE_TIP_REST,
    GUIDE_TIP_ITEMS,
    GUIDE_TIP_NEW_PLAYER,
    GUIDE_TIP_WEAPON,
    GUIDE_TIP_WORLD_MAP,
    GUIDE_TIP_ARRIVAL,
    GUIDE_TIP_TOWN_MAP,
    GUIDE_TIP_QUESTIONS,
    GUIDE_TIP_BARTER,
    GUIDE_TIP_LOCK,
    GUIDE_TIP_SHAFT,
    GUIDE_TIP_COMPANION,
    GUIDE_TIP_RADIATION,
    GUIDE_TIP_CRIPPLED,
    GUIDE_TIP_DARK,
    GUIDE_TIP_HEAVY,
    GUIDE_TIP_ASK,
    GUIDE_TIP_COUNT,
} GuideTip;

typedef enum GuideFrm {
    GUIDE_FRM_BACKGROUND,
    GUIDE_FRM_BUTTON_UP,
    GUIDE_FRM_BUTTON_DOWN,
    GUIDE_FRM_COUNT,
} GuideFrm;

static MessageList guide_message_file;

// Things which have just happened, bits of `GuideNote`.
static int notes = 0;

// A card with any text.
typedef struct GuideCard {
    const char* title;
    const char* text;
    int picture;
    // Message of the button which shows the next card, or -1.
    int more;
    int marks;
} GuideCard;

// When the last tip was closed.
static unsigned int tip_time = 0;

// Places on the screen which blink while the card is open.
static std::vector<Rect> marks;

// Window of the world map or of the dialogue while a tip is shown there, or -1.
static int map_win = -1;

static bool load_messages()
{
    if (!message_init(&guide_message_file)) {
        return false;
    }

    char path[COMPAT_MAX_PATH];
    snprintf(path, sizeof(path), "%s%s", msg_path, "modptbr.msg");
    if (!message_load(&guide_message_file, path)) {
        message_exit(&guide_message_file);
        return false;
    }

    return true;
}

static const char* find_message(int num)
{
    MessageListItem message;
    message.num = num;
    return message_search(&guide_message_file, &message) ? message.text : NULL;
}

// Copies one message, it is needed when messages are not loaded.
static const char* get_text(int num, char* dest, size_t size)
{
    if (!load_messages()) {
        return NULL;
    }

    const char* text = find_message(num);
    if (text != NULL) {
        snprintf(dest, size, "%s", text);
    }
    message_exit(&guide_message_file);
    return text != NULL ? dest : NULL;
}

const char* guide_button_text()
{
    static char text[40];
    return get_text(GUIDE_MESSAGE_TITLE, text, sizeof(text));
}

static bool has_ammo(Object* weapon)
{
    Inventory* inventory = &(obj_dude->data.inventory);
    for (int index = 0; index < inventory->length; index++) {
        if (item_w_can_reload(weapon, inventory->items[index].item)) {
            return true;
        }
    }
    return false;
}

static bool is_tip_needed(int tip)
{
    static bool was_in_combat = false;
    static unsigned int walk_time = 0;

    int hits = critter_get_hits(obj_dude);
    int max_hits = stat_level(obj_dude, STAT_MAXIMUM_HIT_POINTS);
    int points = obj_dude->data.critter.combat.ap;
    bool in_combat = isInCombat();

    Object* item = NULL;
    int hit_mode;
    bool aiming;

    switch (tip) {
    case GUIDE_TIP_WOUNDED:
        return in_combat && hits * 5 < max_hits * 2;
    case GUIDE_TIP_POISON:
        return critter_get_poison(obj_dude) > 0;
    case GUIDE_TIP_TURN:
        return in_combat;
    case GUIDE_TIP_NO_AMMO:
        return intface_get_current_item(&item) == 0
            && item != NULL
            && item_get_type(item) == ITEM_TYPE_WEAPON
            && item_w_max_ammo(item) > 0
            && item_w_curr_ammo(item) == 0
            && has_ammo(item);
    case GUIDE_TIP_NO_POINTS:
        return in_combat
            && intface_get_attack(&hit_mode, &aiming) == 0
            && item_w_mp_cost(obj_dude, hit_mode, aiming) > points;
    case GUIDE_TIP_LEVEL:
        return is_pc_flag(PC_FLAG_LEVEL_UP_AVAILABLE) && !in_combat;
    case GUIDE_TIP_REST:
        if (in_combat) {
            was_in_combat = true;
            return false;
        }
        return was_in_combat && hits * 5 < max_hits * 3 && critter_can_obj_dude_rest();
    case GUIDE_TIP_ITEMS:
        // Let player look around first.
        if (walk_time == 0) {
            walk_time = get_time();
        }
        return gModSettings.highlight && !in_combat && elapsed_time(walk_time) > 45000;
    case GUIDE_TIP_WEAPON:
        return !in_combat
            && intface_get_current_item(&item) == 0
            && item != NULL
            && item_get_type(item) == ITEM_TYPE_WEAPON;
    case GUIDE_TIP_LOCK:
        return !in_combat && (notes & GUIDE_NOTE_LOCKED) != 0;
    case GUIDE_TIP_SHAFT:
        return !in_combat && (notes & GUIDE_NOTE_SHAFT) != 0;
    case GUIDE_TIP_COMPANION:
        return !in_combat && getPartyMemberCount() > 1;
    case GUIDE_TIP_RADIATION:
        return !in_combat && critter_get_rads(obj_dude) >= 10;
    case GUIDE_TIP_CRIPPLED:
        return !in_combat && (obj_dude->data.critter.combat.results & (DAM_CRIP | DAM_BLIND)) != 0;
    case GUIDE_TIP_DARK:
        return !in_combat
            && inven_pid_quantity_carried(obj_dude, PROTO_ID_FLARE) > 0
            && obj_get_visible_light(obj_dude) < 65536 * 2 / 5;
    case GUIDE_TIP_HEAVY:
        return !in_combat && item_total_weight(obj_dude) * 10 > stat_level(obj_dude, STAT_CARRY_WEIGHT) * 9;
    case GUIDE_TIP_ASK:
        return !in_combat && walk_time != 0 && elapsed_time(walk_time) > 150000;
    }
    return false;
}

static bool has_stimpak()
{
    return inven_pid_quantity_carried(obj_dude, PROTO_ID_STIMPACK) > 0
        || inven_pid_quantity_carried(obj_dude, PROTO_ID_SUPER_STIMPACK) > 0;
}

// Parts of the panel this tip tells about.
static int get_tip_marks(int tip)
{
    switch (tip) {
    case GUIDE_TIP_WOUNDED:
        return has_stimpak() ? INTERFACE_MARK_INVENTORY : 0;
    case GUIDE_TIP_POISON:
        return inven_pid_quantity_carried(obj_dude, PROTO_ID_ANTIDOTE) > 0 ? INTERFACE_MARK_INVENTORY : 0;
    case GUIDE_TIP_TURN:
    case GUIDE_TIP_NO_POINTS:
        return INTERFACE_MARK_POINTS;
    case GUIDE_TIP_NO_AMMO:
    case GUIDE_TIP_WEAPON:
        return INTERFACE_MARK_ITEM;
    case GUIDE_TIP_LEVEL:
        return INTERFACE_MARK_CHARACTER;
    }
    return 0;
}

static int get_tip_title(int tip)
{
    if (tip >= GUIDE_TIP_LOCK) {
        return GUIDE_MESSAGE_LATER_TIPS + (tip - GUIDE_TIP_LOCK) * 2;
    }
    return tip < 10 ? GUIDE_MESSAGE_TIP + tip : GUIDE_MESSAGE_MORE_TIPS + tip - 10;
}

static int get_tip_message(int tip)
{
    if (tip >= GUIDE_TIP_LOCK) {
        if (tip == GUIDE_TIP_SHAFT && inven_pid_quantity_carried(obj_dude, PROTO_ID_ROPE) > 0) {
            return GUIDE_MESSAGE_SHAFT_ROPE;
        }
        return get_tip_title(tip) + 1;
    }

    switch (tip) {
    case GUIDE_TIP_WOUNDED:
        if (!has_stimpak()) {
            return GUIDE_MESSAGE_TIP_NO_STIMPAK;
        }
        break;
    case GUIDE_TIP_POISON:
        if (inven_pid_quantity_carried(obj_dude, PROTO_ID_ANTIDOTE) == 0) {
            return GUIDE_MESSAGE_TIP_NO_ANTIDOTE;
        }
        break;
    }
    return tip < 10 ? GUIDE_MESSAGE_TIP_TEXT + tip : GUIDE_MESSAGE_MORE_TIPS_TEXT + tip - 10;
}

// Frames are thin windows, so nothing can cover them.
static void draw_marks(bool on)
{
    static std::vector<int> windows;

    for (size_t index = 0; index < windows.size(); index++) {
        win_delete(windows[index]);
    }
    windows.clear();

    if (!on) {
        return;
    }

    for (size_t index = 0; index < marks.size(); index++) {
        int x = marks[index].ulx - 2;
        int y = marks[index].uly - 2;
        int width = marks[index].lrx - marks[index].ulx + 5;
        int height = marks[index].lry - marks[index].uly + 5;
        int sides[4][4] = {
            { x, y, width, 2 },
            { x, y + height - 2, width, 2 },
            { x, y + 2, 2, height - 4 },
            { x + width - 2, y + 2, 2, height - 4 },
        };
        for (int side = 0; side < 4; side++) {
            int win = win_add(sides[side][0], sides[side][1], sides[side][2], sides[side][3], colorTable[32747], WINDOW_MOVE_ON_TOP);
            if (win != -1) {
                windows.push_back(win);
                win_draw(win);
            }
        }
    }
}

// On the world map the card is above or below of things it tells about.
static void find_card_place(int width, int height, int* x, int* y)
{
    *x = GUIDE_CARD_X;
    *y = GUIDE_CARD_Y;

    Rect map;
    if (map_win == -1 || win_get_rect(map_win, &map) != 0) {
        return;
    }

    *x = map.ulx + 32;
    int places[2] = { map.uly + 30, map.uly + 455 - height };
    int covered[2] = { 0, 0 };
    for (int place = 0; place < 2; place++) {
        for (size_t index = 0; index < marks.size(); index++) {
            if (marks[index].lry + 4 >= places[place]
                && marks[index].uly - 4 < places[place] + height
                && marks[index].ulx - 4 < *x + width) {
                covered[place]++;
            }
        }
    }

    int place = covered[1] < covered[0] ? 1 : 0;
    *y = places[place];

    for (size_t index = marks.size(); index-- > 0;) {
        if (marks[index].lry + 4 >= *y
            && marks[index].uly - 4 < *y + height
            && marks[index].ulx - 4 < *x + width) {
            marks.erase(marks.begin() + index);
        }
    }
}

// Draws text of a card, `|` separates paragraphs. Steps ("1. ...") have numbers
// on the left. Without `dest` only measures.
//
// Returns height.
static int draw_card_text(unsigned char* dest, int pitch, const char* message, int width, int color)
{
    char text[512];
    snprintf(text, sizeof(text), "%s", message);

    int y = 0;
    char* paragraph = text;
    while (paragraph != NULL) {
        char* next = strchr(paragraph, '|');
        if (next != NULL) {
            *next++ = '\0';
        }

        int indent = 0;
        if (paragraph[0] >= '1' && paragraph[0] <= '9' && paragraph[1] == '.' && paragraph[2] == ' ') {
            indent = 13;
            paragraph[2] = '\0';
            if (dest != NULL) {
                text_to_buf(dest + pitch * y, paragraph, indent, pitch, color);
            }
            paragraph += 3;
        }

        short beginnings[WORD_WRAP_MAX_COUNT];
        short count;
        if (word_wrap(paragraph, width - indent, beginnings, &count) == 0) {
            for (int index = 0; index < count - 1; index++) {
                char* ending = paragraph + beginnings[index + 1];
                char ch = *ending;
                *ending = '\0';
                if (dest != NULL) {
                    text_to_buf(dest + pitch * y + indent, paragraph + beginnings[index], width - indent, pitch, color);
                }
                *ending = ch;
                y += text_height() + 1;
            }
        }
        y += 5;
        paragraph = next;
    }
    return y - 5;
}

// Makes the same card which describes skills in the character editor: paper in a
// metal frame, with a title, a text and a picture. Everything is from the game,
// it's cut from the window with perks.
//
// Returns window or -1.
static int open_card(int tip, const GuideCard* card)
{
    // skilldex.lst
    static const int pictures[GUIDE_TIP_COUNT] = {
        34, // firstaid.frm
        11, // poisoned.frm
        19, // actionpt.frm
        28, // gunsml.frm
        75, // bonusmve.frm
        9, // levelnxt.frm
        25, // healrate.frm
        112, // scroungr.frm
        3, // charisma.frm
        86, // sharpsht.frm
        113, // explorer.frm
        115, // pathfndr.frm
        117, // scout.frm
        42, // speech.frm
        43, // barter.frm
        37, // lockpick.frm
        113, // explorer.frm
        82, // presence.frm
        12, // radiated.frm
        35, // doctor.frm
        81, // nightviz.frm
        20, // carryamt.frm
        106, // speaker.frm
    };

    char title[64];
    char text[512];
    if (card != NULL) {
        snprintf(title, sizeof(title), "%s", card->title);
        snprintf(text, sizeof(text), "%s", card->text);
    } else if (get_text(get_tip_title(tip), title, sizeof(title)) == NULL
        || get_text(get_tip_message(tip), text, sizeof(text)) == NULL) {
        return -1;
    }

    CacheEntry* frame_handle;
    int frame_width;
    int frame_height;
    // perkwin.frm
    unsigned char* frame = art_lock(art_id(OBJ_TYPE_INTERFACE, 86, 0, 0, 0), &frame_handle, &frame_width, &frame_height);
    if (frame == NULL) {
        return -1;
    }

    int win = -1;
    CacheEntry* picture_handle;
    int picture_width;
    int picture_height;
    unsigned char* picture = art_lock(art_id(OBJ_TYPE_SKILLDEX, card != NULL ? card->picture : pictures[tip], 0, 0, 0), &picture_handle, &picture_width, &picture_height);
    if (picture != NULL
        && frame_width == GUIDE_CARD_FRAME_WIDTH
        && frame_height == GUIDE_CARD_FRAME_HEIGHT
        && GUIDE_CARD_PICTURE_X + picture_width <= frame_width
        && GUIDE_CARD_PICTURE_Y + picture_height <= frame_height) {
        // The paper of the picture continues the paper of the window.
        std::vector<unsigned char> source(frame, frame + frame_width * frame_height);
        buf_to_buf(picture, picture_width, picture_height, picture_width, source.data() + frame_width * GUIDE_CARD_PICTURE_Y + GUIDE_CARD_PICTURE_X, frame_width);

        // Empty place on the left side of the picture is used too.
        int free_width = picture_width;
        for (int row = 0; row < picture_height; row++) {
            for (int column = 0; column < free_width; column++) {
                if (HighRGB(picture[picture_width * row + column]) < 2) {
                    free_width = column;
                }
            }
        }

        int old_font = text_curr();
        text_font(102);
        int line_y = 25 + text_height() + 1;
        int text_y = line_y + 9;

        text_font(101);
        int text_width = 133 + std::max(free_width - 8, 0);
        int text_bottom = text_y + draw_card_text(NULL, 0, text, text_width, 0);

        // Without the list of perks and with less paper. Long texts need more of
        // it: the last rows go up and then down again, so there is no seam.
        std::vector<int> columns;
        std::vector<int> rows;
        for (int x = 0; x < frame_width; x++) {
            if (x < 4 || x >= 259) {
                columns.push_back(x);
            }
        }
        for (int y = 0; y < 184; y++) {
            if (y < 22 || y >= 58) {
                rows.push_back(y);
            }
        }
        int more = std::max(text_bottom + 40 - (int)rows.size() - (frame_height - 194), 0) / 2;
        for (int y = 183; y > 183 - more; y--) {
            rows.push_back(y);
        }
        for (int y = 184 - more; y < 184; y++) {
            rows.push_back(y);
        }
        for (int y = 194; y < frame_height; y++) {
            rows.push_back(y);
        }

        int width = (int)columns.size();
        int height = (int)rows.size();
        int card_x;
        int card_y;
        find_card_place(width, height, &card_x, &card_y);
        win = win_add(card_x, card_y, width, height, 256, WINDOW_MODAL | WINDOW_DONT_MOVE_TOP);
        if (win != -1) {
            unsigned char* buf = win_get_buf(win);
            for (int row = 0; row < height; row++) {
                // The picture is only in its own place.
                const unsigned char* data = row < 148 ? source.data() : frame;
                for (int column = 0; column < width; column++) {
                    buf[width * row + column] = data[frame_width * rows[row] + columns[column]];
                }
            }

            int color = colorTable[0];
            int text_x = GUIDE_CARD_TEXT_X;
            draw_card_text(buf + width * text_y + text_x, width, text, text_width, color);

            text_font(102);
            text_to_buf(buf + width * 25 + text_x, title, width - text_x - 20, width, color | FONT_ALIGN_LEFT);
            buf_fill(buf + width * line_y + text_x, 138, 2, width, color);
        }
        text_font(old_font);
    }

    if (picture != NULL) {
        art_ptr_unlock(picture_handle);
    }
    art_ptr_unlock(frame_handle);
    return win;
}

// Buttons fill the whole row, place for them has rivets on both sides.
static void draw_button_place(unsigned char* dest, int pitch, int width, int height, const unsigned char* src, int src_width)
{
    int side = std::min(src_width / 2, width / 2);
    int middle = src_width - side * 2 > 8 ? src_width - side * 2 : src_width / 2;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int src_x;
            if (x < side) {
                src_x = x;
            } else if (x >= width - side) {
                src_x = src_width - (width - x);
            } else {
                src_x = (src_width - middle) / 2 + (x - side) % middle;
            }
            dest[pitch * y + x] = src[src_width * y + src_x];
        }
    }
}

// Shows the card and waits, returns message of the chosen button.
static int show_card(int tip, const GuideCard* card = NULL)
{
    static const int graphic_ids[3] = {
        8, // lilredup.frm - little red button up
        9, // lilreddn.frm - little red button down
        209, // donebox.frm - place for a button
    };

    int button_messages[3];
    int buttons_count = 0;
    if (card != NULL) {
        if (card->more != -1) {
            button_messages[buttons_count++] = card->more;
        }
        button_messages[buttons_count++] = GUIDE_MESSAGE_BUTTON_CLOSE;
    } else {
        if (tip == GUIDE_TIP_NEW_PLAYER) {
            button_messages[buttons_count++] = GUIDE_MESSAGE_BUTTON_GUIDE;
        }
        button_messages[buttons_count++] = GUIDE_MESSAGE_BUTTON_CLOSE;
        button_messages[buttons_count++] = GUIDE_MESSAGE_BUTTON_NO_TIPS;
    }

    CacheEntry* handles[3];
    unsigned char* graphics[3];
    Size sizes[3];
    for (int index = 0; index < 3; index++) {
        graphics[index] = art_lock(art_id(OBJ_TYPE_INTERFACE, graphic_ids[index], 0, 0, 0), &(handles[index]), &(sizes[index].width), &(sizes[index].height));
        if (graphics[index] == NULL) {
            while (--index >= 0) {
                art_ptr_unlock(handles[index]);
            }
            return -1;
        }
    }

    if (map_win == -1) {
        Rect areas[INTERFACE_MARKS_COUNT];
        int areas_count = intface_get_mark_areas(card != NULL ? card->marks : get_tip_marks(tip), areas);
        marks.assign(areas, areas + areas_count);
    }

    int rc = -1;
    int win = open_card(tip, card);
    if (win != -1) {
        bool bk_was_enabled = false;
        bool mouse_3d_was_on = false;
        // These screens stop everything themselves.
        if (map_win == -1) {
            bk_was_enabled = map_disable_bk_processes();
            cycle_disable();
            mouse_3d_was_on = gmouse_3d_is_on();
            if (mouse_3d_was_on) {
                gmouse_3d_off();
            }
            gmouse_set_cursor(MOUSE_CURSOR_ARROW);
            ShadeScreen(false);
        }

        int width = win_width(win);
        int height = win_height(win);
        int place_height = std::min(sizes[2].height, GUIDE_CARD_BUTTON_HEIGHT);
        int place_width = (width - 11 - 3 * (buttons_count - 1)) / buttons_count;
        int y = height - place_height - 4;
        unsigned char* buf = win_get_buf(win);
        int old_font = text_curr();
        text_font(103);
        for (int index = 0; index < buttons_count; index++) {
            char label[32];
            if (get_text(button_messages[index], label, sizeof(label)) == NULL) {
                continue;
            }

            int x = 6 + (place_width + 3) * index;
            draw_button_place(buf + width * y + x, width, place_width, place_height, graphics[2], sizes[2].width);
            text_to_buf(buf + width * (y + 3) + x + 30, label, place_width - 32, width, colorTable[18979] | FONT_ALIGN_LEFT);

            int btn = win_register_button(win, x + 11, y + 4, sizes[0].width, sizes[0].height, -1, -1, -1, 500 + index, graphics[0], graphics[1], NULL, BUTTON_FLAG_TRANSPARENT);
            if (btn != -1) {
                win_button_set_label(btn, place_width - 16);
                win_register_button_sound_func(btn, gsound_red_butt_press, gsound_red_butt_release);
            }
        }
        text_font(old_font);
        win_draw(win);
        gsound_play_sfx_file("isdxxxx1");
        debug_printf("guide: tip %d\n", tip);

        // Keys which were pressed to skip a movie or to play do not close it.
        kb_clear();
        flush_input_buffer();
        unsigned int start_time = 0;
        bool is_marked = false;
        for (int frame = 0; rc == -1; frame++) {
            sharedFpsLimiter.mark();

            int key_code = get_input();
            // The first picture can take long.
            if (frame < 3) {
                start_time = get_time();
            }
            if (elapsed_time(start_time) >= 500) {
                if (key_code >= 500 && key_code < 500 + buttons_count) {
                    rc = button_messages[key_code - 500];
                } else if (key_code == KEY_RETURN) {
                    rc = button_messages[0];
                } else if (key_code == KEY_ESCAPE || key_code == KEY_SPACE) {
                    rc = GUIDE_MESSAGE_BUTTON_CLOSE;
                }
            }

            bool mark = rc == -1 && elapsed_time(start_time) % 1000 < 650;
            if (mark != is_marked) {
                is_marked = mark;
                draw_marks(is_marked);
            }

            if (key_code == KEY_F12) {
                dump_screen();
            }
            if (game_user_wants_to_quit != 0) {
                rc = GUIDE_MESSAGE_BUTTON_CLOSE;
            }
#ifdef FALLOUT_SELFTEST
            if (getenv("SELFTEST") != NULL && getenv("SELFTEST_CARD") == NULL && frame > 3) {
                rc = GUIDE_MESSAGE_BUTTON_CLOSE;
            }
#endif

            renderPresent();
            sharedFpsLimiter.throttle();
        }

        draw_marks(false);
        win_delete(win);
        if (map_win == -1) {
            tile_refresh_display();
            if (mouse_3d_was_on) {
                gmouse_3d_on();
            }
            cycle_enable();
            if (bk_was_enabled) {
                map_enable_bk_processes();
            }
        }
    }

    for (int index = 0; index < 3; index++) {
        art_ptr_unlock(handles[index]);
    }
    return rc;
}

static bool is_tip_new(int tip)
{
    return gModSettings.tips && (gModSettings.tipsSeen & (1 << tip)) == 0;
}

static void show_tip(int tip)
{
    int button = show_card(tip);

    gModSettings.tipsSeen |= 1 << tip;
    if (button == GUIDE_MESSAGE_BUTTON_NO_TIPS) {
        gModSettings.tips = false;
        char text[128];
        if (get_text(GUIDE_MESSAGE_TIPS_ARE_OFF, text, sizeof(text)) != NULL) {
            display_print(text);
        }
    }
    modSettingsSave();
    tip_time = get_time();

    if (button == GUIDE_MESSAGE_BUTTON_GUIDE) {
        guide_screen();
    }
}

void guide_note(int note)
{
    notes |= note;
}

bool guide_show_card(const char* title, const char* text, int picture, int more)
{
    GuideCard card = { title, text, picture, more, 0 };
    bool is_more = show_card(-1, &card) == more && more != -1;
    tip_time = get_time();
    return is_more;
}

// The same card as a tip, but only when it is asked for.
static bool repeat_tip(int tip, int picture, int more)
{
    char title[64];
    char text[512];
    if (get_text(get_tip_title(tip), title, sizeof(title)) == NULL
        || get_text(get_tip_message(tip), text, sizeof(text)) == NULL) {
        return more != -1;
    }

    GuideCard card = { title, text, picture, more, get_tip_marks(tip) };
    bool is_more = show_card(-1, &card) == more && more != -1;
    tip_time = get_time();
    return is_more;
}

bool guide_tell_urgent()
{
    if (isInCombat()) {
        if (is_tip_needed(GUIDE_TIP_WOUNDED)) {
            repeat_tip(GUIDE_TIP_WOUNDED, 34, -1);
        } else if (is_tip_needed(GUIDE_TIP_NO_AMMO)) {
            repeat_tip(GUIDE_TIP_NO_AMMO, 28, -1);
        } else if (is_tip_needed(GUIDE_TIP_NO_POINTS)) {
            repeat_tip(GUIDE_TIP_NO_POINTS, 75, -1);
        } else {
            repeat_tip(GUIDE_TIP_TURN, 19, -1);
        }
        return true;
    }

    if (is_tip_needed(GUIDE_TIP_POISON)) {
        return !repeat_tip(GUIDE_TIP_POISON, 11, GUIDE_MESSAGE_BUTTON_QUEST);
    }

    if (critter_get_hits(obj_dude) * 5 < stat_level(obj_dude, STAT_MAXIMUM_HIT_POINTS) * 2) {
        return !repeat_tip(GUIDE_TIP_REST, 25, GUIDE_MESSAGE_BUTTON_QUEST);
    }

    return false;
}

void guide_begin_map(int win)
{
    marks.clear();
    map_win = win;
}

void guide_end_map()
{
    map_win = -1;
}

void guide_tell_new_player()
{
    if (is_tip_new(GUIDE_TIP_NEW_PLAYER)) {
        show_tip(GUIDE_TIP_NEW_PLAYER);
    }
}

static bool show_map_tip(int tip, int win, const Rect* areas, int areas_count)
{
    if (!is_tip_new(tip) || game_user_wants_to_quit != 0) {
        return false;
    }

    Rect map;
    win_get_rect(win, &map);

    marks.assign(areas, areas + areas_count);
    for (size_t index = 0; index < marks.size(); index++) {
        rectOffset(&(marks[index]), map.ulx, map.uly);
    }

    map_win = win;
    show_tip(tip);
    map_win = -1;
    return true;
}

bool guide_tell_world_map(int win, const Rect* player, bool is_arrival)
{
    return show_map_tip(GUIDE_TIP_WORLD_MAP, win, player, 1)
        || (is_arrival && show_map_tip(GUIDE_TIP_ARRIVAL, win, player, 1));
}

bool guide_tell_questions(int win, const Rect* reply)
{
    return show_map_tip(GUIDE_TIP_QUESTIONS, win, reply, 1);
}

bool guide_tell_barter(int win, const Rect* tables, int tables_count)
{
    return show_map_tip(GUIDE_TIP_BARTER, win, tables, tables_count);
}

const char* guide_get_text(int num, char* dest, size_t size)
{
    return get_text(num, dest, size);
}

bool guide_tell_town_map(int win, const Rect* entrances, int entrances_count)
{
    return show_map_tip(GUIDE_TIP_TOWN_MAP, win, entrances, entrances_count);
}

void guide_check_tips()
{
    static unsigned int check_time = 0;

    if (!gModSettings.tips || elapsed_time(check_time) < 500) {
        return;
    }
    check_time = get_time();

    // Do not stop the player in the middle of something.
    if (!intface_is_enabled()
        || intface_is_hidden()
        || dialog_active()
        || critter_is_dead(obj_dude)
        || anim_busy(obj_dude)
        || mouse_get_buttons() != 0
        || game_user_wants_to_quit != 0) {
        return;
    }

    bool is_forced = false;
#ifdef FALLOUT_SELFTEST
    // Shows all of them for pictures.
    is_forced = getenv("SELFTEST_TIPS") != NULL;
#endif

    // What the player has just tried to do cannot wait.
    static const int notes_tips[] = { GUIDE_TIP_SHAFT, GUIDE_TIP_LOCK };
    for (int tip : notes_tips) {
        if (is_tip_new(tip) && is_tip_needed(tip)) {
            show_tip(tip);
            return;
        }
    }

    if (tip_time != 0 && elapsed_time(tip_time) < GUIDE_TIP_PAUSE && !is_forced) {
        return;
    }

    for (int tip = 0; tip < GUIDE_TIP_COUNT; tip++) {
        // These are told by their screens.
        if (tip >= GUIDE_TIP_WORLD_MAP && tip <= GUIDE_TIP_BARTER) {
            continue;
        }

        // Some of them count time, so always ask.
        bool is_needed = is_tip_needed(tip) || is_forced;
        if (is_needed && is_tip_new(tip)) {
            show_tip(tip);
            break;
        }
    }
}

#ifdef FALLOUT_SELFTEST
// Returns the message with the title of the tip if it is the time for it.
int guide_find_tip(int message)
{
    for (int tip = 0; tip < GUIDE_TIP_COUNT; tip++) {
        if (get_tip_title(tip) == message) {
            return is_tip_needed(tip) ? message : -1;
        }
    }
    return -1;
}
#endif

static void draw_text(unsigned char* buf, int x, int y, int width, const char* text, int color)
{
    text_to_buf(buf + GUIDE_WINDOW_WIDTH * y + x, text, width, GUIDE_WINDOW_WIDTH, color);
}

// Returns `y` of the next line.
static int draw_paragraph(unsigned char* buf, int x, int y, int width, int bottom, const char* message, int color)
{
    char text[512];
    snprintf(text, sizeof(text), "%s", message);

    short beginnings[WORD_WRAP_MAX_COUNT];
    short count;
    if (word_wrap(text, width, beginnings, &count) != 0) {
        return y;
    }

    for (int index = 0; index < count - 1; index++) {
        if (y + text_height() > bottom) {
            debug_printf("guide: no space for \"%s\"\n", text + beginnings[index]);
            break;
        }

        char* ending = text + beginnings[index + 1];
        char ch = *ending;
        *ending = '\0';
        draw_text(buf, x, y, width, text + beginnings[index], color);
        *ending = ch;
        y += text_height() + 1;
    }
    return y;
}

static void restore_background(unsigned char* buf, unsigned char* background, int x, int y, int width, int height)
{
    int offset = GUIDE_WINDOW_WIDTH * y + x;
    buf_to_buf(background + offset, width, height, GUIDE_WINDOW_WIDTH, buf + offset, GUIDE_WINDOW_WIDTH);
}

static void draw_page(int win, unsigned char* background, int page, int pages_count)
{
    int title_color = colorTable[29448]; // amber
    int text_color = colorTable[992]; // bright green
    int label_color = colorTable[576]; // green
    int focus_color = colorTable[32747]; // light yellow
    int focus_background = colorTable[256]; // very dark green
    int panel_color = background[GUIDE_WINDOW_WIDTH * GUIDE_PANEL_Y + GUIDE_PANEL_X + 8];

    unsigned char* buf = win_get_buf(win);
    text_font(101);

    restore_background(buf, background, GUIDE_PANEL_X, GUIDE_PANEL_Y, GUIDE_PANEL_WIDTH, GUIDE_PANEL_HEIGHT);
    int y = GUIDE_TEXT_Y;
    for (int index = 0; index < GUIDE_MESSAGES_PER_PAGE; index++) {
        const char* text = find_message(GUIDE_MESSAGE_TEXT + GUIDE_MESSAGES_PER_PAGE * page + index);
        if (text == NULL) {
            break;
        }

        bool is_title = *text == '*';
        if (is_title && index != 0) {
            y += 9;
        }
        y = draw_paragraph(buf, GUIDE_TEXT_X, y, GUIDE_TEXT_WIDTH, GUIDE_TEXT_BOTTOM, is_title ? text + 1 : text, is_title ? title_color : text_color);
        if (is_title) {
            y += 2;
        }
    }

    buf_fill(buf + GUIDE_WINDOW_WIDTH * GUIDE_LIST_Y + GUIDE_LIST_X, GUIDE_LIST_WIDTH, GUIDE_LIST_HEIGHT, GUIDE_WINDOW_WIDTH, panel_color);
    for (int index = 0; index < pages_count; index++) {
        int row_y = GUIDE_LIST_Y + 6 + GUIDE_ROW_HEIGHT * index;
        if (index == page) {
            buf_fill(buf + GUIDE_WINDOW_WIDTH * row_y + GUIDE_LIST_X + 6, GUIDE_LIST_WIDTH - 12, GUIDE_ROW_HEIGHT, GUIDE_WINDOW_WIDTH, focus_background);
        }
        draw_text(buf,
            GUIDE_LIST_X + 14,
            row_y + (GUIDE_ROW_HEIGHT - text_height()) / 2 + 1,
            GUIDE_LIST_WIDTH - 28,
            find_message(GUIDE_MESSAGE_SUBJECT + index),
            index == page ? focus_color : label_color);
    }

    win_draw(win);
}

static int get_page_at(int pages_count, int x, int y)
{
    int row = y - GUIDE_LIST_Y - 6;
    if (x < GUIDE_LIST_X || x >= GUIDE_LIST_X + GUIDE_LIST_WIDTH || row < 0 || row >= GUIDE_ROW_HEIGHT * pages_count) {
        return -1;
    }
    return row / GUIDE_ROW_HEIGHT;
}

void guide_screen()
{
    static const int graphic_ids[GUIDE_FRM_COUNT] = {
        237, // lsgame.frm - load/save game
        8, // lilredup.frm - little red button up
        9, // lilreddn.frm - little red button down
    };

    if (!load_messages()) {
        return;
    }

    int pages_count = 0;
    while (pages_count < GUIDE_MAX_PAGES && find_message(GUIDE_MESSAGE_SUBJECT + pages_count) != NULL) {
        pages_count++;
    }

    const char* title = find_message(GUIDE_MESSAGE_TITLE);
    const char* info = find_message(GUIDE_MESSAGE_INFO);
    const char* labels[2] = { find_message(101), find_message(GUIDE_MESSAGE_KEYS) };
    if (pages_count == 0 || title == NULL || info == NULL || labels[0] == NULL || labels[1] == NULL) {
        message_exit(&guide_message_file);
        return;
    }

    CacheEntry* handles[GUIDE_FRM_COUNT];
    unsigned char* graphics[GUIDE_FRM_COUNT];
    Size sizes[GUIDE_FRM_COUNT];
    for (int index = 0; index < GUIDE_FRM_COUNT; index++) {
        int fid = art_id(OBJ_TYPE_INTERFACE, graphic_ids[index], 0, 0, 0);
        graphics[index] = art_lock(fid, &(handles[index]), &(sizes[index].width), &(sizes[index].height));
        if (graphics[index] == NULL) {
            while (--index >= 0) {
                art_ptr_unlock(handles[index]);
            }
            message_exit(&guide_message_file);
            return;
        }
    }

    int window_x = (screenGetWidth() - GUIDE_WINDOW_WIDTH) / 2;
    int window_y = (screenGetHeight() - GUIDE_WINDOW_HEIGHT) / 2;
    int win = win_add(window_x, window_y, GUIDE_WINDOW_WIDTH, GUIDE_WINDOW_HEIGHT, 256, WINDOW_MODAL | WINDOW_DONT_MOVE_TOP);
    if (win == -1) {
        for (int index = 0; index < GUIDE_FRM_COUNT; index++) {
            art_ptr_unlock(handles[index]);
        }
        message_exit(&guide_message_file);
        return;
    }

    win_set_fixed_screen(win, GUIDE_WINDOW_HEIGHT);

    int old_font = text_curr();
    bool cursor_was_hidden = mouse_hidden();
    if (cursor_was_hidden) {
        mouse_show();
    }
    gmouse_set_cursor(MOUSE_CURSOR_ARROW);

    unsigned char* buf = win_get_buf(win);
    unsigned char* background = graphics[GUIDE_FRM_BACKGROUND];
    buf_to_buf(background, GUIDE_WINDOW_WIDTH, GUIDE_WINDOW_HEIGHT, GUIDE_WINDOW_WIDTH, buf, GUIDE_WINDOW_WIDTH);

    text_font(103);
    draw_text(buf, GUIDE_PANEL_X, 27, GUIDE_PANEL_WIDTH, title, colorTable[18979]);
    for (int index = 0; index < 2; index++) {
        int x = index == 0 ? 391 : 495;
        draw_text(buf, x + 20, 348, 75, labels[index], colorTable[18979]);

        // Done, all keys.
        int btn = win_register_button(win,
            x,
            349,
            sizes[GUIDE_FRM_BUTTON_DOWN].width,
            sizes[GUIDE_FRM_BUTTON_DOWN].height,
            -1,
            -1,
            -1,
            500 + index,
            graphics[GUIDE_FRM_BUTTON_UP],
            graphics[GUIDE_FRM_BUTTON_DOWN],
            NULL,
            BUTTON_FLAG_TRANSPARENT);
        if (btn != -1) {
            win_button_set_label(btn, 82);
            win_register_button_sound_func(btn, gsound_red_butt_press, gsound_red_butt_release);
        }
    }

    text_font(101);
    draw_paragraph(buf, GUIDE_INFO_X, GUIDE_INFO_Y, GUIDE_INFO_WIDTH, GUIDE_INFO_Y + 60, info, colorTable[992]);

    static int page = 0;
    page = std::min(page, pages_count - 1);
    draw_page(win, background, page, pages_count);

    bool done = false;
    while (!done && game_user_wants_to_quit == 0) {
        sharedFpsLimiter.mark();

        int key_code = get_input();
        convertMouseWheelToArrowKey(&key_code);

        int new_page = page;
        if ((mouse_get_buttons() & (MOUSE_EVENT_LEFT_BUTTON_DOWN | MOUSE_EVENT_LEFT_BUTTON_REPEAT)) == MOUSE_EVENT_LEFT_BUTTON_DOWN) {
            int mouse_x;
            int mouse_y;
            mouse_get_position(&mouse_x, &mouse_y);
            int page_at = get_page_at(pages_count, mouse_x - window_x, mouse_y - window_y);
            if (page_at != -1) {
                new_page = page_at;
            }
        }

        switch (key_code) {
        case 500:
        case KEY_ESCAPE:
        case KEY_RETURN:
            done = true;
            break;
        case 501:
        case KEY_F1:
            game_help();
            gmouse_set_cursor(MOUSE_CURSOR_ARROW);
            break;
        case KEY_ARROW_UP:
        case KEY_ARROW_LEFT:
            new_page = (page + pages_count - 1) % pages_count;
            break;
        case KEY_ARROW_DOWN:
        case KEY_ARROW_RIGHT:
            new_page = (page + 1) % pages_count;
            break;
        case KEY_F12:
            dump_screen();
            break;
        }

        if (new_page != page) {
            page = new_page;
            gsound_play_sfx_file("ib1p1xx1");
            draw_page(win, background, page, pages_count);
        }

        renderPresent();
        sharedFpsLimiter.throttle();
    }

    win_delete(win);
    text_font(old_font);
    if (cursor_was_hidden) {
        mouse_hide();
    }

    for (int index = 0; index < GUIDE_FRM_COUNT; index++) {
        art_ptr_unlock(handles[index]);
    }
    message_exit(&guide_message_file);
}

} // namespace fallout
