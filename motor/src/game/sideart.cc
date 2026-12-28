#include "game/sideart.h"

#include <string.h>

#include <algorithm>

#include "game/art.h"
#include "plib/gnw/rect.h"

namespace fallout {

// prefscrn.frm - options screen
#define SIDE_ART_FRM 240
#define SIDE_ART_FRM_WIDTH 640

#define SIDE_ART_ROW_HEIGHT 80
#define SIDE_ART_MAX_PLATE_WIDTH 184
#define SIDE_ART_BLEND 20

// Plates with bolts on that picture.
static const Rect gSidePlates[] = {
    { 7, 41, 194, 118 },
    { 7, 119, 194, 194 },
    { 7, 197, 194, 278 },
    { 7, 280, 194, 356 },
    { 7, 358, 194, 434 },
};

static const int gSidePlatesOrder[2][7] = {
    { 1, 3, 0, 4, 2, 1, 3 },
    { 2, 0, 4, 1, 3, 0, 2 },
};

// The first half is counted from the beginning of the plate and the second one
// from its end. Pixels of both are mixed in the middle.
static int plateCoordinate(int position, int size, int start, int end, unsigned int noise)
{
    int plateSize = end - start + 1;
    if (size >= plateSize) {
        // Longer than the plate, repeat its middle.
        return position < size / 2 ? start + std::min(position, plateSize / 2) : end - std::min(size - 1 - position, plateSize / 2);
    }

    int blend = std::min(SIDE_ART_BLEND, size / 2);
    int border = size / 2 - blend / 2 + (int)(noise % blend);
    return position < border ? start + position : end - (size - 1 - position);
}

static void drawPlate(const unsigned char* src, const Rect* plate, unsigned char* dest, int pitch, int width, int height)
{
    unsigned int seed = 7;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            seed = seed * 1103515245 + 12345;
            int srcX = plateCoordinate(x, width, plate->ulx, plate->lrx, (seed >> 16) & 0xFF);
            int srcY = plateCoordinate(y, height, plate->uly, plate->lry, (seed >> 24) & 0xFF);
            dest[pitch * y + x] = src[SIDE_ART_FRM_WIDTH * srcY + srcX];
        }
    }
}

bool sideArtBuild(int width, int height, unsigned char* left, unsigned char* right)
{
    int fid = art_id(OBJ_TYPE_INTERFACE, SIDE_ART_FRM, 0, 0, 0);
    CacheEntry* handle;
    unsigned char* src = art_ptr_lock_data(fid, 0, 0, &handle);
    if (src == NULL) {
        return false;
    }

    // Dark place between plates.
    unsigned char gap = src[SIDE_ART_FRM_WIDTH * 200 + 199];

    int columns = std::max((width + SIDE_ART_MAX_PLATE_WIDTH - 1) / SIDE_ART_MAX_PLATE_WIDTH, 1);
    for (int side = 0; side < 2; side++) {
        unsigned char* dest = side == 0 ? left : right;
        memset(dest, gap, width * height);

        for (int column = 0; column < columns; column++) {
            int start = width * column / columns + (side == 1 && column == 0 ? 3 : 1);
            int end = width * (column + 1) / columns - (side == 0 && column == columns - 1 ? 3 : 1);
            for (int row = 0; row * SIDE_ART_ROW_HEIGHT < height; row++) {
                int plateHeight = std::min(SIDE_ART_ROW_HEIGHT - 2, height - row * SIDE_ART_ROW_HEIGHT - 1);
                if (end - start >= 2 && plateHeight >= 2) {
                    const Rect* plate = &(gSidePlates[gSidePlatesOrder[side][(row + column * 2) % 7]]);
                    drawPlate(src, plate, dest + width * (row * SIDE_ART_ROW_HEIGHT + 1) + start, width, end - start, plateHeight);
                }
            }
        }
    }

    art_ptr_unlock(handle);
    return true;
}

} // namespace fallout
