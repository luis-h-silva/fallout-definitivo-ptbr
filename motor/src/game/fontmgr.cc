#include "game/fontmgr.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "int/memdbg.h"
#include "plib/color/color.h"
#include "plib/db/db.h"
#include "plib/gnw/text.h"
#include "plib/gnw/textmap.h"
#ifdef FALLOUT_SELFTEST
#include "selftest.h"
#endif

namespace fallout {

// The maximum number of interface fonts.
#define INTERFACE_FONT_MAX 16

typedef struct InterfaceFontGlyph {
    short width;
    short height;
    int offset;
} InterfaceFontGlyph;

typedef struct InterfaceFontDescriptor {
    short maxHeight;
    short letterSpacing;
    short wordSpacing;
    short lineSpacing;
    short field_8;
    short field_A;
    InterfaceFontGlyph glyphs[256];
    unsigned char* data;
} InterfaceFontDescriptor;

static int FMLoadFont(int font);
static void swapUInt32(unsigned int* value);
static void swapUInt16(unsigned short* value);

static void swapInt32(int* value);
static void swapInt16(short* value);

// 0x504F88
static bool gFMInit = false;

// 0x504F8C
static int gNumFonts = 0;

// 0x584B08
static InterfaceFontDescriptor gFontCache[INTERFACE_FONT_MAX];

// 0x58CC08
static int gCurrentFontNum;

// 0x58CC0C
static InterfaceFontDescriptor* gCurrentFont;

// 0x43A780
int FMInit()
{
    int currentFont = -1;

    for (int font = 0; font < INTERFACE_FONT_MAX; font++) {
        if (FMLoadFont(font) == -1) {
            gFontCache[font].maxHeight = 0;
            gFontCache[font].data = NULL;
        } else {
            ++gNumFonts;

            if (currentFont == -1) {
                currentFont = font;
            }
        }
    }

    if (currentFont == -1) {
        return -1;
    }

    gFMInit = true;

    FMtext_font(currentFont + 100);

    return 0;
}

// 0x43A7EC
void FMExit()
{
    for (int font = 0; font < INTERFACE_FONT_MAX; font++) {
        if (gFontCache[font].data != NULL) {
            myfree(gFontCache[font].data, __FILE__, __LINE__); // FONTMGR.C, 124
        }
    }
}

// 0x43A820
static int FMLoadFont(int font_index)
{
    InterfaceFontDescriptor* fontDescriptor = &(gFontCache[font_index]);

    char path[56];
    snprintf(path, sizeof(path), "font%d.aaf", font_index);

    DB_FILE* stream = db_fopen(path, "rb");
    if (stream == NULL) {
        return -1;
    }

    int fileSize = db_filelength(stream);

    int sig;
    if (db_fread(&sig, 4, 1, stream) != 1) {
        db_fclose(stream);
        return -1;
    }

    swapInt32(&sig);
    if (sig != 0x41414646) {
        db_fclose(stream);
        return -1;
    }

    if (db_fread(&(fontDescriptor->maxHeight), 2, 1, stream) != 1) {
        db_fclose(stream);
        return -1;
    }
    swapInt16(&(fontDescriptor->maxHeight));

    if (db_fread(&(fontDescriptor->letterSpacing), 2, 1, stream) != 1) {
        db_fclose(stream);
        return -1;
    }
    swapInt16(&(fontDescriptor->letterSpacing));

    if (db_fread(&(fontDescriptor->wordSpacing), 2, 1, stream) != 1) {
        db_fclose(stream);
        return -1;
    }
    swapInt16(&(fontDescriptor->wordSpacing));

    if (db_fread(&(fontDescriptor->lineSpacing), 2, 1, stream) != 1) {
        db_fclose(stream);
        return -1;
    }
    swapInt16(&(fontDescriptor->lineSpacing));

    for (int index = 0; index < 256; index++) {
        InterfaceFontGlyph* glyph = &(fontDescriptor->glyphs[index]);

        if (db_fread(&(glyph->width), 2, 1, stream) != 1) {
            db_fclose(stream);
            return -1;
        }
        swapInt16(&(glyph->width));

        if (db_fread(&(glyph->height), 2, 1, stream) != 1) {
            db_fclose(stream);
            return -1;
        }
        swapInt16(&(glyph->height));

        if (db_fread(&(glyph->offset), 4, 1, stream) != 1) {
            db_fclose(stream);
            return -1;
        }
        swapInt32(&(glyph->offset));
    }

    int glyphDataSize = fileSize - 2060;

    fontDescriptor->data = (unsigned char*)mymalloc(glyphDataSize, __FILE__, __LINE__); // FONTMGR.C, 259
    if (fontDescriptor->data == NULL) {
        db_fclose(stream);
        return -1;
    }

    if (db_fread(fontDescriptor->data, glyphDataSize, 1, stream) != 1) {
        myfree(fontDescriptor->data, __FILE__, __LINE__); // FONTMGR.C, 268
        db_fclose(stream);
        return -1;
    }

    db_fclose(stream);

    return 0;
}

// 0x43AC20
void FMtext_font(int font)
{
    if (!gFMInit) {
        return;
    }

    font -= 100;

    if (gFontCache[font].data != NULL) {
        gCurrentFontNum = font;
        gCurrentFont = &(gFontCache[font]);
    }
}

// 0x43AC68
int FMtext_height()
{
    if (!gFMInit) {
        return 0;
    }

    return gCurrentFont->lineSpacing + gCurrentFont->maxHeight;
}

// 0x43AC88
int FMtext_width(const char* string)
{
    if (!gFMInit) {
        return 0;
    }

    int stringWidth = 0;

    while (*string != '\0') {
        unsigned char ch = (unsigned char)(*string++);

        int characterWidth;
        if (ch == ' ') {
            characterWidth = gCurrentFont->wordSpacing;
        } else {
            characterWidth = gCurrentFont->glyphs[ch].width;
        }

        stringWidth += characterWidth + gCurrentFont->letterSpacing;
    }

    return stringWidth;
}

// 0x43ACE0
int FMtext_char_width(char c)
{
    int width;

    if (!gFMInit) {
        return 0;
    }

    if (c == ' ') {
        width = gCurrentFont->wordSpacing;
    } else {
        width = gCurrentFont->glyphs[(unsigned char)c].width;
    }

    return width;
}

// 0x43AD14
int FMtext_mono_width(const char* str)
{
    if (!gFMInit) {
        return 0;
    }

    return FMtext_max() * strlen(str);
}

// 0x43AD44
int FMtext_spacing()
{
    if (!gFMInit) {
        return 0;
    }

    return gCurrentFont->letterSpacing;
}

// 0x43AD5C
int FMtext_size(const char* str)
{
    if (!gFMInit) {
        return 0;
    }

    return FMtext_width(str) * FMtext_height();
}

// 0x43AD7C
int FMtext_max()
{
    if (!gFMInit) {
        return 0;
    }

    int v1;
    if (gCurrentFont->wordSpacing <= gCurrentFont->field_8) {
        v1 = gCurrentFont->lineSpacing;
    } else {
        v1 = gCurrentFont->letterSpacing;
    }

    return v1 + gCurrentFont->maxHeight;
}

// 0x43ADB0
int FMtext_curr()
{
    return gCurrentFontNum;
}

// PT-BR: letters of the original game are thin and dim, which is hard to read
// on modern monitors. This mode makes edges stronger, uses lighter colors for
// labels on metal, and draws a dark outline behind them.
static bool gClearText = true;

void FMtext_set_clear(bool enabled)
{
    gClearText = enabled;
}

bool FMtext_get_clear()
{
    return gClearText;
}

// Finds lighter color, returns `true` if it needs an outline (labels on rusty
// metal).
static bool getClearTextColor(int color, int* clearColorPtr)
{
    static const int colors[][3] = {
        // golden label
        { 18979, (28 << 10) | (25 << 5) | 7, 1 },
        // the same label, pressed or disabled
        { 14723, (19 << 10) | (17 << 5) | 4, 1 },
        { 21091, (28 << 10) | (25 << 5) | 7, 1 },
        // inactive line on a green screen
        { 1313, (3 << 10) | (14 << 5) | 3, 0 },
    };

    for (const auto& pair : colors) {
        if (colorTable[pair[0]] == color) {
            *clearColorPtr = colorTable[pair[1]];
            return pair[2] != 0;
        }
    }

    return false;
}

static void FMtext_to_buf_clear(unsigned char* buf, const char* string, int length, int pitch, int color)
{
    // Shades of a letter, from 0 (transparent) to 7 (solid).
    // The small font of dialogues needs more contrast instead of weight, light
    // pixels are the only difference between its "a" and "o".
    static const unsigned char largeShades[8] = { 0, 1, 3, 4, 5, 6, 7, 7 };
    static const unsigned char smallShades[8] = { 0, 0, 1, 2, 4, 6, 7, 7 };
    const unsigned char* shades = gCurrentFont == &(gFontCache[1]) ? smallShades : largeShades;

    int textColor = color & 0xFF;
    bool hasOutline = getClearTextColor(textColor, &textColor) || (color & FONT_SHADOW) != 0;

    unsigned char* palette = getColorBlendTable(textColor);
    unsigned char* blackPalette = hasOutline ? getColorBlendTable(colorTable[0]) : NULL;

    int height = gCurrentFont->maxHeight;
    int monospacedCharacterWidth = (color & FONT_MONO) != 0 ? FMtext_max() : 0;

    // Outline of all letters goes first, so it never covers neighbours.
    int end = 0;
    for (int pass = hasOutline ? 0 : 1; pass < 2; pass++) {
        int position = 0;
        end = 0;
        for (const char* pch = string; *pch != '\0'; pch++) {
            unsigned char ch = static_cast<unsigned char>(*pch);
            int characterWidth = ch == ' ' ? gCurrentFont->wordSpacing : gCurrentFont->glyphs[ch].width;

            int left = position;
            if ((color & FONT_MONO) != 0) {
                end = position + monospacedCharacterWidth;
                left += (monospacedCharacterWidth - characterWidth - gCurrentFont->letterSpacing) / 2;
            } else {
                end = position + characterWidth + gCurrentFont->letterSpacing;
            }

            if (end > length) {
                end = position;
                break;
            }

            InterfaceFontGlyph* glyph = &(gCurrentFont->glyphs[ch]);
            unsigned char* data = gCurrentFont->data + glyph->offset;
            int top = height - glyph->height;

            for (int y = 0; y < glyph->height; y++) {
                for (int x = 0; x < glyph->width; x++) {
                    int shade = *data++;
                    if (shade == 0) {
                        continue;
                    }
                    if (shade < 8) {
                        shade = shades[shade];
                        if (shade == 0) {
                            continue;
                        }
                    }

                    if (pass == 1) {
                        unsigned char* dest = buf + pitch * (top + y) + left + x;
                        *dest = palette[(shade << 8) + *dest];
                        continue;
                    }

                    // Stays inside of the box of the text, callers erase
                    // exactly this area.
                    for (int dy = -1; dy <= 1; dy++) {
                        for (int dx = -1; dx <= 1; dx++) {
                            int destX = left + x + dx;
                            int destY = top + y + dy;
                            if (destX < 0 || destX >= length || destY < 0 || destY >= height) {
                                continue;
                            }

                            // Heavier at the bottom right, like a shadow.
                            int weight = dx + dy > 0 ? 3 : 1;
                            unsigned char* dest = buf + pitch * destY + destX;
                            *dest = blackPalette[(std::min(shade, weight) << 8) + *dest];
                        }
                    }
                }
            }

            position = end;
        }
    }

    if ((color & FONT_UNDERLINE) != 0) {
        memset(buf + pitch * (height - 1), textColor, end);
    }

    if (blackPalette != NULL) {
        freeColorBlendTable(colorTable[0]);
    }
    freeColorBlendTable(textColor);
}

// PT-BR: rows of a capital letter, from `top` to `bottom`.
static void getCapitalRows(int* topPtr, int* bottomPtr)
{
    InterfaceFontGlyph* glyph = &(gCurrentFont->glyphs['H']);
    unsigned char* data = gCurrentFont->data + glyph->offset;
    int offset = gCurrentFont->maxHeight - glyph->height;
    *topPtr = gCurrentFont->maxHeight;
    *bottomPtr = 0;
    for (int y = 0; y < glyph->height; y++) {
        for (int x = 0; x < glyph->width; x++) {
            if (data[glyph->width * y + x] >= 3) {
                *topPtr = std::min(*topPtr, offset + y);
                *bottomPtr = std::max(*bottomPtr, offset + y + 1);
            }
        }
    }
}

void FMtext_capital_rows(int* top, int* bottom)
{
    getCapitalRows(top, bottom);
}

int FMtext_clear_color(int color)
{
    int clearColor;
    return gClearText && getClearTextColor(color, &clearColor) ? clearColor : color;
}

// PT-BR: remembers where every word is, so it can be drawn again in high
// resolution.
static void describeText(const char* string, int length, int color, TextMapLayout* layout, int* widthPtr)
{
    layout->font = gCurrentFontNum + 100;
    layout->color = color & 0xFF;
    layout->outline = (color & FONT_SHADOW) != 0;
    if (gClearText && getClearTextColor(layout->color, &(layout->color))) {
        layout->outline = true;
    }
    getCapitalRows(&(layout->top), &(layout->bottom));

    bool isMono = (color & FONT_MONO) != 0;
    int position = 0;
    bool isWord = false;
    for (const char* pch = string; *pch != '\0'; pch++) {
        unsigned char ch = static_cast<unsigned char>(*pch);
        int width = ch == ' ' ? gCurrentFont->wordSpacing : gCurrentFont->glyphs[ch].width;
        int left = position;
        int end;
        if (isMono) {
            end = position + FMtext_max();
            left += (FMtext_max() - width - gCurrentFont->letterSpacing) / 2;
        } else {
            end = position + width + gCurrentFont->letterSpacing;
        }
        if (end > length) {
            break;
        }

        if (ch == ' ' || width == 0) {
            isWord = false;
        } else {
            if (!isWord || isMono) {
                TextMapWord word;
                word.left = left;
                word.width = 0;
                layout->words.push_back(word);
                isWord = true;
            }
            TextMapWord* word = &(layout->words.back());
            word->text += *pch;
            word->width = left + width - word->left;
            if (textMapIsTyping()) {
                word->letters.push_back(std::make_pair(left - word->left, width));
            }
        }
        position = end;
    }

    layout->underline = (color & FONT_UNDERLINE) != 0 ? position : 0;

    // Titles and labels of buttons.
    if (layout->font >= 102) {
        layout->align = (color & FONT_ALIGN_LEFT) != 0 ? TEXT_MAP_ALIGN_LEFT : TEXT_MAP_ALIGN_CENTER;
        if (!layout->words.empty()) {
            layout->left = layout->words.front().left;
            layout->length = layout->words.back().left + layout->words.back().width - layout->left;
        }
    }
    *widthPtr = position;
}

static void drawText(unsigned char* buf, const char* string, int length, int pitch, int color);

// 0x43ADB8
void FMtext_to_buf(unsigned char* buf, const char* string, int length, int pitch, int color)
{
    if (!gFMInit) {
        return;
    }

    TextMapLayout layout;
    int width;
    describeText(string, length, color, &layout, &width);

    // Old shadow is outside of the text.
    int shadow = !gClearText && (color & FONT_SHADOW) != 0 ? 1 : 0;
#ifdef FALLOUT_SELFTEST
    if ((color & FONT_MONO) == 0) selftest_text(buf, pitch, string, length, FMtext_width(string), gCurrentFont->maxHeight, layout);
#endif
    textMapBegin(buf, pitch, width + shadow, gCurrentFont->maxHeight + shadow);
#ifdef FALLOUT_SELFTEST
    int height = gCurrentFont->maxHeight + shadow;
    std::vector<unsigned char> before(selftest_letters() ? (width + shadow) * height : 0);
    for (int y = 0; y < height && !before.empty(); y++) {
        memcpy(&(before[(width + shadow) * y]), buf + pitch * y, width + shadow);
    }
#endif
    drawText(buf, string, length, pitch, color);
#ifdef FALLOUT_SELFTEST
    if (!before.empty()) selftest_mark_letters(buf, pitch, width + shadow, height, before.data());
#endif
    textMapEnd(layout);
}

static void drawText(unsigned char* buf, const char* string, int length, int pitch, int color)
{
    if (gClearText) {
        FMtext_to_buf_clear(buf, string, length, pitch, color);
        return;
    }

    if ((color & FONT_SHADOW) != 0) {
        color &= ~FONT_SHADOW;
        // NOTE: Other font options preserved. This is different from text font
        // shadows.
        drawText(buf + pitch + 1, string, length, pitch, (color & ~0xFF) | colorTable[0]);
    }

    unsigned char* palette = getColorBlendTable(color & 0xFF);

    int monospacedCharacterWidth;
    if ((color & FONT_MONO) != 0) {
        // NOTE: Uninline.
        monospacedCharacterWidth = FMtext_max();
    }

    unsigned char* ptr = buf;
    while (*string != '\0') {
        unsigned char ch = static_cast<unsigned char>(*string++);

        int characterWidth;
        if (ch == ' ') {
            characterWidth = gCurrentFont->wordSpacing;
        } else {
            characterWidth = gCurrentFont->glyphs[ch].width;
        }

        unsigned char* end;
        if ((color & FONT_MONO) != 0) {
            end = ptr + monospacedCharacterWidth;
            ptr += (monospacedCharacterWidth - characterWidth - gCurrentFont->letterSpacing) / 2;
        } else {
            end = ptr + characterWidth + gCurrentFont->letterSpacing;
        }

        if (end - buf > length) {
            break;
        }

        InterfaceFontGlyph* glyph = &(gCurrentFont->glyphs[ch]);
        unsigned char* glyphDataPtr = gCurrentFont->data + glyph->offset;

        // Skip blank pixels (difference between font's line height and glyph height).
        ptr += (gCurrentFont->maxHeight - glyph->height) * pitch;

        for (int y = 0; y < glyph->height; y++) {
            for (int x = 0; x < glyph->width; x++) {
                unsigned char byte = *glyphDataPtr++;

                *ptr++ = palette[(byte << 8) + *ptr];
            }

            ptr += pitch - glyph->width;
        }

        ptr = end;
    }

    if ((color & FONT_UNDERLINE) != 0) {
        int length = ptr - buf;
        unsigned char* underlinePtr = buf + pitch * (gCurrentFont->maxHeight - 1);
        for (int index = 0; index < length; index++) {
            *underlinePtr++ = color & 0xFF;
        }
    }

    freeColorBlendTable(color & 0xFF);
}

// 0x43AFF0
int FMtext_leading()
{
    if (!gFMInit) {
        return 0;
    }

    return gCurrentFont->lineSpacing;
}

// 0x43B008
int FMtext_space_width()
{
    if (!gFMInit) {
        return 0;
    }

    return gCurrentFont->wordSpacing;
}

// 0x442520
static void swapUInt32(unsigned int* value)
{
    unsigned int swapped = *value;
    unsigned short high = swapped >> 16;
    // NOTE: Uninline.
    swapUInt16(&high);
    unsigned short low = swapped & 0xFFFF;
    // NOTE: Uninline.
    swapUInt16(&low);
    *value = (low << 16) | high;
}

// 0x442568
static void swapUInt16(unsigned short* value)
{
    unsigned short swapped = *value;
    swapped = (swapped >> 8) | (swapped << 8);
    *value = swapped;
}

static void swapInt32(int* value)
{
    swapUInt32(reinterpret_cast<unsigned int*>(value));
}

static void swapInt16(short* value)
{
    swapUInt16(reinterpret_cast<unsigned short*>(value));
}

} // namespace fallout
