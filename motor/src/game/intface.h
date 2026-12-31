#ifndef FALLOUT_GAME_INTFACE_H_
#define FALLOUT_GAME_INTFACE_H_

#include "game/object_types.h"
#include "plib/db/db.h"

#include "plib/gnw/rect.h"

namespace fallout {

#define INTERFACE_BAR_WIDTH 640
#define INTERFACE_BAR_HEIGHT 100

typedef enum Hand {
    // Item1 (Punch)
    HAND_LEFT,
    // Item2 (Kick)
    HAND_RIGHT,
    HAND_COUNT,
} Hand;

typedef enum InterfaceItemAction {
    INTERFACE_ITEM_ACTION_DEFAULT = -1,
    INTERFACE_ITEM_ACTION_USE,
    INTERFACE_ITEM_ACTION_PRIMARY,
    INTERFACE_ITEM_ACTION_PRIMARY_AIMING,
    INTERFACE_ITEM_ACTION_SECONDARY,
    INTERFACE_ITEM_ACTION_SECONDARY_AIMING,
    INTERFACE_ITEM_ACTION_RELOAD,
    INTERFACE_ITEM_ACTION_COUNT,
} InterfaceItemAction;

extern int interfaceWindow;
extern int bar_window;
extern int gInterfaceBarWidth;
extern int gInterfaceBarContentOffset;
extern int gInterfaceSidePanelsImageId;
extern bool gInterfaceSidePanelsExtendFromScreenEdge;

int intface_init();
void intface_reset();
void intface_exit();
int intface_load(DB_FILE* stream);
int intface_save(DB_FILE* stream);
void intface_hide();
void intface_show();
int intface_is_hidden();
void intface_enable();
void intface_disable();
bool intface_is_enabled();
void intface_redraw();
void intface_update_hit_points(bool animate);
void intface_update_ac(bool animate);
void intface_update_move_points(int actionPoints, int bonusMove);
int intface_get_attack(int* hitMode, bool* aiming);
int intface_update_items(bool animated);
int intface_toggle_items(bool animated);
// PT-BR: gives the character the weapon which is selected in the interface.
// Returns `true` if there was another one, or nothing.
bool intface_fix_hand();
int intface_toggle_item_state();
void intface_use_item();
int intface_is_item_right_hand();
int intface_get_current_item(Object** itemPtr);

// Parts of the panel, see `intface_get_mark_areas`.
#define INTERFACE_MARKS_COUNT 4
#define INTERFACE_MARK_INVENTORY 0x01
#define INTERFACE_MARK_POINTS 0x02
#define INTERFACE_MARK_ITEM 0x04
#define INTERFACE_MARK_CHARACTER 0x08

// Finds where these parts are on the screen, returns their number.
int intface_get_mark_areas(int parts, Rect* areas);

// The number of HD texts on the item button, there are three at most: the name
// of the attack, `PA` and its cost.
int intface_get_texts_count();
int intface_update_ammo_lights();
void intface_end_window_open(bool animated);
void intface_end_window_close(bool animated);
void intface_end_buttons_enable();
void intface_end_buttons_disable();
int refresh_box_bar_win();
bool enable_box_bar_win();
bool disable_box_bar_win();

} // namespace fallout

#endif /* FALLOUT_GAME_INTFACE_H_ */
