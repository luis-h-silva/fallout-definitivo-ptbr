#ifndef FALLOUT_GAME_GUIDE_H_
#define FALLOUT_GAME_GUIDE_H_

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

} // namespace fallout

#endif /* FALLOUT_GAME_GUIDE_H_ */
