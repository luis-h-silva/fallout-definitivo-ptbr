#include "plib/gnw/smooth.h"

#include <math.h>
#include <stdlib.h>

#include <algorithm>
#include <vector>

namespace fallout {

// Movies are 432x320 with 256 colors. Simple filters either leave steps on
// slanted lines or blur everything, and filters which follow lines turn small
// details into worms. So there are two pictures, and every place gets the one
// which suits it better:
//  - where there is a clear line: directional cubic interpolation (DCCI, by
//    D. Zhou, X. Shen and W. Dong, IET Image Processing, 2012),
//  - everywhere else: usual cubic filter.

// The picture has a border, so that filters need not check coordinates.
#define PAD 4

typedef struct Pixel {
    int c[3];
} Pixel;

static inline int luma(const Pixel& p)
{
    return (p.c[0] * 77 + p.c[1] * 150 + p.c[2] * 29) >> 8;
}

static inline int clampColor(int value)
{
    return value < 0 ? 0 : (value > 255 ? 255 : value);
}

// Chooses direction with smaller changes and interpolates along it. `a` and `b`
// are results of both directions multiplied by 16.
static inline void directional(const int a[3], const int b[3], int changesA, int changesB, Pixel* dest)
{
    if (100 * (1 + changesB) > 115 * (1 + changesA)) {
        for (int k = 0; k < 3; k++) dest->c[k] = clampColor((a[k] + 8) >> 4);
    } else if (100 * (1 + changesA) > 115 * (1 + changesB)) {
        for (int k = 0; k < 3; k++) dest->c[k] = clampColor((b[k] + 8) >> 4);
    } else {
        for (int k = 0; k < 3; k++) dest->c[k] = clampColor((a[k] + b[k] + 16) >> 5);
    }
}

void smoothEnlarge(const unsigned int* src, int srcPitch, int width, int height, unsigned int* dest, int destPitch)
{
    static std::vector<Pixel> raw;
    static std::vector<Pixel> clean;
    static std::vector<int> gray;
    static std::vector<int> tensor[3];
    static std::vector<int> tensorRows[3];
    static std::vector<int> lines;
    static std::vector<Pixel> big;
    static std::vector<int> bigGray;
    static std::vector<Pixel> rows;

    if (width < 8 || height < 8) {
        return;
    }

    const int w = width + PAD * 2;
    const int h = height + PAD * 2;
    const int size = w * h;
    raw.resize(size);
    clean.resize(size);
    gray.resize(size);
    lines.resize(size);
    for (int i = 0; i < 3; i++) {
        tensor[i].assign(size, 0);
        tensorRows[i].assign(size, 0);
    }

    for (int y = 0; y < h; y++) {
        const unsigned int* row = src + srcPitch * std::min(std::max(y - PAD, 0), height - 1);
        for (int x = 0; x < w; x++) {
            unsigned int color = row[std::min(std::max(x - PAD, 0), width - 1)];
            Pixel& p = raw[w * y + x];
            p.c[0] = (color >> 16) & 0xFF;
            p.c[1] = (color >> 8) & 0xFF;
            p.c[2] = color & 0xFF;
        }
    }

    // Average with similar neighbours, removes dots left by 256 colors.
    static int weights[3][768 / 4];
    if (weights[0][0] == 0) {
        for (int i = 0; i < 768 / 4; i++) {
            float d = (i * 4 + 1.5f) / 36.0f;
            float weight = expf(-d * d) * 256.0f;
            weights[0][i] = std::max((int)weight, i == 0 ? 1 : 0);
            weights[1][i] = (int)(weight * 0.7f);
            weights[2][i] = (int)(weight * 0.5f);
        }
    }

    clean = raw;
    for (int y = 1; y < h - 1; y++) {
        for (int x = 1; x < w - 1; x++) {
            const Pixel* p = &(raw[w * y + x]);
            int total = 256;
            int sums[3] = { p->c[0] * 256, p->c[1] * 256, p->c[2] * 256 };
            for (int j = -1; j <= 1; j++) {
                for (int i = -1; i <= 1; i++) {
                    if (i == 0 && j == 0) continue;
                    const Pixel* n = p + w * j + i;
                    int difference = abs(n->c[0] - p->c[0]) + abs(n->c[1] - p->c[1]) + abs(n->c[2] - p->c[2]);
                    int weight = weights[(i != 0) + (j != 0)][difference >> 2];
                    if (weight == 0) continue;
                    total += weight;
                    sums[0] += n->c[0] * weight;
                    sums[1] += n->c[1] * weight;
                    sums[2] += n->c[2] * weight;
                }
            }
            Pixel& q = clean[w * y + x];
            q.c[0] = (sums[0] + total / 2) / total;
            q.c[1] = (sums[1] + total / 2) / total;
            q.c[2] = (sums[2] + total / 2) / total;
        }
    }

    for (int i = 0; i < size; i++) {
        gray[i] = luma(clean[i]);
    }

    // How much changes around every pixel look like one line, 0 - 256.
    for (int y = 1; y < h - 1; y++) {
        for (int x = 1; x < w - 1; x++) {
            const int* g = &(gray[w * y + x]);
            int gx = g[1 - w] + 2 * g[1] + g[1 + w] - g[-1 - w] - 2 * g[-1] - g[-1 + w];
            int gy = g[w - 1] + 2 * g[w] + g[w + 1] - g[-w - 1] - 2 * g[-w] - g[-w + 1];
            tensor[0][w * y + x] = gx * gx;
            tensor[1][w * y + x] = gy * gy;
            tensor[2][w * y + x] = gx * gy;
        }
    }
    for (int i = 0; i < 3; i++) {
        for (int y = 0; y < h; y++) {
            for (int x = 2; x < w - 2; x++) {
                const int* t = &(tensor[i][w * y + x]);
                tensorRows[i][w * y + x] = t[-2] + 2 * t[-1] + 3 * t[0] + 2 * t[1] + t[2];
            }
        }
    }
    std::fill(lines.begin(), lines.end(), 0);
    for (int y = 2; y < h - 2; y++) {
        for (int x = 2; x < w - 2; x++) {
            float sums[3];
            for (int i = 0; i < 3; i++) {
                const int* t = &(tensorRows[i][w * y + x]);
                sums[i] = (float)t[-2 * w] + 2.0f * t[-w] + 3.0f * t[0] + 2.0f * t[w] + (float)t[2 * w];
            }
            float difference = sums[0] - sums[1];
            float value = sqrtf(difference * difference + 4.0f * sums[2] * sums[2]) / (sums[0] + sums[1] + 81.0f * 4.0f * 64.0f);
            value = std::min(std::max((value - 0.45f) / 0.35f, 0.0f), 1.0f);
            lines[w * y + x] = (int)(value * value * (3.0f - 2.0f * value) * 256.0f + 0.5f);
        }
    }

    // Directional picture. Pixels with both even coordinates are original.
    const int bw = w * 2;
    const int bh = h * 2;
    big.resize(bw * bh);
    bigGray.resize(bw * bh);
    for (int y = 0; y < bh; y++) {
        for (int x = 0; x < bw; x++) {
            big[bw * y + x] = clean[w * (y / 2) + x / 2];
            bigGray[bw * y + x] = gray[w * (y / 2) + x / 2];
        }
    }

    for (int y = 1; y < h - 2; y++) {
        for (int x = 1; x < w - 2; x++) {
            const int* g = &(gray[w * y + x]);
            int up = 0;
            int down = 0;
            for (int j = -1; j <= 1; j++) {
                for (int i = -1; i <= 1; i++) {
                    up += abs(g[w * (j + 1) + i] - g[w * j + i + 1]);
                    down += abs(g[w * j + i] - g[w * (j + 1) + i + 1]);
                }
            }
            const Pixel* p = &(clean[w * y + x]);
            int a[3];
            int b[3];
            for (int k = 0; k < 3; k++) {
                a[k] = 9 * (p[1].c[k] + p[w].c[k]) - p[2 - w].c[k] - p[2 * w - 1].c[k];
                b[k] = 9 * (p[0].c[k] + p[w + 1].c[k]) - p[-w - 1].c[k] - p[2 * w + 2].c[k];
            }
            int index = bw * (y * 2 + 1) + x * 2 + 1;
            directional(a, b, up, down, &(big[index]));
            bigGray[index] = luma(big[index]);
        }
    }

    for (int y = PAD; y < bh - PAD; y++) {
        for (int x = PAD + ((y + PAD + 1) & 1); x < bw - PAD; x += 2) {
            const int* g = &(bigGray[bw * y + x]);
            int across = 2 * abs(g[1] - g[-1]) + abs(g[-bw] - g[-bw - 2]) + abs(g[-bw + 2] - g[-bw]) + abs(g[bw] - g[bw - 2]) + abs(g[bw + 2] - g[bw]);
            int along = 2 * abs(g[bw] - g[-bw]) + abs(g[-1] - g[-2 * bw - 1]) + abs(g[2 * bw - 1] - g[-1]) + abs(g[1] - g[-2 * bw + 1]) + abs(g[2 * bw + 1] - g[1]);
            const Pixel* p = &(big[bw * y + x]);
            int a[3];
            int b[3];
            for (int k = 0; k < 3; k++) {
                a[k] = 9 * (p[-1].c[k] + p[1].c[k]) - p[-3].c[k] - p[3].c[k];
                b[k] = 9 * (p[-bw].c[k] + p[bw].c[k]) - p[-3 * bw].c[k] - p[3 * bw].c[k];
            }
            directional(a, b, across, along, &(big[bw * y + x]));
        }
    }

    // Usual cubic (Mitchell) picture, horizontal pass. Weights are in 1/288.
    rows.resize(width * 2 * h);
    for (int y = 0; y < h; y++) {
        const Pixel* p = &(clean[w * y + PAD]);
        Pixel* q = &(rows[width * 2 * y]);
        for (int x = 0; x < width; x++, p++, q += 2) {
            for (int k = 0; k < 3; k++) {
                q[0].c[k] = 16 * (p[-1].c[k] + p[1].c[k]) + 256 * p[0].c[k];
                q[1].c[k] = 154 * (p[0].c[k] + p[1].c[k]) - 10 * (p[-1].c[k] + p[2].c[k]);
            }
        }
    }

    // Vertical pass and the final mix.
    const int rw = width * 2;
    const int unit = 288 * 288;
    for (int y = 0; y < height * 2; y++) {
        int sy = y / 2 + PAD;
        const Pixel* r = &(rows[rw * sy]);
        const Pixel* d = &(big[bw * (y + PAD * 2) + PAD * 2]);
        const int* l0 = &(lines[w * sy + PAD]);
        const int* l1 = l0 + ((y & 1) != 0 ? w : 0);
        for (int x = 0; x < rw; x++, r++, d++) {
            int sx = x / 2;
            int nx = sx + (x & 1);
            int line = (l0[sx] + l0[nx] + l1[sx] + l1[nx]) >> 2;
            unsigned int color = 0;
            for (int k = 0; k < 3; k++) {
                int value;
                if ((y & 1) == 0) {
                    value = 16 * (r[-rw].c[k] + r[rw].c[k]) + 256 * r[0].c[k];
                } else {
                    value = 154 * (r[0].c[k] + r[rw].c[k]) - 10 * (r[-rw].c[k] + r[2 * rw].c[k]);
                }
                value = clampColor((value + unit / 2) / unit);
                value = (value * (256 - line) + d->c[k] * line + 128) >> 8;
                color = (color << 8) | value;
            }
            dest[destPitch * y + x] = color;
        }
    }
}

} // namespace fallout
