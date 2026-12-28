#ifndef FALLOUT_PLIB_GNW_SMOOTH_H_
#define FALLOUT_PLIB_GNW_SMOOTH_H_

namespace fallout {

// PT-BR: enlarges a small 32-bit picture (movie frame) two times without
// visible pixels. Pitches are in pixels.
void smoothEnlarge(const unsigned int* src, int srcPitch, int width, int height, unsigned int* dest, int destPitch);

} // namespace fallout

#endif /* FALLOUT_PLIB_GNW_SMOOTH_H_ */
