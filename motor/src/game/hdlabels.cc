#include "game/hdlabels.h"

#include <stdint.h>

#include <memory>
#include <vector>

#ifdef FALLOUT_SELFTEST
#include "game/art.h"
#endif
#include "plib/color/color.h"
#include "plib/gnw/debug.h"
#include "plib/gnw/textmap.h"

namespace fallout {

struct HdLabel {
    int id;
    const char* text;
    // Area which is changed when the label is erased.
    int x;
    int y;
    int width;
    int height;
    // Place of letters in the picture.
    int left;
    int length;
    int top;
    int bottom;
    int font;
    // See `TextMapAlign`.
    int align;
    // 5 bits for every channel, or an index when 0x8000 is set (pictures with
    // their own palette).
    int color;
    int outline;
    // FNV-1a of the area. Golden colors are not included, see
    // `highlightLabels`.
    uint32_t checksum;
    // Offset of the first byte in `kHdLabelMasks`.
    int mask;
};

} // namespace fallout

#include "game/hdlabels_data.h"
#ifdef FALLOUT_SELFTEST
#include "selftest.h"
#endif

namespace fallout {

#define HD_LABELS_LENGTH ((int)(sizeof(kHdLabels) / sizeof(kHdLabels[0])))

struct HdLabelState {
    bool isReady;
    bool isValid;
    std::shared_ptr<TextMapLayout> layout;
    std::shared_ptr<std::vector<unsigned char>> after;
    std::shared_ptr<std::vector<unsigned char>> before;
};

static HdLabelState gHdLabelStates[HD_LABELS_LENGTH];

static bool isInMask(const HdLabel* label, int x, int y)
{
    int bit = label->width * y + x;
    return (kHdLabelMasks[label->mask + bit / 8] & (0x80 >> (bit % 8))) != 0;
}

// Color of the closest pixel without letters. There are two directions to
// choose from, so it looks like the texture of the metal.
static unsigned char findBackground(const unsigned char* data, const std::vector<bool>& mask, int width, int height, int x, int y)
{
    static const int directions[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
    int distances[2] = { width + height, width + height };
    unsigned char colors[2] = { 0, 0 };
    int length = 0;
    for (int direction = 0; direction < 4; direction++) {
        int currentX = x;
        int currentY = y;
        int distance = 0;
        do {
            currentX += directions[direction][0];
            currentY += directions[direction][1];
            distance++;
        } while (currentX >= 0 && currentX < width && currentY >= 0 && currentY < height && mask[width * currentY + currentX]);
        if (currentX < 0 || currentX >= width || currentY < 0 || currentY >= height) {
            continue;
        }

        unsigned char color = data[width * currentY + currentX];
        if (distance < distances[0]) {
            distances[1] = distances[0];
            colors[1] = colors[0];
            distances[0] = distance;
            colors[0] = color;
        } else if (distance < distances[1]) {
            distances[1] = distance;
            colors[1] = color;
        }
        length++;
    }

    if (length == 0) {
        return 0;
    }
    return colors[length > 1 ? (x * 7 + y * 13) % 2 : 0];
}

static void prepare(int id, const unsigned char* data, int width, int height)
{
    std::vector<bool> mask(width * height, false);
    for (int index = 0; index < HD_LABELS_LENGTH; index++) {
        const HdLabel* label = &(kHdLabels[index]);
        HdLabelState* state = &(gHdLabelStates[index]);
        if (label->id != id || state->isReady) {
            continue;
        }

        state->isReady = true;
        state->isValid = false;
        if (label->x + label->width > width || label->y + label->height > height) {
            continue;
        }

        state->after = std::make_shared<std::vector<unsigned char>>(label->width * label->height);
        uint32_t checksum = 2166136261U;
        for (int y = 0; y < label->height; y++) {
            for (int x = 0; x < label->width; x++) {
                unsigned char color = data[width * (label->y + y) + label->x + x];
                (*state->after)[label->width * y + x] = color;
                bool isLetter = isInMask(label, x, y) || (color >= 59 && color <= 65) || (color >= 80 && color <= 82);
                checksum = (checksum ^ (isLetter ? (color != 0 ? 1 : 0) : color)) * 16777619U;
            }
        }
#ifdef FALLOUT_SELFTEST
        if (selftest_letters()) checksum = label->checksum;
#endif
        if (checksum != label->checksum) {
            debug_printf("hd: label %s in picture %d is different\n", label->text, id);
            continue;
        }

        state->isValid = true;
        for (int y = 0; y < label->height; y++) {
            for (int x = 0; x < label->width; x++) {
                if (isInMask(label, x, y)) {
                    mask[width * (label->y + y) + label->x + x] = true;
                }
            }
        }
    }

    for (int index = 0; index < HD_LABELS_LENGTH; index++) {
        const HdLabel* label = &(kHdLabels[index]);
        HdLabelState* state = &(gHdLabelStates[index]);
        if (label->id != id || !state->isValid || state->before != NULL) {
            continue;
        }

        state->before = std::make_shared<std::vector<unsigned char>>(*(state->after));
        for (int y = 0; y < label->height; y++) {
            for (int x = 0; x < label->width; x++) {
                if (isInMask(label, x, y)) {
                    (*state->before)[label->width * y + x] = findBackground(data, mask, width, height, label->x + x, label->y + y);
                }
            }
        }

        TextMapWord word;
        word.text = label->text;
        word.left = label->left - label->x;
        word.width = label->length;

        state->layout = std::make_shared<TextMapLayout>();
        state->layout->font = label->font;
        state->layout->align = label->align;
        state->layout->left = word.left;
        state->layout->length = word.width;
        state->layout->color = (label->color & 0x8000) != 0 ? label->color & 0xFF : colorTable[label->color];
        state->layout->outline = label->outline != 0;
        state->layout->top = label->top - label->y;
        state->layout->bottom = label->bottom - label->y;
        state->layout->underline = 0;
        state->layout->words.push_back(word);
    }
}

#ifdef FALLOUT_SELFTEST
// Checks all pictures at once.
void hdLabelsTest()
{
    for (int index = 0; index < HD_LABELS_LENGTH; index++) {
        int id = kHdLabels[index].id;
        if (gHdLabelStates[index].isReady || id == HD_LABELS_WIDE_INTERFACE) {
            continue;
        }
        CacheEntry* handle;
        int fid = art_id(OBJ_TYPE_INTERFACE, id, 0, 0, 0);
        Art* art = art_ptr_lock(fid, &handle);
        if (art != NULL) {
            art_ptr_unlock(handle);
        }
    }
    int valid = 0;
    for (int index = 0; index < HD_LABELS_LENGTH; index++) {
        valid += gHdLabelStates[index].isValid ? 1 : 0;
    }
    debug_printf("hd: %d labels of %d\n", valid, HD_LABELS_LENGTH);
}
#endif

void hdLabelsRegister(int id, unsigned char* data, int width, int height)
{
    if (data == NULL) {
        return;
    }

    bool isPrepared = false;
    for (int index = 0; index < HD_LABELS_LENGTH; index++) {
        const HdLabel* label = &(kHdLabels[index]);
        if (label->id != id) {
            continue;
        }

        if (!isPrepared && !gHdLabelStates[index].isReady) {
            prepare(id, data, width, height);
            isPrepared = true;
        }

        const HdLabelState* state = &(gHdLabelStates[index]);
        if (state->isValid) {
#ifdef FALLOUT_SELFTEST
            if (selftest_letters()) {
                selftest_mark_letters(data + width * label->y + label->x, width, label->width, label->height, state->before->data());
                selftest_mark_letters(state->after->data(), label->width, label->width, label->height, state->before->data());
            }
#endif
            textMapAdd(data + width * label->y + label->x, width, label->width, label->height, state->layout, state->after, state->before);
        }
    }
}

} // namespace fallout
