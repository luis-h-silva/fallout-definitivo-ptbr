#ifndef FALLOUT_SELFTEST_H_
#define FALLOUT_SELFTEST_H_

#include <SDL.h>

// Automated soak test, compiled only with -DFALLOUT_SELFTEST.

#include "plib/gnw/textmap.h"

namespace fallout {

#ifdef FALLOUT_SELFTEST
unsigned int selftest_ticks();
int selftest_input(int keyCode);
bool selftest_quick_load();
void selftest_window(bool isOpening, const char* name);
void selftest_picture(const char* name);
bool selftest_quick_move();
bool selftest_shake_mouse();
int selftest_main();
void selftest_scene(const char* npc);
void selftest_message(int list, int num, bool found);
// Reports attacks which are not possible.
struct Object;
void selftest_attack(Object* attacker, Object* defender);
void selftest_turn(Object* critter);

// Called for every frame, see `SELFTEST_SCREENS`.
void selftest_frame(SDL_Renderer* renderer);

// SELFTEST_LETTERS=1 - paints original letters with a color which nothing else
// has, so any of them left on the screen with HD texts is noticed.
bool selftest_letters();
// Pictures and tables should not have this color.
void selftest_free_color(unsigned char* data, size_t size);
// Changes pixels which are different from `before`.
void selftest_mark_letters(unsigned char* buf, int pitch, int width, int height, const unsigned char* before);
// Reports texts which are cut, drawn over other texts or outside of the window.
// Called before the text is drawn, `width` is without the limit.
void selftest_text(const unsigned char* buf, int pitch, const char* string, int length, int width, int height, const TextMapLayout& layout);
// Reports letters on the screen.
void selftest_check_letters(const unsigned char* screen, int pitch, const SDL_Rect& area, const SDL_Color* colors);
#else
static inline unsigned int selftest_ticks()
{
    return SDL_GetTicks();
}
#endif

} // namespace fallout

#endif /* FALLOUT_SELFTEST_H_ */
