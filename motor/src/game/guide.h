#ifndef FALLOUT_GAME_GUIDE_H_
#define FALLOUT_GAME_GUIDE_H_

#include <stddef.h>

#include "plib/gnw/rect.h"

namespace fallout {

// PT-BR: short guide for new players, texts are in `modptbr.msg`.
void guide_screen();

// Text for buttons which open the guide, `NULL` when there is no translation
// for the current language.
const char* guide_button_text();

// Asks if the guide is needed, only the first time.
void guide_tell_new_player();

// Shows a card with a tip when player gets in some situation for the first time.
// The game waits until it's closed.
void guide_check_tips();

// The same for the world map. `win` is its window, `player` is the triangle in
// it. A click on this triangle enters the place, nothing in the game tells it.
// Returns true when something was shown.
bool guide_tell_world_map(int win, const Rect* player, bool is_arrival);

// The same for the picture of a town with its entrances.
bool guide_tell_town_map(int win, const Rect* entrances, int entrances_count);

// The same for the window with questions, `reply` is the place of answers.
bool guide_tell_questions(int win, const Rect* reply);

// Called after the barter window is drawn, `tables` are places where things are
// dragged to.
bool guide_tell_barter(int win, const Rect* tables, int tables_count);

#define GUIDE_MESSAGE_OFFER_NOTHING 664
#define GUIDE_MESSAGE_OFFER_EMPTY 665

// Copies a text from `modptbr.msg`, returns NULL if there is no such text.
const char* guide_get_text(int num, char* dest, size_t size);

} // namespace fallout

#endif /* FALLOUT_GAME_GUIDE_H_ */
