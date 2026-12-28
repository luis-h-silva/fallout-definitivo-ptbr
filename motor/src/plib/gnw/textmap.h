#ifndef FALLOUT_PLIB_GNW_TEXTMAP_H_
#define FALLOUT_PLIB_GNW_TEXTMAP_H_

#include <stddef.h>

#include <memory>
#include <string>
#include <vector>

namespace fallout {

// PT-BR: remembers which pixels of 8-bit pictures are texts. The game draws
// texts into windows, buttons and temporary buffers, then copies them several
// times until they get to the screen. This module follows these copies, so the
// texts can be erased from the final picture and drawn again with real letters
// at the resolution of the monitor.
//
// Nothing breaks when some copy is not noticed: every text is compared with
// the screen, and what does not match is simply left as it is.

// What to do with the text which becomes smaller.
enum TextMapAlign {
    // Every word stays exactly at its place, there can be columns.
    TEXT_MAP_ALIGN_NONE,
    TEXT_MAP_ALIGN_CENTER,
    TEXT_MAP_ALIGN_LEFT,
    TEXT_MAP_ALIGN_RIGHT,
};

struct TextMapWord {
    std::string text;
    // Position inside of the text.
    int left;
    int width;
};

struct TextMapLayout {
    // Number of the font as in `text_font`.
    int font;
    // See `TextMapAlign`.
    int align = 0;
    // Position of the whole line.
    int left = 0;
    int length = 0;
    // Index in the palette.
    int color;
    // Has a dark outline.
    bool outline;
    // Rows with a capital letter.
    int top;
    int bottom;
    // Length of the line under the text, 0 if there is no line.
    int underline;
    std::vector<TextMapWord> words;
};

// Part of a row which is covered with something else.
struct TextMapHole {
    int left;
    int right;
};

struct TextMapVisibleWord {
    std::shared_ptr<const TextMapLayout> layout;
    // Index of the word, -1 for the line under the text.
    int word;
    // Position on the screen.
    int x;
    int y;
    int width;
    int height;
    // One for each row, empty when the whole word is visible.
    std::vector<TextMapHole> holes;
};

// Pixel of a text and what is under it.
struct TextMapPixel {
    int offset;
    unsigned char color;
};

// Should be called before and after the text is drawn. The size includes
// everything what can be changed.
void textMapBegin(unsigned char* buf, int pitch, int width, int height);
void textMapEnd(const TextMapLayout& layout);

// Adds a label which is a part of the picture. `after` are its pixels, `before`
// are the same pixels without the label.
void textMapAdd(const unsigned char* buf, int pitch, int width, int height, const std::shared_ptr<TextMapLayout>& layout, const std::shared_ptr<std::vector<unsigned char>>& after, const std::shared_ptr<std::vector<unsigned char>>& before);

// Should be called before pixels are copied. Color 0 is not copied when
// `transparent` is true.
void textMapCopy(const unsigned char* src, int srcPitch, int width, int height, const unsigned char* dest, int destPitch, bool transparent);

// Should be called when everything in the area is erased.
void textMapErase(const unsigned char* buf, int width, int height, int pitch);

// Should be called after the outline is drawn around everything in the buffer.
void textMapOutline(const unsigned char* buf, int width, int height, int pitch);

// Finds texts which are visible on the screen.
void textMapCollect(const unsigned char* screen, int pitch, int width, int height, std::vector<TextMapVisibleWord>& words, std::vector<TextMapPixel>& pixels);

} // namespace fallout

#endif /* FALLOUT_PLIB_GNW_TEXTMAP_H_ */
