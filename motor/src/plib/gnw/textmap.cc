#include "plib/gnw/textmap.h"

#include <stdint.h>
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
    // Comes from a picture, see `textMapAdd`.
    bool isLabel;
    std::shared_ptr<const TextMapLayout> layout;
    // Pixels with the text and without it. They are equal where the text did
    // not change anything.
    std::shared_ptr<std::vector<unsigned char>> after;
    std::shared_ptr<std::vector<unsigned char>> before;
};

typedef std::multimap<uintptr_t, TextMapEntry> TextMap;

static TextMap gTextMap;
static unsigned int gTextMapSerial = 0;
static size_t gTextMapLimit = TEXT_MAP_MAX_SIZE;

// The largest distance between the first and the last pixel of one entry.
static uintptr_t gTextMapMaxSpan = 0;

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
        bool isUsed = false;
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

// Replaces texts in the copy of some area with what was under them.
static void eraseTexts(const unsigned char* buf, int pitch, int width, int height, std::vector<unsigned char>& pixels)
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

        const std::vector<unsigned char>& after = *(entry.after);
        const std::vector<unsigned char>& before = *(entry.before);
        for (int row = std::max(y, 0); row < std::min(y + entry.height, height); row++) {
            for (int column = std::max(x, 0); column < std::min(x + entry.width, width); column++) {
                int offset = entry.width * (row - y) + column - x;
                unsigned char* pixel = &(pixels[width * row + column]);
                if (after[offset] != before[offset] && *pixel == after[offset]) {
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
    eraseTexts(buf, pitch, width, height, gTextMapBefore);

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
    entry.layout = std::make_shared<TextMapLayout>(layout);
    entry.before = std::make_shared<std::vector<unsigned char>>(gTextMapBefore);
    entry.after = std::make_shared<std::vector<unsigned char>>(entry.width * entry.height);
    for (int y = 0; y < entry.height; y++) {
        memcpy(&((*entry.after)[entry.width * y]), buf + entry.pitch * y, entry.width);
    }

    removeEntries(buf, entry.pitch, entry.width, entry.height);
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

void textMapCopy(const unsigned char* src, int srcPitch, int width, int height, const unsigned char* dest, int destPitch, bool transparent)
{
    if (gTextMap.empty() || width <= 0 || height <= 0) {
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

        if (item.x >= 0 && item.y >= 0 && item.x + entry.width <= width && item.y + entry.height <= height) {
            // Something else can be there already.
            int total = 0;
            int same = 0;
            for (int row = 0; row < entry.height; row++) {
                const unsigned char* pixels = src + srcPitch * (item.y + row) + item.x;
                const unsigned char* after = &((*entry.after)[entry.width * row]);
                const unsigned char* before = &((*entry.before)[entry.width * row]);
                for (int column = 0; column < entry.width; column++) {
                    if (after[column] != before[column]) {
                        total++;
                        same += pixels[column] == after[column] ? 1 : 0;
                    }
                }
            }
            if (same * 4 < total || total == 0) {
                it = gTextMap.erase(it);
                continue;
            }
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

    std::vector<unsigned char> below;
    if (transparent && !found.empty()) {
        below.resize(width * height);
        for (int y = 0; y < height; y++) {
            memcpy(&(below[width * y]), dest + destPitch * y, width);
        }
        eraseTexts(dest, destPitch, width, height, below);
    }

    if (!transparent) {
        removeEntries(dest, destPitch, width, height);
    }

    for (size_t index = 0; index < found.size(); index++) {
        Found* item = &(found[index]);
        TextMapEntry* entry = &(item->entry);
        if (entry->width > destPitch) {
            continue;
        }

        item->address = (uintptr_t)dest + (intptr_t)destPitch * item->y + item->x;
        entry->pitch = destPitch;
        entry->isLabel = false;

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

        if (!transparent) {
            if (existing == gTextMap.end()) {
                addEntry(item->address, *entry);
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
        if (existing != gTextMap.end()) {
            gTextMap.erase(existing);
        }
        addEntry(item->address, *entry);
    }
    found.clear();
}

void textMapErase(const unsigned char* buf, int width, int height, int pitch)
{
    if (!gTextMap.empty()) {
        removeEntries(buf, pitch, width, height);
    }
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

    uintptr_t area = (uintptr_t)screen;
    uintptr_t end = area + (uintptr_t)pitch * height;
    for (TextMap::iterator it = firstEntry(area); it != gTextMap.end() && it->first < end; ++it) {
        const TextMapEntry& entry = it->second;
        int entryX;
        int entryY;
        if (entry.pitch != pitch || !findPosition(it->first, entry, area, width, height, &entryX, &entryY)) {
            continue;
        }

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
            right = std::min(right, entry.width);
            if (left >= right) {
                continue;
            }

            int total = 0;
            int same = 0;
            int others = 0;
            int othersChanged = 0;
            std::vector<TextMapHole> holes(entry.height);
            for (int row = 0; row < entry.height; row++) {
                TextMapHole* hole = &(holes[row]);
                hole->left = right;
                hole->right = left;
                int y = entryY + row;
                for (int column = left; column < right; column++) {
                    int x = entryX + column;
                    int offset = entry.width * row + column;
                    unsigned char after = (*entry.after)[offset];
                    bool isText = after != (*entry.before)[offset];
                    bool isSame = x >= 0 && x < width && y >= 0 && y < height && screen[pitch * y + x] == after;
                    if (isText) {
                        total++;
                        same += isSame ? 1 : 0;
                    } else {
                        others++;
                        othersChanged += isSame ? 0 : 1;
                    }
                    if (!isSame) {
                        hole->left = std::min(hole->left, column);
                        hole->right = std::max(hole->right, column + 1);
                    }
                }
            }

            if (total == 0 || same * 10 < total * 3) {
                continue;
            }

            Candidate candidate = { same, total, pixels.size(), 0 };
            bool isWhole = same == total && (othersChanged == 0 || othersChanged * 5 > others * 2);
            for (int row = 0; row < entry.height; row++) {
                int y = entryY + row;
                for (int column = left; column < right; column++) {
                    int offset = entry.width * row + column;
                    unsigned char before = (*entry.before)[offset];
                    if ((*entry.after)[offset] == before) {
                        continue;
                    }
                    if (!isWhole && column >= holes[row].left && column < holes[row].right) {
                        continue;
                    }

                    int x = entryX + column;
                    if (x >= 0 && x < width && y >= 0 && y < height) {
                        TextMapPixel pixel = { pitch * y + x, before };
                        pixels.push_back(pixel);
                    }
                }
            }

            TextMapVisibleWord word;
            word.layout = entry.layout;
            word.word = index;
            word.x = entryX + entry.originX + (index < 0 ? 0 : layout.words[index].left);
            word.y = entryY + entry.originY;
            word.width = index < 0 ? layout.underline : layout.words[index].width;
            word.height = entry.height - entry.originY;
            if (!isWhole) {
                // Relative to the word.
                int origin = entry.originX + (index < 0 ? 0 : layout.words[index].left);
                for (int row = entry.originY; row < entry.height; row++) {
                    TextMapHole hole = { holes[row].left - origin, holes[row].right - origin };
                    word.holes.push_back(hole);
                }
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
}

} // namespace fallout
