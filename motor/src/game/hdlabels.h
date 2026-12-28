#ifndef FALLOUT_GAME_HDLABELS_H_
#define FALLOUT_GAME_HDLABELS_H_

namespace fallout {

// PT-BR: many labels are parts of interface pictures. This tells the text map
// where they are (see `plib/gnw/textmap.h`), so they are drawn in high
// resolution like all other texts.

// Interface panel which is wider than the original one.
#define HD_LABELS_WIDE_INTERFACE 1000

// `id` is the index of the picture in the list of interface pictures. Labels
// are found only when the picture is exactly the one from this mod.
void hdLabelsRegister(int id, unsigned char* data, int width, int height);

} // namespace fallout

#endif /* FALLOUT_GAME_HDLABELS_H_ */
