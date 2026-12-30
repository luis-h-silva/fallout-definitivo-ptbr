#include "plib/gnw/hdtext.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "plib/gnw/hdtext_font.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace fallout {

static bool gHdTextFontIsLoaded = false;
static stbtt_fontinfo gHdTextFont;

static SDL_Texture* gHdTextTexture = NULL;
static std::string gHdTextValue;
static int gHdTextSize = 0;
static int gHdTextMaxWidth = 0;
static int gHdTextWidth = 0;
static int gHdTextHeight = 0;

// Texts of the game.
struct HdWordFont {
    const unsigned char* data;
    // Small letters look like capitals.
    bool isUpper;
    // Usual horizontal stretch, letters of the game are wider.
    float stretch;
    // Old letters fill the whole line. With the same height sharp ones look too
    // large and touch each other.
    float scale;
    bool isLoaded;
    stbtt_fontinfo info;
    // Height of a capital letter.
    int capHeight;
};

static HdWordFont gHdWordFonts[] = {
    // Fonts of the game, 100-104.
    { kHdWideFont, false, 1.25f, 1.0f },
    { kHdUiFont, false, 1.12f, 0.9f },
    { kHdLabelFont, false, 1.0f, 0.75f },
    { kHdLabelFont, true, 1.0f, 0.7f },
    { kHdLabelFont, true, 1.0f, 0.72f },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    // Labels which are parts of pictures, 110-112.
    { kHdLabelFont, false, 1.1f, 0.8f },
    { kHdCondensedFont, false, 1.1f, 0.8f },
    { kHdTextFont, false, 1.0f, 0.8f },
    // Numbers, 113-114.
    { kHdCondensedFont, false, 1.1f, 1.0f },
    { kHdTextFont, false, 1.0f, 1.0f },
    // Small labels, 115-117.
    { kHdCondensedFont, false, 1.1f, 0.95f },
    { kHdTextFont, false, 1.0f, 0.95f },
    { kHdWideFont, false, 1.25f, 1.0f },
    // Large labels, 118-119.
    { kHdCondensedFont, false, 1.1f, 0.62f },
    { kHdTextFont, false, 1.0f, 0.62f },
    // Attributes in the character editor, 120.
    { kHdCondensedFont, false, 1.1f, 0.72f },
    // Help screen, 121, see `HD_HELP_FONT`.
    { kHdCondensedFont, false, 1.0f, 0.96f },
};

#define HD_HELP_FONT 21

// Picture of a word.
struct HdWord {
    SDL_Texture* texture;
    int width;
    int height;
    // Position of the beginning of the first letter.
    int left;
    int baseline;
};

#define HD_WORDS_MAX 3000

static std::map<std::string, HdWord> gHdWords;

static int decodeCharacter(unsigned char ch)
{
    // Part of windows-1252 which is different from Unicode.
    static const unsigned short table[32] = {
        0x20AC, 0x0020, 0x201A, 0x0020, 0x201E, 0x2026, 0x2020, 0x2021,
        0x0020, 0x0020, 0x0020, 0x0020, 0x0152, 0x0020, 0x0020, 0x0020,
        0x0020, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x0020, 0x2122, 0x0020, 0x0020, 0x0153, 0x0020, 0x0020, 0x0020
    };
    return ch >= 0x80 && ch < 0xA0 ? table[ch - 0x80] : ch;
}

static float measureText(const std::string& text, float scale)
{
    int width = 0;
    for (size_t index = 0; index < text.size(); index++) {
        int advance;
        int bearing;
        stbtt_GetCodepointHMetrics(&gHdTextFont, decodeCharacter(text[index]), &advance, &bearing);
        width += advance;
    }
    return width * scale;
}

static std::vector<std::string> wrapText(const std::string& text, float scale, float maxWidth)
{
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find(' ', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        if (end > start) {
            std::string word = text.substr(start, end - start);
            std::string longer = line.empty() ? word : line + " " + word;
            if (!line.empty() && measureText(longer, scale) > maxWidth) {
                lines.push_back(line);
                line = word;
            } else {
                line = longer;
            }
        }
        start = end + 1;
    }
    if (!line.empty()) {
        lines.push_back(line);
    }
    return lines;
}

static bool renderText(SDL_Renderer* renderer, const std::string& text, int size, int maxWidth)
{
    if (!gHdTextFontIsLoaded) {
        if (!stbtt_InitFont(&gHdTextFont, kHdTextFont, stbtt_GetFontOffsetForIndex(kHdTextFont, 0))) {
            return false;
        }
        gHdTextFontIsLoaded = true;
    }

    float scale = stbtt_ScaleForPixelHeight(&gHdTextFont, (float)size);
    int ascent;
    int descent;
    int gap;
    stbtt_GetFontVMetrics(&gHdTextFont, &ascent, &descent, &gap);

    std::vector<std::string> lines = wrapText(text, scale, (float)maxWidth);
    if (lines.empty()) {
        return false;
    }

    // Make lines about the same length, so there is no single word at the end.
    if (lines.size() > 1) {
        for (int width = maxWidth - size; width > maxWidth / 4; width -= size / 2) {
            std::vector<std::string> shorter = wrapText(text, scale, (float)width);
            if (shorter.size() != lines.size()) {
                break;
            }
            lines = shorter;
        }
    }

    float widest = 0.0f;
    for (size_t index = 0; index < lines.size(); index++) {
        widest = std::max(widest, measureText(lines[index], scale));
    }

    int outline = std::max((int)(size * 0.075f + 0.5f), 1);
    int plate = size * 45 / 100;
    int margin = plate + size / 4;
    int lineHeight = (int)(size * 1.12f + 0.5f);
    int width = (int)ceilf(widest) + margin * 2;
    int height = lineHeight * (int)lines.size() + margin * 2;

    std::vector<unsigned char> letters(width * height, 0);
    for (size_t index = 0; index < lines.size(); index++) {
        float x = margin + (widest - measureText(lines[index], scale)) / 2;
        int baseline = margin + lineHeight * (int)index + (int)(ascent * scale + 0.5f);
        for (size_t position = 0; position < lines[index].size(); position++) {
            int codepoint = decodeCharacter(lines[index][position]);
            int advance;
            int bearing;
            stbtt_GetCodepointHMetrics(&gHdTextFont, codepoint, &advance, &bearing);

            int glyphWidth = 0;
            int glyphHeight = 0;
            int offsetX = 0;
            int offsetY = 0;
            unsigned char* glyph = stbtt_GetCodepointBitmapSubpixel(&gHdTextFont, scale, scale, x - floorf(x), 0.0f, codepoint, &glyphWidth, &glyphHeight, &offsetX, &offsetY);
            if (glyph != NULL) {
                for (int glyphY = 0; glyphY < glyphHeight; glyphY++) {
                    int destY = baseline + offsetY + glyphY;
                    for (int glyphX = 0; glyphX < glyphWidth; glyphX++) {
                        int destX = (int)floorf(x) + offsetX + glyphX;
                        if (destX >= 0 && destX < width && destY >= 0 && destY < height) {
                            unsigned char* dest = &(letters[width * destY + destX]);
                            *dest = std::max(*dest, glyph[glyphWidth * glyphY + glyphX]);
                        }
                    }
                }
                stbtt_FreeBitmap(glyph, NULL);
            }
            x += advance * scale;
        }
    }

    // Solid outline and a soft shadow around it.
    std::vector<unsigned char> dark(width * height, 0);
    float reach = outline * 3.0f;
    int radius = (int)reach;
    std::vector<float> strength((radius * 2 + 1) * (radius * 2 + 1));
    for (int y = -radius; y <= radius; y++) {
        for (int x = -radius; x <= radius; x++) {
            float distance = sqrtf((float)(x * x + y * y));
            float value = 0.0f;
            if (distance <= outline) {
                value = 1.0f;
            } else if (distance < reach) {
                float rest = 1.0f - (distance - outline) / (reach - outline);
                value = std::max(1.0f - (distance - outline), 0.45f * rest * rest);
            }
            strength[(radius * 2 + 1) * (y + radius) + x + radius] = value;
        }
    }
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int letter = letters[width * y + x];
            if (letter == 0) {
                continue;
            }
            for (int offsetY = -radius; offsetY <= radius; offsetY++) {
                int destY = y + offsetY;
                if (destY < 0 || destY >= height) {
                    continue;
                }
                for (int offsetX = -radius; offsetX <= radius; offsetX++) {
                    int destX = x + offsetX;
                    if (destX < 0 || destX >= width) {
                        continue;
                    }
                    unsigned char value = (unsigned char)(letter * strength[(radius * 2 + 1) * (offsetY + radius) + offsetX + radius]);
                    unsigned char* dest = &(dark[width * destY + destX]);
                    *dest = std::max(*dest, value);
                }
            }
        }
    }

    // Dark plate with soft edges under every line, movies have white texts too.
    for (size_t index = 0; index < lines.size(); index++) {
        float halfWidth = measureText(lines[index], scale) / 2;
        float top = margin + lineHeight * (float)index + size * 0.12f;
        float bottom = margin + lineHeight * (float)(index + 1) - size * 0.12f;
        for (int y = 0; y < height; y++) {
            float distanceY = std::max(std::max(top - y, y - bottom), 0.0f);
            for (int x = 0; x < width; x++) {
                float distanceX = std::max(fabsf(x + 0.5f - width / 2.0f) - halfWidth, 0.0f);
                float rest = 1.0f - sqrtf(distanceX * distanceX + distanceY * distanceY) / plate;
                if (rest > 0.0f) {
                    unsigned char value = (unsigned char)(140.0f * rest * rest * (3.0f - 2.0f * rest));
                    unsigned char* dest = &(dark[width * y + x]);
                    *dest = std::max(*dest, value);
                }
            }
        }
    }

    std::vector<Uint32> pixels(width * height);
    for (int index = 0; index < width * height; index++) {
        // White over black with its own alpha.
        int white = letters[index];
        int alpha = white + dark[index] * (255 - white) / 255;
        int color = alpha != 0 ? white * 250 / alpha : 0;
        pixels[index] = ((Uint32)alpha << 24) | (color << 16) | (color << 8) | color;
    }

    if (gHdTextTexture != NULL) {
        SDL_DestroyTexture(gHdTextTexture);
    }
    gHdTextTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, width, height);
    if (gHdTextTexture == NULL) {
        return false;
    }
    SDL_SetTextureBlendMode(gHdTextTexture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(gHdTextTexture, SDL_ScaleModeNearest);
    SDL_UpdateTexture(gHdTextTexture, NULL, pixels.data(), width * 4);
    gHdTextWidth = width;
    gHdTextHeight = height;
    return true;
}

void hdTextDraw(SDL_Renderer* renderer, const char* text, const SDL_Rect* area, int outputWidth, int outputHeight)
{
    int size = std::max(std::min(area->h * 48 / 1000, outputWidth / 24), 14);
    int maxWidth = std::min(area->w * 9 / 10, outputWidth - size);

    if (gHdTextTexture == NULL || gHdTextValue != text || gHdTextSize != size || gHdTextMaxWidth != maxWidth) {
        gHdTextValue = text;
        gHdTextSize = size;
        gHdTextMaxWidth = maxWidth;
        if (!renderText(renderer, gHdTextValue, size, maxWidth)) {
            hdTextExit();
            return;
        }
    }

    SDL_Rect dest;
    dest.w = gHdTextWidth;
    dest.h = gHdTextHeight;
    dest.x = (outputWidth - dest.w) / 2;
    dest.y = std::min(area->y + area->h, outputHeight) - dest.h - outputHeight * 12 / 1000;
    SDL_RenderCopy(renderer, gHdTextTexture, NULL, &dest);
}

static void clearWords()
{
    for (std::map<std::string, HdWord>::iterator it = gHdWords.begin(); it != gHdWords.end(); ++it) {
        if (it->second.texture != NULL) {
            SDL_DestroyTexture(it->second.texture);
        }
    }
    gHdWords.clear();
}

static HdWordFont* findWordFont(int number)
{
    int index = number - 100;
    if (index < 0 || index >= (int)(sizeof(gHdWordFonts) / sizeof(gHdWordFonts[0]))) {
        return NULL;
    }

    HdWordFont* font = &(gHdWordFonts[index]);
    if (font->data == NULL) {
        return NULL;
    }

    if (!font->isLoaded) {
        if (!stbtt_InitFont(&(font->info), font->data, stbtt_GetFontOffsetForIndex(font->data, 0))) {
            return NULL;
        }

        int left;
        int bottom;
        int right;
        int top;
        if (!stbtt_GetCodepointBox(&(font->info), 'H', &left, &bottom, &right, &top) || top <= 0) {
            return NULL;
        }
        font->capHeight = top;
        font->isLoaded = true;
    }
    return font;
}

bool hdTextHasFont(int font)
{
    return findWordFont(font) != NULL;
}

float hdTextGetScale(int number)
{
    HdWordFont* font = findWordFont(number);
    return font != NULL ? font->scale : 1.0f;
}

static std::vector<int> decodeWord(const HdWordFont* font, const std::string& text)
{
    std::vector<int> letters(text.size());
    for (size_t index = 0; index < text.size(); index++) {
        unsigned char ch = (unsigned char)text[index];
        if (font->isUpper && ((ch >= 'a' && ch <= 'z') || (ch >= 0xE0 && ch <= 0xFE && ch != 0xF7))) {
            ch -= 0x20;
        }
        letters[index] = decodeCharacter(ch);
    }
    return letters;
}

// Length of the word in units of the font. `startPtr` is empty space before the
// first letter.
static int measureWord(const HdWordFont* font, const std::vector<int>& letters, int* startPtr)
{
    int start = 0;
    // Width without empty space on both sides.
    int length = 0;
    for (size_t index = 0; index < letters.size(); index++) {
        int advance;
        int bearing;
        stbtt_GetCodepointHMetrics(&(font->info), letters[index], &advance, &bearing);
        int left = 0;
        int bottom = 0;
        int right = advance;
        int top = 0;
        stbtt_GetCodepointBox(&(font->info), letters[index], &left, &bottom, &right, &top);
        if (index == 0) {
            start = left;
            length -= left;
        }
        length += index + 1 == letters.size() ? right : advance;
        if (index + 1 < letters.size()) {
            length += stbtt_GetCodepointKernAdvance(&(font->info), letters[index], letters[index + 1]);
        }
    }
    *startPtr = start;
    return length;
}

int hdTextGetWidth(int fontNumber, const std::string& text, int capHeight)
{
    HdWordFont* font = findWordFont(fontNumber);
    if (font == NULL) {
        return 0;
    }

    int start;
    int length = measureWord(font, decodeWord(font, text), &start);
    return (int)ceilf(length * font->stretch * capHeight / font->capHeight);
}

// Draws the word so that it has exactly the given width.
//
// `cells` are places of letters, see `TextMapWord`. Letters are not moved from
// them, `scale` is the size of one unit.
static bool renderWord(SDL_Renderer* renderer, HdWordFont* font, const std::string& text, int width, int capHeight, bool outline, const std::vector<std::pair<int, int>>& cells, float scale, int align, HdWord* word)
{
    std::vector<int> letters = decodeWord(font, text);
    int start;
    int length = measureWord(font, letters, &start);
    if (length <= 0) {
        return false;
    }

    float scaleY = (float)capHeight / font->capHeight;
    float stretch = width / (length * scaleY);
    // Sides of a picture are stretched to fill a wide monitor. Lists of the help
    // screen are there, their letters should not become too wide or too distant.
    bool isList = font == &(gHdWordFonts[HD_HELP_FONT]) && align != TEXT_MAP_ALIGN_NONE;
    stretch = std::min(std::max(stretch, font->stretch * 0.7f), font->stretch * 1.2f);
    float scaleX = scaleY * stretch;
    float rest = width - length * scaleX;
    float spacing = 0.0f;
    float shift = 0.0f;
    if (letters.size() > 1 && !isList) {
        spacing = std::min(std::max(rest / (letters.size() - 1), -capHeight * 0.08f), capHeight * 0.25f);
        rest -= spacing * (letters.size() - 1);
    }
    shift = isList && align == TEXT_MAP_ALIGN_LEFT ? 0.0f : (isList && align == TEXT_MAP_ALIGN_RIGHT ? rest : rest / 2.0f);

    float solid = std::max(capHeight * 0.075f, 1.0f);
    float reach = outline ? solid * 2.4f : 0.0f;
    int margin = (int)ceilf(reach) + 2;
    int above = capHeight * 45 / 100 + margin;
    int below = capHeight * 45 / 100 + margin;

    word->left = margin + capHeight / 4;
    word->baseline = above + capHeight;
    word->width = width + word->left * 2;
    word->height = above + capHeight + below;

    std::vector<unsigned char> light(word->width * word->height, 0);
    float x = word->left + shift - start * scaleX;
    bool hasCells = cells.size() == letters.size();
    for (size_t index = 0; index < letters.size(); index++) {
        int advance;
        int bearing;
        stbtt_GetCodepointHMetrics(&(font->info), letters[index], &advance, &bearing);

        if (hasCells) {
            int left = 0;
            int bottom = 0;
            int right = advance;
            int top = 0;
            stbtt_GetCodepointBox(&(font->info), letters[index], &left, &bottom, &right, &top);

            // There is one empty column between letters, a part of it can be used.
            float cellWidth = cells[index].second * scale;
            scaleX = scaleY * font->stretch;
            if ((right - left) * scaleX > cellWidth + scale * 0.4f) {
                scaleX = (cellWidth + scale * 0.4f) / (right - left);
            }
            x = word->left + (cells[index].first * scale) + (cellWidth - (right - left) * scaleX) / 2.0f - left * scaleX;
        }

        int glyphWidth = 0;
        int glyphHeight = 0;
        int offsetX = 0;
        int offsetY = 0;
        unsigned char* glyph = stbtt_GetCodepointBitmapSubpixel(&(font->info), scaleX, scaleY, x - floorf(x), 0.0f, letters[index], &glyphWidth, &glyphHeight, &offsetX, &offsetY);
        if (glyph != NULL) {
            for (int glyphY = 0; glyphY < glyphHeight; glyphY++) {
                int destY = word->baseline + offsetY + glyphY;
                for (int glyphX = 0; glyphX < glyphWidth; glyphX++) {
                    int destX = (int)floorf(x) + offsetX + glyphX;
                    if (destX >= 0 && destX < word->width && destY >= 0 && destY < word->height) {
                        unsigned char* dest = &(light[word->width * destY + destX]);
                        *dest = std::max(*dest, glyph[glyphWidth * glyphY + glyphX]);
                    }
                }
            }
            stbtt_FreeBitmap(glyph, NULL);
        }

        x += advance * scaleX + spacing;
        if (index + 1 < letters.size()) {
            x += stbtt_GetCodepointKernAdvance(&(font->info), letters[index], letters[index + 1]) * scaleX;
        }
    }

    std::vector<unsigned char> dark(word->width * word->height, 0);
    if (outline) {
        int radius = (int)ceilf(reach);
        int size = radius * 2 + 1;
        std::vector<float> strength(size * size);
        for (int y = -radius; y <= radius; y++) {
            for (int offsetX = -radius; offsetX <= radius; offsetX++) {
                float distance = sqrtf((float)(offsetX * offsetX + y * y));
                float value = std::max(1.0f - distance / reach, 0.0f);
                strength[size * (y + radius) + offsetX + radius] = std::max(0.85f * std::min(std::max(solid + 0.5f - distance, 0.0f), 1.0f), 0.5f * value);
            }
        }
        for (int y = 0; y < word->height; y++) {
            for (int column = 0; column < word->width; column++) {
                int letter = light[word->width * y + column];
                if (letter == 0) {
                    continue;
                }
                for (int destY = std::max(y - radius, 0); destY <= std::min(y + radius, word->height - 1); destY++) {
                    for (int destX = std::max(column - radius, 0); destX <= std::min(column + radius, word->width - 1); destX++) {
                        unsigned char value = (unsigned char)(letter * strength[size * (destY - y + radius) + destX - column + radius]);
                        unsigned char* dest = &(dark[word->width * destY + destX]);
                        *dest = std::max(*dest, value);
                    }
                }
            }
        }
    }

    std::vector<Uint32> pixels(word->width * word->height);
    for (size_t index = 0; index < pixels.size(); index++) {
        int white = light[index];
        int alpha = white + dark[index] * (255 - white) / 255;
        int color = alpha != 0 ? white * 255 / alpha : 0;
        pixels[index] = ((Uint32)alpha << 24) | (color << 16) | (color << 8) | color;
    }

    word->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, word->width, word->height);
    if (word->texture == NULL) {
        return false;
    }
    SDL_SetTextureBlendMode(word->texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(word->texture, SDL_ScaleModeNearest);
    SDL_UpdateTexture(word->texture, NULL, pixels.data(), word->width * 4);
    return true;
}

void hdTextDrawWord(SDL_Renderer* renderer, int fontNumber, const std::string& text, int left, int right, int baseline, int capHeight, bool outline, const SDL_Color* color, int alpha, const TextMapWord* source, int align)
{
    HdWordFont* font = findWordFont(fontNumber);
    if (font == NULL || text.empty() || right <= left || capHeight <= 0) {
        return;
    }

    char prefix[64];
    bool hasCells = source != NULL && !source->letters.empty() && source->width > 0;
    snprintf(prefix, sizeof(prefix), "%d %d %d %d %d %d ", fontNumber, right - left, capHeight, outline ? 1 : 0, hasCells ? 1 : 0, align);
    std::string key = prefix + text;
    std::map<std::string, HdWord>::iterator it = gHdWords.find(key);
    if (it == gHdWords.end()) {
        if (gHdWords.size() >= HD_WORDS_MAX) {
            SDL_RenderFlush(renderer);
            clearWords();
        }

        HdWord word;
        word.texture = NULL;
        static const std::vector<std::pair<int, int>> noCells;
        renderWord(renderer, font, text, right - left, capHeight, outline, hasCells ? source->letters : noCells, hasCells ? (float)(right - left) / source->width : 0.0f, align, &word);
        it = gHdWords.insert(std::make_pair(key, word)).first;
    }

    const HdWord* word = &(it->second);
    if (word->texture == NULL) {
        return;
    }

    SDL_Rect dest = { left - word->left, baseline - word->baseline, word->width, word->height };
    SDL_SetTextureColorMod(word->texture, color->r, color->g, color->b);
    SDL_SetTextureAlphaMod(word->texture, (Uint8)alpha);
    SDL_RenderCopy(renderer, word->texture, NULL, &dest);
}

void hdTextExit()
{
    clearWords();
    if (gHdTextTexture != NULL) {
        SDL_DestroyTexture(gHdTextTexture);
        gHdTextTexture = NULL;
    }
}

} // namespace fallout
