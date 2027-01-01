#ifndef FALLOUT_GAME_HINTS_H_
#define FALLOUT_GAME_HINTS_H_

namespace fallout {

// PT-BR: answers "what now?" from the place, quests and things of the player. A
// clue comes first, the solution is one more click away.
void hints_ask();

// Same on the world map, only about the main quest.
void hints_ask_on_map(int win);

#ifdef FALLOUT_SELFTEST
// For checking all of them.
int hints_count();
int hints_message(int index);
int hints_find_local();
int hints_find_main();
#endif

} // namespace fallout

#endif /* FALLOUT_GAME_HINTS_H_ */
