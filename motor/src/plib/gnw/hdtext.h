#ifndef FALLOUT_PLIB_GNW_HDTEXT_H_
#define FALLOUT_PLIB_GNW_HDTEXT_H_

#include <string>

#include <SDL.h>

#include "plib/gnw/textmap.h"

namespace fallout {

// PT-BR: subtitles over movies are drawn with a usual font (Barlow) in the
// resolution of the monitor.
//
// Draws the text (windows-1252) at the bottom of `area`, white with dark
// outline. It's wrapped in lines of about the same length.
void hdTextDraw(SDL_Renderer* renderer, const char* text, const SDL_Rect* area, int outputWidth, int outputHeight);

// PT-BR: texts of the game are drawn again with similar fonts, see `textmap.h`.
//
// Draws one word with the font which looks like `font`. `left` and `right` are
// its exact edges, `capHeight` is the height of a capital letter.
bool hdTextHasFont(int font);
// Height of letters relative to letters of the game.
float hdTextGetScale(int font);
void hdTextDrawWord(SDL_Renderer* renderer, int font, const std::string& text, int left, int right, int baseline, int capHeight, bool outline, const SDL_Color* color, int alpha = 255, const TextMapWord* source = NULL, int align = TEXT_MAP_ALIGN_NONE);

// Usual width of the text, together with spaces.
int hdTextGetWidth(int font, const std::string& text, int capHeight);

void hdTextExit();

} // namespace fallout

#endif /* FALLOUT_PLIB_GNW_HDTEXT_H_ */
