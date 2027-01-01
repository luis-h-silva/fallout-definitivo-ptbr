#ifndef FALLOUT_GAME_SCRFIX_H_
#define FALLOUT_GAME_SCRFIX_H_

namespace fallout {

// Memory to leave after the script for the instructions added by `script_fix`.
#define SCRIPT_FIX_ROOM 1024

// Corrects known mistakes of the original game scripts, in memory, right after
// the script file has been read. `data` must have `SCRIPT_FIX_ROOM` bytes more
// than `size`.
void script_fix(const char* path, unsigned char* data, int size);

} // namespace fallout

#endif /* FALLOUT_GAME_SCRFIX_H_ */
