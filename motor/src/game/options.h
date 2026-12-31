#ifndef FALLOUT_GAME_OPTIONS_H_
#define FALLOUT_GAME_OPTIONS_H_

#include "plib/db/db.h"

namespace fallout {

int do_options();
int do_prefscreen();
void show_preferences(bool load_texts);
int PauseWindow(bool is_world_map);
// Makes the map grey while the game is paused.
void ShadeScreen(bool is_world_map);
int init_options_menu();
int save_options(DB_FILE* stream);
int load_options(DB_FILE* stream);
void IncGamma();
void DecGamma();

} // namespace fallout

#endif /* FALLOUT_GAME_OPTIONS_H_ */
