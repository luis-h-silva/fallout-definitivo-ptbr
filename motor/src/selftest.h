#ifndef FALLOUT_SELFTEST_H_
#define FALLOUT_SELFTEST_H_

#include <SDL.h>

// Automated soak test, compiled only with -DFALLOUT_SELFTEST.

namespace fallout {

#ifdef FALLOUT_SELFTEST
unsigned int selftest_ticks();
int selftest_input(int keyCode);
bool selftest_shake_mouse();
int selftest_main();
void selftest_scene(const char* npc);
void selftest_message(int list, int num, bool found);
#else
static inline unsigned int selftest_ticks()
{
    return SDL_GetTicks();
}
#endif

} // namespace fallout

#endif /* FALLOUT_SELFTEST_H_ */
