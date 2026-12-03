// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zxref.h -- the board's picture exactly as MAME draws it (zaxxon_v.cpp's
// screen_update_zaxxon, by Nicola Salmoria and Stephane Humbert), for the
// Mac's tests: 256 x 224 pens, the screen's lines 16-239, before MAME
// turns it. The cart never makes this picture.
#pragma once
#include <stdint.h>
#include <string.h>

#include "resnet/resnet.h"
#include "zx.h"

static uint8_t ref_bg[4096][256], ref_tx[256][8][8], ref_spr[64][32][32];
static uint32_t ref_rgb[256];

static inline int ref_bit(const uint8_t *p, unsigned bit) { return p[bit >> 3] >> (7 - (bit & 7)) & 1; }
static void ref_init(const zx_roms_t *z) {
    static const int res[3] = {1000, 470, 220};
    double rw[3], gw[3], bw[2];
    compute_resistor_weights(0, 255, -1.0, 3, res, rw, 470, 0, 3, res, gw, 470, 0, 2, res + 1, bw, 470, 0);
    for (int i = 0; i < 256; i++) {
        const int c = z->prom[i];
        const int r = combine_weights(rw, c & 1, c >> 1 & 1, c >> 2 & 1), g = combine_weights(gw, c >> 3 & 1, c >> 4 & 1, c >> 5 & 1),
                  b = combine_weights(bw, c >> 6 & 1, c >> 7 & 1);
        ref_rgb[i] = (uint32_t)(r << 16 | g << 8 | b);
    }
    for (int t = 0; t < 256; t++)
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)         // gfx_8x8x2_planar: plane 0 (the high bit) at the second half
                ref_tx[t][y][x] = (uint8_t)((z->tx[0x800 + t * 8 + y] >> (7 - x) & 1) << 1 | (z->tx[t * 8 + y] >> (7 - x) & 1));
    for (int ty = 0; ty < 512; ty++)
        for (int tx = 0; tx < 32; tx++) {
            const int i = ty * 32 + tx, hi = z->map[i + 0x4000];
            const int code = (z->map[i] + 256 * (hi & 3)) & 1023, col = hi >> 4;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    const int o = code * 8 + y, s = 7 - x;
                    ref_bg[ty * 8 + y][tx * 8 + x] = (uint8_t)(col * 8 + ((z->bg[0x4000 + o] >> s & 1) << 2 | (z->bg[0x2000 + o] >> s & 1) << 1 |
                                                                          (z->bg[o] >> s & 1)));
                }
        }
    for (int n = 0; n < 64; n++)
        for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++) {
                const int o = n * 128 + (y >> 3) * 32 + (x >> 3) * 8 + (y & 7), s = 7 - (x & 7);
                ref_spr[n][y][x] = (uint8_t)((z->spr[0x4000 + o] >> s & 1) << 2 | (z->spr[0x2000 + o] >> s & 1) << 1 | (z->spr[o] >> s & 1));
            }
}

static int ref_min_y(uint8_t value, int flip) {
    const int mask = flip ? 0xff : 0, k = flip ? 0xef : 0xf1;
    int y;
    for (y = 0; y < 256; y += 16)
        if (((value + k + 1 + (y ^ mask)) & 0xe0) == 0xe0) break;
    while (((value + k + 1 + ((y - 1) ^ mask)) & 0xe0) == 0xe0) y--;
    return (y + 1) & 0xff;
}
static int ref_min_x(uint8_t value, int flip) {
    int x = (value + 0xef + 1) ^ (flip ? 0xff : 0);
    if (flip) x -= 31;
    return x & 0xff;
}

// the picture: pens, 256 for black (the background off)
static void ref_draw(const zx_video_t *v, const uint8_t *prom, uint16_t out[224][256]) {
    for (int y = 16; y < 240; y++)
        for (int x = 0; x < 256; x++) {
            if (!v->bg_on) { out[y - 16][x] = 256; continue; }
            const int f = v->flip ? 0xff : 0, vf = y ^ f;
            const int srcy = (vf + ((v->bg_pos << 1) ^ 0xfff) + 1) & 4095;
            const int srcx = ((x ^ f) + ((vf >> 1) ^ 0xff) + 1 + (v->flip ? 0x38 + 7 : 0x40 - 1)) & 255;
            out[y - 16][x] = (uint16_t)(ref_bg[srcy][srcx] + v->bg_col);
        }
    for (int o = 0x7c; o >= 0; o -= 4) {
        const uint8_t *s = v->spr + o;
        const int f = v->flip ? 0xff : 0;
        const int sy = ref_min_y(s[0], v->flip), sx = ref_min_x(s[3], v->flip);
        const int fy = (s[1] ^ f) & 0x80, fx = (s[1] ^ f) & 0x40, code = s[1] & 63, col = s[2] & 0x1f;
        for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++) {
                const int p = ref_spr[code][fy ? 31 - y : y][fx ? 31 - x : x];
                if (!p) continue;
                const int dx = (sx + x) & 255, dy = (sy + y) & 255;
                if (dy >= 16 && dy < 240) out[dy - 16][dx] = (uint16_t)(col * 8 + p);
            }
    }
    for (int y = 16; y < 240; y++)
        for (int x = 0; x < 256; x++) {
            const int yy = v->flip ? 255 - y : y, xx = v->flip ? 255 - x : x;
            const int t = (yy >> 3) * 32 + (xx >> 3);
            const int p = ref_tx[v->vram[t]][yy & 7][xx & 7];
            if (p) out[y - 16][x] = (uint16_t)((prom[0x100 + (xx >> 3) + 32 * (yy >> 5)] & 15) * 8 + p + v->fg_col);
        }
}
