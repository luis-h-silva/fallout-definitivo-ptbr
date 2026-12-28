#ifndef FALLOUT_GAME_MODOPT_H_
#define FALLOUT_GAME_MODOPT_H_

namespace fallout {

// PT-BR: screen with all settings of this version of the game.
void mod_options_screen(bool from_main_menu);
void mod_options_audio_warning();

// Text for buttons which open the screen, `NULL` when there is no translation
// for the current language.
const char* mod_options_button_text(bool from_main_menu);

} // namespace fallout

#endif /* FALLOUT_GAME_MODOPT_H_ */
