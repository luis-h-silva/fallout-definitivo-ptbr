#include "fps_limiter.h"

#include <SDL.h>

namespace fallout {

FpsLimiter::FpsLimiter(unsigned int fps)
    : _fps(fps)
    , _ticks(0)
{
}

void FpsLimiter::mark()
{
    _ticks = SDL_GetTicks();
}

void FpsLimiter::throttle() const
{
#ifdef FALLOUT_SELFTEST
    return;
#endif
    // PT-BR: the clock must be read once. Reading it twice could underflow the
    // unsigned subtraction and freeze the game in a ~49 day delay.
    unsigned int frame = 1000 / _fps;
    unsigned int elapsed = SDL_GetTicks() - _ticks;
    if (elapsed < frame) {
        SDL_Delay(frame - elapsed);
    }
}

} // namespace fallout
