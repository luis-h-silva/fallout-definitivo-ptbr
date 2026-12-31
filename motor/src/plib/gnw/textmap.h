#ifndef FALLOUT_PLIB_GNW_TEXTMAP_H_
#define FALLOUT_PLIB_GNW_TEXTMAP_H_

#include <stddef.h>

#include <memory>
#include <string>
#include <utility>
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
    // Position and width of every letter, relative to the word. Only for texts
    // which are being typed, otherwise empty.
    std::vector<std::pair<int, int>> letters;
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

// Visible part of a word, relative to the word. Everything outside of it is
// covered with something else.
struct TextMapPart {
    int left;
    int top;
    int right;
    int bottom;
};

// The part is not limited from this side.
#define TEXT_MAP_OPEN 10000

struct TextMapVisibleWord {
    std::shared_ptr<const TextMapLayout> layout;
    // Index of the word, -1 for the line under the text.
    int word;
    // Position on the screen.
    int x;
    int y;
    int width;
    int height;
    // Empty when the whole word is visible.
    std::vector<TextMapPart> parts;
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

// Should be called when these bytes are used for something else: texts of the
// old picture would be copied together with the new one.
void textMapForget(const void* data, size_t size);

// Should be called after the outline is drawn around everything in the buffer.
void textMapOutline(const unsigned char* buf, int width, int height, int pitch);

// Tells that `dest` is a copy of the picture `src` with other colors, `colors`
// has the new one of every color.
void textMapRecolor(const unsigned char* src, int pitch, int width, int height, const unsigned char* dest, const unsigned char* colors);

// The largest number of texts on one place. More than a few of them means that
// something draws new texts without telling that the old ones are gone: call
// `textMapErase` before the buffer is cleaned.
int textMapGetPile();

// Finds an old text which is still visible where words of a new one are going to
// be drawn, for tests.
std::string textMapFindOverlap(const unsigned char* buf, int pitch, const TextMapLayout& layout);

// The number of texts in `size` bytes.
int textMapGetCount(const unsigned char* buf, size_t size);

// While a text is being typed every letter stays on its own place. Other texts
// are stretched to the width of the old one, so all letters move a bit when a
// new one is added.
void textMapSetTyping(bool isTyping);
bool textMapIsTyping();

// Texts which are drawn now stay in the memory for the whole game and are copied
// to the screen from time to time. Others are forgotten when there are too many
// of them.
void textMapSetPermanent(bool isPermanent);

// The mouse cursor is drawn over everything together with a copy of what is
// around it. Nothing is changed there, so texts stay as they are.
void textMapPause(bool isPaused);

// Finds texts which are visible on the screen.
void textMapCollect(const unsigned char* screen, int pitch, int width, int height, std::vector<TextMapVisibleWord>& words, std::vector<TextMapPixel>& pixels);

#ifdef FALLOUT_SELFTEST
void textMapDump(const unsigned char* screen, int pitch, int width, int height, int left, int top, int right, int bottom);
#endif

} // namespace fallout

#endif /* FALLOUT_PLIB_GNW_TEXTMAP_H_ */
