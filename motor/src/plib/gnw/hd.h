#ifndef FALLOUT_PLIB_GNW_HD_H_
#define FALLOUT_PLIB_GNW_HD_H_

#include <SDL.h>

namespace fallout {

// PT-BR: enlarges the picture 3 times with a small neural network which runs on
// the video card. The network was trained on movies, screens and maps of this
// game to repeat what Real-ESRGAN does with them, but it's about 40 times
// smaller. Weights are in `hd_weights.h`.
//
// It needs OpenGL 3.0. Nothing of this is used when the video card gives wrong
// result or is too slow, see `hdInit`.

#define HD_SCALE 3

// Compiles shaders, compares the result with the same calculations made by the
// processor and measures the speed.
void hdInit(SDL_Renderer* renderer);
void hdExit();

// Time needed to enlarge the picture of this size, in milliseconds. Very large
// number when it's not available.
double hdGetCost(int width, int height);

// Enlarges the picture. Only the parts which are different from the previous
// call are calculated. Returned texture belongs to this module, `NULL` on
// failure.
//
// When `mask` is true alpha of the result is not zero only around pixels with
// non-zero alpha.
SDL_Texture* hdEnlarge(const Uint32* pixels, int pitch, int width, int height, bool mask);

} // namespace fallout

#endif /* FALLOUT_PLIB_GNW_HD_H_ */
