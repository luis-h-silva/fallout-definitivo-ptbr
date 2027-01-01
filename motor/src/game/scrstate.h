#ifndef FALLOUT_GAME_SCRSTATE_H_
#define FALLOUT_GAME_SCRSTATE_H_

#include <string>
#include <vector>

#include "plib/db/db.h"

namespace fallout {

int script_state_save(DB_FILE* stream);
void script_state_prepare(DB_FILE* stream);
bool script_state_is_resuming();
bool script_state_has(int sid, int scriptIndex);
void script_state_resume();
void script_state_cancel();
void script_state_describe(std::vector<std::string>& lines);

} // namespace fallout

#endif /* FALLOUT_GAME_SCRSTATE_H_ */
