#include "plib/gnw/textmap.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <utility>

#include "plib/gnw/debug.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/svga.h"

namespace fallout {

// When there are more texts than this the oldest ones are forgotten, see
// `forgetOldTexts`.
#define TEXT_MAP_MAX_SIZE 4000
#define TEXT_MAP_KEEP_LABELS 1500
#define TEXT_MAP_KEEP_TEXTS 1000

struct TextMapEntry {
    int pitch;
    int width;
    int height;
    // Position of the text inside of this area.
    int originX;
    int originY;
    // Larger for texts which were used later.
    unsigned int serial;
    // Larger for texts which are drawn over the other ones.
    unsigned int layer = 0;
    // The right side is behind the edge of the window.
    bool isCropped = false;
    // Its buffer is used all the time, see `textMapSetPermanent`.
    bool isPermanent = false;
    // Comes from a picture, see `textMapAdd`.
    bool isLabel;
    std::shared_ptr<const TextMapLayout> layout;
    // Pixels with the text and without it. They are equal where the text did
    // not change anything.
    std::shared_ptr<std::vector<unsigned char>> after;
    std::shared_ptr<std::vector<unsigned char>> before;
    // Pixels which were covered with something else later, or were never copied
    // to this place, see `LOST_NONE` and others. `NULL` when the whole text is
    // there.
    std::shared_ptr<std::vector<unsigned char>> lost;
};

#define LOST_NONE 0
#define LOST_GONE 1
// Under other text, so it appears again when the new text is taken away.
#define LOST_BELOW 2

typedef std::multimap<uintptr_t, TextMapEntry> TextMap;

static TextMap gTextMap;
static unsigned int gTextMapSerial = 0;
static size_t gTextMapLimit = TEXT_MAP_MAX_SIZE;

// The largest distance between the first and the last pixel of one entry.
static uintptr_t gTextMapMaxSpan = 0;

static bool gTextMapIsPaused = false;
static bool gTextMapIsTyping = false;
static bool gTextMapIsPermanent = false;
static unsigned int gTextMapLayer = 0;

static unsigned char* gTextMapBuffer = NULL;
static int gTextMapBufferPitch;
static int gTextMapBufferWidth;
static int gTextMapBufferHeight;
static std::vector<unsigned char> gTextMapBefore;

// Finds position of the entry relative to the area, returns `false` if they do
// not intersect.
static bool findPosition(uintptr_t address, const TextMapEntry& entry, uintptr_t area, int width, int height, int* xPtr, int* yPtr)
{
    intptr_t delta = (intptr_t)(address - area);
    intptr_t y = delta >= 0 ? delta / entry.pitch : -((-delta + entry.pitch - 1) / entry.pitch);
    intptr_t x = delta - y * entry.pitch;

    // Rows never continue from the right edge of a picture to the left one.
    if (x + entry.width > entry.pitch) {
        x -= entry.pitch;
        y += 1;
    }

    if (x >= width || x + entry.width <= 0 || y >= height || y + entry.height <= 0) {
        return false;
    }

    *xPtr = (int)x;
    *yPtr = (int)y;
    return true;
}

// Most of texts are in temporary buffers which are long gone. But a window can
// stay for hours, and its texts are drawn only once.
static void forgetOldTexts()
{
    std::vector<std::pair<uintptr_t, uintptr_t>> buffers;
    win_get_all_buffers(buffers);
    if (gSdlSurface != NULL) {
        uintptr_t start = (uintptr_t)gSdlSurface->pixels;
        buffers.push_back(std::make_pair(start, start + (uintptr_t)gSdlSurface->pitch * gSdlSurface->h));
    }

    size_t total = gTextMap.size();
    std::vector<TextMap::iterator> old[2];
    for (TextMap::iterator it = gTextMap.begin(); it != gTextMap.end(); ++it) {
        uintptr_t start = it->first;
        uintptr_t end = start + (uintptr_t)it->second.pitch * it->second.height;
        bool isUsed = it->second.isPermanent;
        for (size_t index = 0; index < buffers.size() && !isUsed; index++) {
            isUsed = start < buffers[index].second && end > buffers[index].first;
        }
        if (!isUsed) {
            old[it->second.isLabel ? 1 : 0].push_back(it);
        }
    }

    for (int kind = 0; kind < 2; kind++) {
        size_t keep = kind == 0 ? TEXT_MAP_KEEP_TEXTS : TEXT_MAP_KEEP_LABELS;
        if (old[kind].size() <= keep) {
            continue;
        }
        std::sort(old[kind].begin(), old[kind].end(), [](const TextMap::iterator& a, const TextMap::iterator& b) {
            return a->second.serial > b->second.serial;
        });
        for (size_t index = keep; index < old[kind].size(); index++) {
            gTextMap.erase(old[kind][index]);
        }
    }

    // Do not check it all the time if everything is in use.
    gTextMapLimit = std::max(gTextMap.size() * 3 / 2, (size_t)TEXT_MAP_MAX_SIZE);

    // Has to be the last one, a debug window draws its own texts.
    debug_printf("texts: %d forgotten, %d left, %d of them are in use\n",
        (int)(total - gTextMap.size()),
        (int)gTextMap.size(),
        (int)(total - old[0].size() - old[1].size()));
}

static void addEntry(uintptr_t address, const TextMapEntry& entry)
{
    gTextMapMaxSpan = std::max(gTextMapMaxSpan, (uintptr_t)entry.pitch * entry.height);
    TextMap::iterator it = gTextMap.insert(std::make_pair(address, entry));
    it->second.serial = gTextMapSerial++;

    if (gTextMap.size() > gTextMapLimit) {
        forgetOldTexts();
    }
}

static TextMap::iterator firstEntry(uintptr_t area)
{
    return gTextMap.lower_bound(area > gTextMapMaxSpan ? area - gTextMapMaxSpan : 0);
}

static unsigned char getLost(const TextMapEntry& entry, int offset)
{
    return entry.lost != NULL ? (*entry.lost)[offset] : LOST_NONE;
}

static bool isLost(const TextMapEntry& entry, int offset)
{
    return getLost(entry, offset) != LOST_NONE;
}

static void setLost(TextMapEntry* entry, int offset, unsigned char value)
{
    if (getLost(*entry, offset) == value) {
        return;
    }

    if (entry->lost == NULL) {
        entry->lost = std::make_shared<std::vector<unsigned char>>(entry->width * entry->height, 0);
    } else if (entry->lost.use_count() > 1) {
        // Copies of this text on other places are not changed.
        entry->lost = std::make_shared<std::vector<unsigned char>>(*(entry->lost));
    }
    (*entry->lost)[offset] = value;
}

static bool hasVisiblePixels(const TextMapEntry& entry)
{
    for (int offset = 0; offset < entry.width * entry.height; offset++) {
        if ((*entry.after)[offset] != (*entry.before)[offset] && getLost(entry, offset) != LOST_GONE) {
            return true;
        }
    }
    return false;
}

// Replaces texts in the copy of some area with what was under them. `layouts`
// are texts to replace, `NULL` means all of them.
static void eraseTexts(const unsigned char* buf, int pitch, int width, int height, std::vector<unsigned char>& pixels, const std::vector<const TextMapLayout*>* layouts)
{
    uintptr_t area = (uintptr_t)buf;
    uintptr_t end = area + (uintptr_t)pitch * height;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end; ++it) {
        const TextMapEntry& entry = it->second;
        int x;
        int y;
        if (entry.pitch != pitch || !findPosition(it->first, entry, area, width, height, &x, &y)) {
            continue;
        }
        if (layouts != NULL && std::find(layouts->begin(), layouts->end(), entry.layout.get()) == layouts->end()) {
            continue;
        }

        const std::vector<unsigned char>& after = *(entry.after);
        const std::vector<unsigned char>& before = *(entry.before);
        for (int row = std::max(y, 0); row < std::min(y + entry.height, height); row++) {
            for (int column = std::max(x, 0); column < std::min(x + entry.width, width); column++) {
                int offset = entry.width * (row - y) + column - x;
                unsigned char* pixel = &(pixels[width * row + column]);
                if (after[offset] != before[offset] && *pixel == after[offset] && !isLost(entry, offset)) {
                    *pixel = before[offset];
                }
            }
        }
    }
}

static void removeEntries(const unsigned char* buf, int pitch, int width, int height)
{
    uintptr_t area = (uintptr_t)buf;
    uintptr_t end = area + (uintptr_t)pitch * height;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end;) {
        int x;
        int y;
        if (it->second.pitch == pitch
            && findPosition(it->first, it->second, area, width, height, &x, &y)
            && x >= 0 && y >= 0 && x + it->second.width <= width && y + it->second.height <= height) {
            it = gTextMap.erase(it);
        } else {
            ++it;
        }
    }
}

// Something else is drawn over this area. A text can be covered only partially,
// and what is left of it can look like a part of the new text: there are digits
// which take one column more than the place where they are drawn.
//
// `mask` has 0 where nothing is changed, `NULL` when the whole area is changed.
static void loseArea(const unsigned char* buf, int pitch, int width, int height, const unsigned char* mask, int maskPitch, unsigned char value)
{
    uintptr_t area = (uintptr_t)buf;
    uintptr_t end = area + (uintptr_t)pitch * height;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end;) {
        TextMapEntry* entry = &(it->second);
        int x;
        int y;
        if (entry->pitch != pitch || !findPosition(it->first, *entry, area, width, height, &x, &y)) {
            ++it;
            continue;
        }

        bool isChanged = false;
        for (int row = std::max(y, 0); row < std::min(y + entry->height, height); row++) {
            for (int column = std::max(x, 0); column < std::min(x + entry->width, width); column++) {
                if (mask == NULL || mask[maskPitch * row + column] != 0) {
                    setLost(entry, entry->width * (row - y) + column - x, value);
                    isChanged = true;
                }
            }
        }

        if (isChanged && !hasVisiblePixels(*entry)) {
            it = gTextMap.erase(it);
        } else {
            ++it;
        }
    }
}

void textMapBegin(unsigned char* buf, int pitch, int width, int height)
{
    gTextMapBuffer = NULL;
    if (width <= 0 || height <= 0 || width > pitch) {
        return;
    }

    gTextMapBefore.resize(width * height);
    for (int y = 0; y < height; y++) {
        memcpy(&(gTextMapBefore[width * y]), buf + pitch * y, width);
    }

    // The same text can be drawn again with other color.
    eraseTexts(buf, pitch, width, height, gTextMapBefore, NULL);

    gTextMapBuffer = buf;
    gTextMapBufferPitch = pitch;
    gTextMapBufferWidth = width;
    gTextMapBufferHeight = height;
}

void textMapEnd(const TextMapLayout& layout)
{
    if (gTextMapBuffer == NULL) {
        return;
    }

    unsigned char* buf = gTextMapBuffer;
    gTextMapBuffer = NULL;
    if (layout.words.empty()) {
        return;
    }

    TextMapEntry entry;
    entry.pitch = gTextMapBufferPitch;
    entry.width = gTextMapBufferWidth;
    entry.height = gTextMapBufferHeight;
    entry.originX = 0;
    entry.originY = 0;
    entry.serial = 0;
    entry.isLabel = false;
    entry.isPermanent = gTextMapIsPermanent;
    entry.layer = ++gTextMapLayer;
    entry.layout = std::make_shared<TextMapLayout>(layout);
    entry.before = std::make_shared<std::vector<unsigned char>>(gTextMapBefore);
    entry.after = std::make_shared<std::vector<unsigned char>>(entry.width * entry.height);
    for (int y = 0; y < entry.height; y++) {
        memcpy(&((*entry.after)[entry.width * y]), buf + entry.pitch * y, entry.width);
    }

    removeEntries(buf, entry.pitch, entry.width, entry.height);

    std::vector<unsigned char> mask(entry.width * entry.height);
    for (size_t offset = 0; offset < mask.size(); offset++) {
        mask[offset] = (*entry.after)[offset] != (*entry.before)[offset] ? 1 : 0;
    }
    loseArea(buf, entry.pitch, entry.width, entry.height, mask.data(), entry.width, LOST_GONE);

    addEntry((uintptr_t)buf, entry);
}

void textMapAdd(const unsigned char* buf, int pitch, int width, int height, const std::shared_ptr<TextMapLayout>& layout, const std::shared_ptr<std::vector<unsigned char>>& after, const std::shared_ptr<std::vector<unsigned char>>& before)
{
    if (width > pitch) {
        return;
    }

    uintptr_t address = (uintptr_t)buf;
    for (TextMap::iterator it = gTextMap.lower_bound(address); it != gTextMap.end() && it->first == address; ++it) {
        if (it->second.pitch == pitch && it->second.layout == layout) {
            return;
        }
    }

    TextMapEntry entry;
    entry.pitch = pitch;
    entry.width = width;
    entry.height = height;
    entry.originX = 0;
    entry.originY = 0;
    entry.serial = 0;
    entry.isLabel = true;
    entry.layout = layout;
    entry.after = after;
    entry.before = before;
    addEntry(address, entry);
}

// Position of the pixel in its row, -1 if the buffer is unknown.
static int findColumn(const unsigned char* buf, int pitch)
{
    uintptr_t address = (uintptr_t)buf;
    if (gSdlSurface != NULL) {
        uintptr_t start = (uintptr_t)gSdlSurface->pixels;
        if (address >= start && address < start + (uintptr_t)gSdlSurface->pitch * gSdlSurface->h) {
            return (int)((address - start) % pitch);
        }
    }

    std::vector<std::pair<uintptr_t, uintptr_t>> buffers;
    win_get_all_buffers(buffers);
    for (size_t index = 0; index < buffers.size(); index++) {
        if (address >= buffers[index].first && address < buffers[index].second) {
            return (int)((address - buffers[index].first) % pitch);
        }
    }
    return -1;
}

static void cropEntry(TextMapEntry* entry, int width)
{
    std::shared_ptr<std::vector<unsigned char>>* pictures[] = { &(entry->after), &(entry->before), &(entry->lost) };
    for (int index = 0; index < 3; index++) {
        if (*(pictures[index]) == NULL) {
            continue;
        }
        std::shared_ptr<std::vector<unsigned char>> cropped = std::make_shared<std::vector<unsigned char>>(width * entry->height);
        for (int row = 0; row < entry->height; row++) {
            memcpy(cropped->data() + width * row, (*(pictures[index]))->data() + entry->width * row, width);
        }
        *(pictures[index]) = cropped;
    }
    entry->width = width;
    entry->isCropped = true;
}

// Only a part of the text is drawn again. Returns `true` when there are texts
// over it in this area.
static bool isBelowOthers(TextMap::iterator text, const unsigned char* buf, int pitch, int width, int height)
{
    uintptr_t area = (uintptr_t)buf;
    uintptr_t end = area + (uintptr_t)pitch * height;
    int x;
    int y;
    if (!findPosition(text->first, text->second, area, width, height, &x, &y)) {
        return false;
    }

    int left = std::max(x, 0);
    int top = std::max(y, 0);
    int right = std::min(x + text->second.width, width);
    int bottom = std::min(y + text->second.height, height);
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end; ++it) {
        int otherX;
        int otherY;
        if (it != text && it->second.pitch == pitch && it->second.layer > text->second.layer
            && findPosition(it->first, it->second, area, width, height, &otherX, &otherY)
            && otherX < right && otherX + it->second.width > left && otherY < bottom && otherY + it->second.height > top) {
            return true;
        }
    }
    return false;
}

void textMapCopy(const unsigned char* src, int srcPitch, int width, int height, const unsigned char* dest, int destPitch, bool transparent)
{
    if (gTextMap.empty() || gTextMapIsPaused || width <= 0 || height <= 0) {
        return;
    }

    struct Found {
        uintptr_t address;
        int x;
        int y;
        TextMapEntry entry;
    };
    static std::vector<Found> found;
    found.clear();

    uintptr_t area = (uintptr_t)src;
    uintptr_t end = area + (uintptr_t)srcPitch * height;
    // The picture is scrolled, texts are not on the old place anymore.
    bool isMoved = !transparent && srcPitch == destPitch && (uintptr_t)dest < end && (uintptr_t)dest + (uintptr_t)destPitch * height > area;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end;) {
        const TextMapEntry& entry = it->second;
        Found item;
        if (entry.pitch != srcPitch || !findPosition(it->first, entry, area, width, height, &(item.x), &(item.y))) {
            ++it;
            continue;
        }

        // Something else can be there already.
        int total = 0;
        int same = 0;
        for (int row = std::max(-item.y, 0); row < std::min(entry.height, height - item.y); row++) {
            const unsigned char* pixels = src + srcPitch * (item.y + row);
            for (int column = std::max(-item.x, 0); column < std::min(entry.width, width - item.x); column++) {
                int offset = entry.width * row + column;
                if ((*entry.after)[offset] != (*entry.before)[offset]) {
                    total++;
                    unsigned char lost = getLost(entry, offset);
                    same += lost == LOST_BELOW || (lost == LOST_NONE && pixels[item.x + column] == (*entry.after)[offset]) ? 1 : 0;
                }
            }
        }
        if (item.x >= 0 && item.y >= 0 && item.x + entry.width <= width && item.y + entry.height <= height) {
            if (same * 4 < total || total == 0) {
                it = gTextMap.erase(it);
                continue;
            }
        } else if (same == 0) {
            // Only an empty edge of this text is copied.
            ++it;
            continue;
        }

        item.entry = entry;
        found.push_back(item);
        if (isMoved) {
            it = gTextMap.erase(it);
        } else {
            it->second.serial = gTextMapSerial++;
            ++it;
        }
    }

    std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) {
        return a.entry.layer < b.entry.layer;
    });

    std::vector<unsigned char> below;
    if (transparent && !found.empty()) {
        below.resize(width * height);
        for (int y = 0; y < height; y++) {
            memcpy(&(below[width * y]), dest + destPitch * y, width);
        }
        // Other texts stay, they are still there under the new one.
        std::vector<const TextMapLayout*> layouts;
        for (size_t index = 0; index < found.size(); index++) {
            layouts.push_back(found[index].entry.layout.get());
        }
        eraseTexts(dest, destPitch, width, height, below, &layouts);
    }

    if (!transparent) {
        removeEntries(dest, destPitch, width, height);
        loseArea(dest, destPitch, width, height, NULL, 0, LOST_GONE);
    } else {
        loseArea(dest, destPitch, width, height, src, srcPitch, found.empty() ? LOST_GONE : LOST_BELOW);
    }

    for (size_t index = 0; index < found.size(); index++) {
        Found* item = &(found[index]);
        TextMapEntry* entry = &(item->entry);
        if (entry->width > destPitch) {
            continue;
        }

        if (item->x + entry->width > width) {
            // Rows of a text never continue on the other side of the window.
            int column = findColumn(dest, destPitch);
            if (column >= 0 && column + item->x + entry->width > destPitch) {
                cropEntry(entry, destPitch - column - item->x);
            }
        }

        item->address = (uintptr_t)dest + (intptr_t)destPitch * item->y + item->x;
        entry->pitch = destPitch;
        entry->isLabel = false;
        entry->isPermanent = false;

        // Only a part of this text can be copied, like when the mouse cursor
        // moves over it.
        TextMap::iterator existing = gTextMap.lower_bound(item->address);
        while (existing != gTextMap.end() && existing->first == item->address
            && (existing->second.layout != entry->layout || existing->second.pitch != destPitch || existing->second.width != entry->width)) {
            ++existing;
        }
        if (existing != gTextMap.end() && existing->first != item->address) {
            existing = gTextMap.end();
        }

        // Remember which pixels are really there.
        std::shared_ptr<std::vector<unsigned char>> lost = entry->lost;
        bool isWhole = item->x >= 0 && item->y >= 0 && item->x + entry->width <= width && item->y + entry->height <= height;
        if (!isWhole || existing != gTextMap.end()) {
            TextMapEntry place = existing != gTextMap.end() ? existing->second : *entry;
            for (int row = 0; row < entry->height; row++) {
                int y = item->y + row;
                for (int column = 0; column < entry->width; column++) {
                    int x = item->x + column;
                    int offset = entry->width * row + column;
                    if (x < 0 || x >= width || y < 0 || y >= height) {
                        if (existing == gTextMap.end()) {
                            setLost(&place, offset, LOST_GONE);
                        }
                    } else if (!transparent || src[srcPitch * y + x] != 0) {
                        setLost(&place, offset, getLost(*entry, offset));
                    }
                }
            }
            lost = place.lost;
            if (lost != NULL && std::count(lost->begin(), lost->end(), LOST_NONE) == (ptrdiff_t)lost->size()) {
                lost.reset();
            }
        }

        if (!transparent) {
            if (existing == gTextMap.end()) {
                entry->lost = lost;
                addEntry(item->address, *entry);
            } else {
                if (existing->second.after != entry->after || existing->second.before != entry->before) {
                    // Something could move behind the text.
                    std::shared_ptr<std::vector<unsigned char>> after = std::make_shared<std::vector<unsigned char>>(*(existing->second.after));
                    std::shared_ptr<std::vector<unsigned char>> before = std::make_shared<std::vector<unsigned char>>(*(existing->second.before));
                    int left = std::max(-item->x, 0);
                    int right = std::min(entry->width, width - item->x);
                    for (int row = std::max(-item->y, 0); row < std::min(entry->height, height - item->y); row++) {
                        int offset = entry->width * row + left;
                        memcpy(&((*after)[offset]), &((*entry->after)[offset]), right - left);
                        memcpy(&((*before)[offset]), &((*entry->before)[offset]), right - left);
                    }
                    existing->second.after = after;
                    existing->second.before = before;
                }
                existing->second.lost = lost;
                existing->second.layer = entry->layer;
            }
            continue;
        }

        const TextMapEntry* base = existing != gTextMap.end() ? &(existing->second) : entry;
        std::shared_ptr<std::vector<unsigned char>> after = std::make_shared<std::vector<unsigned char>>(*(base->after));
        std::shared_ptr<std::vector<unsigned char>> before = std::make_shared<std::vector<unsigned char>>(*(base->before));
        for (int row = std::max(-item->y, 0); row < std::min(entry->height, height - item->y); row++) {
            for (int column = std::max(-item->x, 0); column < std::min(entry->width, width - item->x); column++) {
                int offset = entry->width * row + column;
                unsigned char under = below[width * (item->y + row) + item->x + column];
                unsigned char color = (*entry->after)[offset];
                (*after)[offset] = color != 0 ? color : under;
                color = (*entry->before)[offset];
                (*before)[offset] = color != 0 ? color : under;
            }
        }
        entry->after = after;
        entry->before = before;
        entry->lost = lost;
        if (existing == gTextMap.end() || isWhole || isBelowOthers(existing, dest, destPitch, width, height)) {
            entry->layer = ++gTextMapLayer;
        } else {
            entry->layer = existing->second.layer;
        }
        if (existing != gTextMap.end()) {
            gTextMap.erase(existing);
        }
        addEntry(item->address, *entry);
    }
    found.clear();
}

void textMapRecolor(const unsigned char* src, int pitch, int width, int height, const unsigned char* dest, const unsigned char* colors)
{
    textMapErase(dest, width, height, pitch);

    uintptr_t area = (uintptr_t)src;
    uintptr_t end = area + (uintptr_t)pitch * height;
    std::vector<std::pair<uintptr_t, TextMapEntry>> found;
    for (TextMap::iterator it = gTextMap.lower_bound(area); it != gTextMap.end() && it->first < end; ++it) {
        if (it->second.pitch == pitch) {
            found.push_back(*it);
        }
    }

    for (size_t index = 0; index < found.size(); index++) {
        TextMapEntry* entry = &(found[index].second);
        std::shared_ptr<std::vector<unsigned char>> after = std::make_shared<std::vector<unsigned char>>(*(entry->after));
        std::shared_ptr<std::vector<unsigned char>> before = std::make_shared<std::vector<unsigned char>>(*(entry->before));
        for (size_t offset = 0; offset < after->size(); offset++) {
            (*after)[offset] = colors[(*after)[offset]];
            (*before)[offset] = colors[(*before)[offset]];
        }
        textMapAdd(dest + (found[index].first - area), pitch, entry->width, entry->height, std::const_pointer_cast<TextMapLayout>(entry->layout), after, before);
    }
}

static std::string joinWords(const TextMapLayout& layout)
{
    std::string text;
    for (size_t index = 0; index < layout.words.size(); index++) {
        text += (index != 0 ? " " : "") + layout.words[index].text;
    }
    return text;
}

std::string textMapFindOverlap(const unsigned char* buf, int pitch, const TextMapLayout& layout)
{
    std::string text = joinWords(layout);
    uintptr_t area = (uintptr_t)buf;
    uintptr_t end = area + (uintptr_t)pitch * layout.bottom;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end; ++it) {
        const TextMapEntry& entry = it->second;
        if (entry.pitch != pitch) {
            continue;
        }

        long distance = (long)(it->first - area);
        long y = distance >= 0 ? (distance + pitch / 2) / pitch : -((-distance + pitch / 2) / pitch);
        long x = distance - y * pitch;

        // Colors of the text are changed.
        if (labs(x) <= 1 && labs(y) <= 1 && joinWords(*entry.layout) == text) {
            continue;
        }

        int top = std::max((int)y + entry.originY + entry.layout->top, layout.top);
        int bottom = std::min((int)y + entry.originY + entry.layout->bottom, layout.bottom);
        for (size_t old = 0; old < entry.layout->words.size() && bottom - top >= 2; old++) {
            int oldLeft = (int)x + entry.originX + entry.layout->words[old].left;
            int oldRight = oldLeft + entry.layout->words[old].width;
            for (size_t index = 0; index < layout.words.size(); index++) {
                int left = std::max(oldLeft, layout.words[index].left);
                int right = std::min(oldRight, layout.words[index].left + layout.words[index].width);
                if (right - left < 2) {
                    continue;
                }

                // What is left of the old text there.
                int ink = 0;
                for (int row = top; row < bottom; row++) {
                    for (int column = left; column < right; column++) {
                        int entryRow = row - (int)y;
                        int entryColumn = column - (int)x;
                        if (entryRow < 0 || entryRow >= entry.height || entryColumn < 0 || entryColumn >= entry.width) {
                            continue;
                        }
                        int offset = entry.width * entryRow + entryColumn;
                        if ((*entry.after)[offset] != (*entry.before)[offset]
                            && !isLost(entry, offset)
                            && buf[pitch * row + column] == (*entry.after)[offset]) {
                            ink++;
                        }
                    }
                }
                if (ink >= 3) {
                    return joinWords(*entry.layout);
                }
            }
        }
    }
    return std::string();
}

int textMapGetCount(const unsigned char* buf, size_t size)
{
    uintptr_t area = (uintptr_t)buf;
    return (int)std::distance(gTextMap.lower_bound(area), gTextMap.lower_bound(area + size));
}

int textMapGetPile()
{
    int most = 0;
    int count = 0;
    uintptr_t address = 0;
    for (TextMap::iterator it = gTextMap.begin(); it != gTextMap.end(); ++it) {
        count = it->first == address ? count + 1 : 1;
        address = it->first;
        most = std::max(most, count);
    }
    return most;
}

void textMapSetTyping(bool isTyping)
{
    gTextMapIsTyping = isTyping;
}

bool textMapIsTyping()
{
    return gTextMapIsTyping;
}

void textMapSetPermanent(bool isPermanent)
{
    gTextMapIsPermanent = isPermanent;
}

void textMapPause(bool isPaused)
{
    gTextMapIsPaused = isPaused;
}

void textMapErase(const unsigned char* buf, int width, int height, int pitch)
{
    if (!gTextMap.empty()) {
        removeEntries(buf, pitch, width, height);
        loseArea(buf, pitch, width, height, NULL, 0, LOST_GONE);
    }
}

void textMapForget(const void* data, size_t size)
{
    // Sounds use memory in their own thread, there are no texts in it.
    static const SDL_threadID mainThread = SDL_ThreadID();
    if (SDL_ThreadID() != mainThread || gTextMap.empty()) {
        return;
    }

    uintptr_t area = (uintptr_t)data;
    gTextMap.erase(gTextMap.lower_bound(area), gTextMap.lower_bound(area + size));
}

void textMapOutline(const unsigned char* buf, int width, int height, int pitch)
{
    if (gTextMap.empty()) {
        return;
    }

    std::vector<std::pair<uintptr_t, TextMapEntry>> entries;
    uintptr_t area = (uintptr_t)buf;
    uintptr_t end = area + (uintptr_t)pitch * height;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end;) {
        int x;
        int y;
        if (it->second.pitch != pitch
            || !findPosition(it->first, it->second, area, width, height, &x, &y)
            || x < 0 || y < 0 || x + it->second.width > width || y + it->second.height > height) {
            ++it;
            continue;
        }

        // The outline is one pixel wide.
        TextMapEntry entry = it->second;
        int left = std::min(x, 1);
        int top = std::min(y, 1);
        int right = std::min(width - x - entry.width, 1);
        int bottom = std::min(height - y - entry.height, 1);
        entry.width += left + right;
        entry.height += top + bottom;
        entry.originX += left;
        entry.originY += top;

        TextMapLayout layout = *(entry.layout);
        layout.outline = true;
        entry.layout = std::make_shared<TextMapLayout>(layout);
        entry.after = std::make_shared<std::vector<unsigned char>>(entry.width * entry.height);
        entry.before = std::make_shared<std::vector<unsigned char>>(entry.width * entry.height, 0);
        entry.lost.reset();
        for (int row = 0; row < entry.height; row++) {
            memcpy(&((*entry.after)[entry.width * row]), buf + pitch * (y - top + row) + x - left, entry.width);
        }
        entries.push_back(std::make_pair(it->first - pitch * top - left, entry));
        it = gTextMap.erase(it);
    }

    for (size_t index = 0; index < entries.size(); index++) {
        addEntry(entries[index].first, entries[index].second);
    }
}

// Most of the word is covered with a window, or it is behind the edge of the
// screen. The rest is a straight piece of the word. Pixels which are the same by
// chance do not look like that. `isVisible` has all pixels of the word.
static bool isEdgeVisible(const TextMapEntry& entry, const std::vector<unsigned char>& isVisible, int left, int right, int othersChanged, bool isOutside)
{
    int columns = right - left;
    int firstColumn = columns;
    int lastColumn = -1;
    int firstRow = entry.height;
    int lastRow = -1;
    for (int row = 0; row < entry.height; row++) {
        for (int column = 0; column < columns; column++) {
            if (isVisible[columns * row + column] == 0) {
                firstColumn = std::min(firstColumn, column);
                lastColumn = std::max(lastColumn, column);
                firstRow = std::min(firstRow, row);
                lastRow = row;
            }
        }
    }

    // One row can be the same by chance, two of them can not.
    int edge = std::max(std::max(firstColumn, columns - lastColumn - 1), std::max(firstRow, entry.height - lastRow - 1));
    if (edge < (isOutside ? 1 : 2)) {
        return false;
    }

    int visible = 0;
    int covered = 0;
    for (int row = 0; row < entry.height; row++) {
        for (int column = 0; column < columns; column++) {
            int offset = entry.width * row + left + column;
            bool isText = (*entry.after)[offset] != (*entry.before)[offset];
            bool isInside = row >= firstRow && row <= lastRow && column >= firstColumn && column <= lastColumn;
            if (isText && !isInside) visible++;
            if (!isText && isInside) covered++;
        }
    }

    // Another text at the same place would leave the background as it is.
    return visible >= 2 && othersChanged * 2 >= covered;
}

// Pixels of something else can have the same color as the text by chance.
static void removeLonelyPixels(std::vector<unsigned char>& isVisible, int columns, int rows)
{
    for (int row = 0; row < rows; row++) {
        unsigned char* pixels = &(isVisible[columns * row]);
        for (int start = 0; start < columns;) {
            int end = start;
            while (end < columns && pixels[end] == pixels[start]) end++;
            if (pixels[start] != 0 && start > 0 && end < columns && end - start < 3) {
                memset(pixels + start, 0, end - start);
            }
            start = end;
        }
    }
}

// `origin` is the first pixel of the word.
static void findParts(const std::vector<unsigned char>& isVisible, int columns, int rows, int originX, int originY, bool isCropped, std::vector<TextMapPart>& parts)
{
    size_t previousStart = 0;
    size_t previousEnd = 0;
    for (int row = originY; row < rows; row++) {
        const unsigned char* pixels = &(isVisible[columns * row]);
        size_t rowStart = parts.size();
        for (int start = 0; start < columns;) {
            int end = start;
            while (end < columns && pixels[end] == pixels[start]) end++;
            if (pixels[start] != 0) {
                TextMapPart part;
                part.left = start == 0 ? -TEXT_MAP_OPEN : start - originX;
                part.right = end == columns && !isCropped ? TEXT_MAP_OPEN : end - originX;
                part.top = row == originY ? -TEXT_MAP_OPEN : row - originY;
                part.bottom = row + 1 == rows ? TEXT_MAP_OPEN : row + 1 - originY;
                parts.push_back(part);
            }
            start = end;
        }

        // Usually rows are the same.
        bool isSame = previousEnd > previousStart && parts.size() - rowStart == previousEnd - previousStart;
        for (size_t index = 0; isSame && index < previousEnd - previousStart; index++) {
            const TextMapPart& above = parts[previousStart + index];
            const TextMapPart& part = parts[rowStart + index];
            isSame = above.left == part.left && above.right == part.right;
        }
        if (isSame) {
            for (size_t index = previousStart; index < previousEnd; index++) {
                parts[index].bottom = row + 1 == rows ? TEXT_MAP_OPEN : row + 1 - originY;
            }
            parts.resize(rowStart);
        } else {
            previousStart = rowStart;
            previousEnd = parts.size();
        }
    }
}

void textMapCollect(const unsigned char* screen, int pitch, int width, int height, std::vector<TextMapVisibleWord>& words, std::vector<TextMapPixel>& pixels)
{
    // Similarity of every word in `words` and its pixels.
    struct Candidate {
        int same;
        int total;
        size_t firstPixel;
        size_t lastPixel;
    };
    std::vector<Candidate> candidates;
    static std::vector<unsigned char> isVisible;

    struct Text {
        const TextMapEntry* entry;
        int x;
        int y;
    };
    static std::vector<Text> texts;
    texts.clear();

    bool hasLayers = false;
    uintptr_t area = (uintptr_t)screen;
    uintptr_t end = area + (uintptr_t)pitch * height;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end; ++it) {
        Text text;
        text.entry = &(it->second);
        if (text.entry->pitch != pitch || !findPosition(it->first, *(text.entry), area, width, height, &(text.x), &(text.y))) {
            continue;
        }
        for (size_t index = 0; index < texts.size() && !hasLayers; index++) {
            const Text& other = texts[index];
            hasLayers = text.x < other.x + other.entry->width && other.x < text.x + text.entry->width
                && text.y < other.y + other.entry->height && other.y < text.y + text.entry->height;
        }
        texts.push_back(text);
    }

    // Texts can be over other texts, like when two people talk at once. The top
    // one goes first, then the screen looks as if it was never there.
    static std::vector<unsigned char> rest;
    static std::vector<unsigned char> isRestored;
    if (hasLayers) {
        std::stable_sort(texts.begin(), texts.end(), [](const Text& a, const Text& b) {
            return a.entry->layer > b.entry->layer;
        });
        rest.assign(screen, screen + pitch * height);
        isRestored.assign(pitch * height, 0);
    }

    for (size_t textIndex = 0; textIndex < texts.size(); textIndex++) {
        const TextMapEntry& entry = *(texts[textIndex].entry);
        int entryX = texts[textIndex].x;
        int entryY = texts[textIndex].y;

        const TextMapLayout& layout = *(entry.layout);
        for (int index = layout.underline > 0 ? -1 : 0; index < (int)layout.words.size(); index++) {
            // Letters and their outline.
            int left = entry.originX + (index < 0 ? 0 : layout.words[index].left - 1);
            int right = left + (index < 0 ? layout.underline : layout.words[index].width + 2);
            if (index >= 0 && layout.words.size() == 1) {
                // The new label can be narrower than the old one.
                left = 0;
                right = entry.width;
            }
            left = std::max(left, 0);
            int fullRight = right;
            right = std::min(right, entry.width);
            if (left >= right) {
                continue;
            }

            // There are places which copy pixels on their own, so nobody knows
            // that a text is back. It is really there when nothing is different.
            bool isExact = entry.lost != NULL;
            for (int row = 0; row < entry.height && isExact; row++) {
                int y = entryY + row;
                for (int column = left; column < right && isExact; column++) {
                    int x = entryX + column;
                    isExact = x >= 0 && x < width && y >= 0 && y < height && screen[pitch * y + x] == (*entry.after)[entry.width * row + column];
                }
            }

            int total = 0;
            int same = 0;
            int others = 0;
            int othersChanged = 0;
            int columns = right - left;
            isVisible.assign(columns * entry.height, 0);
            for (int row = 0; row < entry.height; row++) {
                int y = entryY + row;
                for (int column = left; column < right; column++) {
                    int x = entryX + column;
                    int offset = entry.width * row + column;
                    unsigned char after = (*entry.after)[offset];
                    bool isText = after != (*entry.before)[offset];
                    bool isSame = false;
                    if (x >= 0 && x < width && y >= 0 && y < height) {
                        isSame = (screen[pitch * y + x] == after && (isExact || !isLost(entry, offset)))
                            || (hasLayers && isRestored[pitch * y + x] != 0 && rest[pitch * y + x] == after);
                    }
                    if (isText) {
                        total++;
                        same += isSame ? 1 : 0;
                    } else {
                        others++;
                        othersChanged += isSame ? 0 : 1;
                    }
                    isVisible[columns * row + column - left] = isSame ? 1 : 0;
                }
            }

            if (total == 0) {
                continue;
            }
            bool isOutside = entryX < 0 || entryY < 0 || entryX + entry.width > width || entryY + entry.height > height;
            if (same * 10 < total * 3 && !isEdgeVisible(entry, isVisible, left, right, othersChanged, isOutside)) {
                continue;
            }

            Candidate candidate = { same, total, pixels.size(), 0 };
            bool isWhole = same == total && (othersChanged == 0 || othersChanged * 5 > others * 2);
            if (!isWhole) {
                removeLonelyPixels(isVisible, columns, entry.height);
            }
            for (int row = 0; row < entry.height; row++) {
                int y = entryY + row;
                for (int column = left; column < right; column++) {
                    int offset = entry.width * row + column;
                    unsigned char before = (*entry.before)[offset];
                    int x = entryX + column;
                    if (x < 0 || x >= width || y < 0 || y >= height || (!isWhole && isVisible[columns * row + column - left] == 0)) {
                        continue;
                    }

                    if ((*entry.after)[offset] != before) {
                        TextMapPixel pixel = { pitch * y + x, before };
                        pixels.push_back(pixel);
                        if (hasLayers) {
                            rest[pixel.offset] = before;
                        }
                    }
                    if (hasLayers) {
                        // The color can be the same as of the text below.
                        isRestored[pitch * y + x] = 1;
                    }
                }
            }

            // Nothing is drawn behind the edge of the window.
            bool isCropped = entry.isCropped && fullRight > entry.width && entryX + entry.width < width;

            TextMapVisibleWord word;
            word.layout = entry.layout;
            word.word = index;
            word.x = entryX + entry.originX + (index < 0 ? 0 : layout.words[index].left);
            word.y = entryY + entry.originY;
            word.width = index < 0 ? layout.underline : layout.words[index].width;
            word.height = entry.height - entry.originY;
            if (!isWhole || isCropped) {
                if (isWhole) {
                    std::fill(isVisible.begin(), isVisible.end(), 1);
                }
                findParts(isVisible, columns, entry.height, entry.originX + (index < 0 ? 0 : layout.words[index].left) - left, entry.originY, isCropped, word.parts);
            }
            words.push_back(word);
            candidate.lastPixel = pixels.size();
            candidates.push_back(candidate);
        }
    }

    // The same text can be found several times when it was moved by a few pixels
    // and only one of these places is right.
    std::map<std::pair<const TextMapLayout*, int>, size_t> best;
    std::vector<bool> isRemoved(words.size(), false);
    bool hasRemoved = false;
    for (size_t index = 0; index < words.size(); index++) {
        const TextMapVisibleWord& word = words[index];
        std::pair<const TextMapLayout*, int> key(word.layout.get(), word.word);
        std::map<std::pair<const TextMapLayout*, int>, size_t>::iterator it = best.find(key);
        if (it == best.end()) {
            best[key] = index;
            continue;
        }

        const TextMapVisibleWord& other = words[it->second];
        if (word.x >= other.x + other.width || word.x + word.width <= other.x || word.y >= other.y + other.height || word.y + word.height <= other.y) {
            continue;
        }

        const Candidate& first = candidates[it->second];
        const Candidate& second = candidates[index];
        hasRemoved = true;
        if ((long long)second.same * first.total > (long long)first.same * second.total) {
            isRemoved[it->second] = true;
            it->second = index;
        } else {
            isRemoved[index] = true;
        }
    }

    if (hasRemoved) {
        std::vector<TextMapVisibleWord> restWords;
        std::vector<TextMapPixel> restPixels;
        for (size_t index = 0; index < words.size(); index++) {
            if (!isRemoved[index]) {
                restWords.push_back(words[index]);
                restPixels.insert(restPixels.end(), pixels.begin() + candidates[index].firstPixel, pixels.begin() + candidates[index].lastPixel);
            }
        }
        words.swap(restWords);
        pixels.swap(restPixels);
    }

    if (hasLayers) {
        // The top one should be drawn last.
        std::reverse(words.begin(), words.end());
    }
}

#ifdef FALLOUT_SELFTEST
// Everything what is known about texts in the area.
void textMapDump(const unsigned char* screen, int pitch, int width, int height, int left, int top, int right, int bottom)
{
    uintptr_t area = (uintptr_t)screen;
    uintptr_t end = area + (uintptr_t)pitch * height;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end; ++it) {
        const TextMapEntry& entry = it->second;
        int x;
        int y;
        if (entry.pitch != pitch || !findPosition(it->first, entry, area, width, height, &x, &y)
            || x >= right || x + entry.width <= left || y >= bottom || y + entry.height <= top) {
            continue;
        }
        int total = 0;
        int same = 0;
        int lost = 0;
        for (int offset = 0; offset < entry.width * entry.height; offset++) {
            int column = x + offset % entry.width;
            int row = y + offset / entry.width;
            if ((*entry.after)[offset] == (*entry.before)[offset] || column < 0 || column >= width || row < 0 || row >= height) continue;
            total++;
            same += screen[pitch * row + column] == (*entry.after)[offset] ? 1 : 0;
            lost += isLost(entry, offset) ? 1 : 0;
        }
        std::string text;
        for (size_t index = 0; index < entry.layout->words.size(); index++) text += entry.layout->words[index].text + " ";
        fprintf(stderr, "LETTERS   %dx%d at %d,%d layer %u, %d of %d pixels, %d lost: %s\n", entry.width, entry.height, x, y, entry.layer, same, total, lost, text.c_str());
    }
}
#endif

} // namespace fallout
