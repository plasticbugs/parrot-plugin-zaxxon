// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zxpic.c -- see zxpic.h. How the board makes its picture (the background's
// shear, the sprites' places, the characters' colours) follows MAME 0.288's
// zaxxon_v.cpp, by Nicola Salmoria and Stephane Humbert.
//
// Coordinates: X, Y are the arcade's as the player sees it (224 x 256, the
// monitor on its side): X = 239 - MAME's y, Y = MAME's x. x, y are the play
// area's on the console, 168 x 168: x = 3/4 X - 6, y = 3/4 Y.
#include "zxpic.h"

#include <string.h>

zxpic_stats_t zxpic_stats;

#define PLAY_COL 2                      // the play area's left, in the console's 32 columns
#define CELLS 21                        // its width and height in 8 x 8 cells
#define PLAY (CELLS * 8)
#define SU 3072                         // the small world: along the flight,
#define SV 192                          // and across it

static arc_screen_t *scr;
static const zx_roms_t *rom;
static uint8_t *world;                  // [u / 2][v][2]: the run that starts at column u (even), row v: pattern, colours
static uint8_t char_col[256];           // the characters' colours, by row and 4 columns
static uint8_t tms_of[256];             // the board's 256 pens as TMS9918 colours
static uint8_t small[64][24][24];       // the sprites at 3/4, turned as the player sees them: pens 0-7 (0: none)

// ---- the colours ---------------------------------------------------------------------
// Each of the colour PROM's values the game uses, by what it's for on the
// screen rather than by the nearest of 15 colours alone.
static uint8_t tms(uint8_t prom) {
    static const uint8_t map[][2] = {
        {0x00, 1}, {0x02, 1}, {0x03, 6}, {0x04, 6}, {0x05, 6}, {0x06, 8}, {0x07, 8}, {0x16, 9}, {0x1B, 10}, {0x20, 12}, {0x24, 10},
        {0x26, 10}, {0x2D, 11}, {0x30, 2}, {0x32, 3}, {0x34, 3}, {0x36, 11}, {0x40, 1}, {0x46, 8}, {0x51, 4}, {0x5D, 10}, {0x80, 4},
        {0x82, 4}, {0x84, 13}, {0x85, 13}, {0x86, 13}, {0x9B, 5}, {0x9C, 14}, {0xA2, 5}, {0xA3, 14}, {0xA4, 14}, {0xAC, 15}, {0xC0, 4},
        {0xC6, 13}, {0xD2, 4}, {0xDB, 5}, {0xE0, 7}, {0xEC, 15}, {0xEE, 15}, {0xF0, 7}, {0xF6, 15}, {0xFF, 15}};
    for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++)
        if (map[i][0] == prom) return map[i][1];
    return 15;
}

// The background's other colours (bg_col 0x80: the flashes as the player's
// plane is lost): the same runs with the colours changed, so only the
// colour table is sent.
static const uint8_t flash[16] = {1, 1, 3, 3, 8, 9, 6, 13, 8, 9, 10, 11, 12, 11, 9, 11};
static uint8_t flash2[256];             // the same for a colour byte

// ---- the world, made small and cut into runs --------------------------------------------
static uint8_t column[8][SV];           // the last columns of it made, by u & 7
static int made_u, next_u, left;        // columns made so far, the next run's, and how many are left

static void world_column(int U, uint8_t out[256]) {     // the board's, at the flight's place U: TMS colours
    const int y = 4095 - (U & 4095), row = (y >> 3) * 32;
    for (int t = 0; t < 32; t++) {
        const int hi = rom->map[0x4000 + row + t], o = ((rom->map[row + t] + 256 * (hi & 3)) & 1023) * 8 + (y & 7);
        const uint8_t a = rom->bg[0x4000 + o], b = rom->bg[0x2000 + o], c = rom->bg[o], *pen = tms_of + (hi >> 4) * 8;
        for (int x = 0; x < 8; x++) out[t * 8 + x] = pen[(a >> (7 - x) & 1) << 2 | (b >> (7 - x) & 1) << 1 | (c >> (7 - x) & 1)];
    }
}
// of two pixels one place has room for: a line one pixel wide stays
static inline uint8_t pick(uint8_t before, uint8_t a, uint8_t b, uint8_t after) {
    return a != b && b != before && b != after && (a == before || a == after) ? b : a;
}
// 4 rows to 3 across the flight
static void across(int U, uint8_t out[SV]) {
    uint8_t c[256];
    world_column(U, c);
    for (int v = 0, o = 0; v < 256; v += 4) {
        out[o++] = c[v];
        out[o++] = c[v + 1];
        out[o++] = pick(c[v + 1], c[v + 2], c[v + 3], c[(v + 4) & 255]);
    }
}
// and along it
static void small_column(int u) {
    uint8_t *const out = column[u & 7];
    const int U = u / 3 * 4 + u % 3;
    if (u % 3 < 2) {
        across(U, out);
        return;
    }
    uint8_t b[4][SV];
    for (int k = 0; k < 4; k++) across(U - 1 + k, b[k]);
    for (int v = 0; v < SV; v++) out[v] = pick(b[0][v], b[1][v], b[2][v], b[3][v]);
}

// the two bytes of 8 pixels (TMS colours): their two commonest, the rest as the nearer
static void run_of(const uint8_t *px, uint8_t *out) {
    uint8_t n[16] = {0};
    for (int i = 0; i < 8; i++) n[px[i]]++;
    int a = 1, b = 0;
    for (int k = 2; k < 16; k++)
        if (n[k] > n[a]) a = k;
    for (int k = 1; k < 16; k++)
        if (k != a && n[k] && (!b || n[k] > n[b])) b = k;
    if (!b) {
        out[0] = 0;
        out[1] = (uint8_t)(a * 0x11);
        return;
    }
    uint8_t p = 0;
    for (int i = 0; i < 8; i++) p = (uint8_t)(p << 1 | (px[i] == b || (px[i] != a && !arc_nearer(px[i], a, b))));
    out[0] = p;
    out[1] = (uint8_t)(b << 4 | a);
}

static int sprites_made;                // of the 64
static void make_sprite(int n);

int zxpic_prepare(void) {
    if (sprites_made < 64) {
        for (int k = 0; k < 4; k++) make_sprite(sprites_made++);
        return 0;
    }
    for (int k = 0; k < 8 && left; k++, left--) {
        while (made_u < next_u + 8) small_column(made_u++ % SU);
        uint8_t *const out = world + (size_t)(next_u % SU / 2) * SV * 2;
        for (int v = 0; v < SV; v++) {
            uint8_t px[8];
            for (int i = 0; i < 8; i++) px[i] = column[(next_u + i) % SU & 7][(v + i / 2) % SV];
            run_of(px, out + v * 2);
        }
        next_u += 2;
    }
    return 100 - left * 100 / (SU / 2);
}

// ---- the sprites, made small ---------------------------------------------------------------
// Of every 4 lines one goes: the one the picture loses least by (a pixel
// counts if neither neighbour has its colour).
static void drop_lines(const uint8_t *px, int step, int line, uint8_t keep[24]) {
    int o = 0;
    for (int g = 0; g < 32; g += 4) {
        int worst = 1000, drop = 0;
        for (int k = 0; k < 4; k++) {
            const int at = g + k;
            int loss = 0;
            for (int i = 0; i < 32; i++) {
                const uint8_t p = px[at * step + i * line];
                const uint8_t a = at ? px[(at - 1) * step + i * line] : 0, b = at < 31 ? px[(at + 1) * step + i * line] : 0;
                loss += p != a && p != b ? (p ? 2 : 1) : 0;
            }
            if (loss < worst || (loss == worst && k == 2)) {
                worst = loss;
                drop = k;
            }
        }
        for (int k = 0; k < 4; k++)
            if (k != drop) keep[o++] = (uint8_t)(g + k);
    }
}
static void make_sprite(int n) {
    uint8_t px[32][32];                 // as the player sees it
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            const int o = n * 128 + (y >> 3) * 32 + (x >> 3) * 8 + (y & 7), s = 7 - (x & 7);
            px[x][31 - y] = (uint8_t)((rom->spr[0x4000 + o] >> s & 1) << 2 | (rom->spr[0x2000 + o] >> s & 1) << 1 | (rom->spr[o] >> s & 1));
        }
    uint8_t ky[24], kx[24];
    drop_lines(px[0], 32, 1, ky);
    drop_lines(px[0], 1, 32, kx);
    for (int y = 0; y < 24; y++)
        for (int x = 0; x < 24; x++) small[n][y][x] = px[ky[y]][kx[x]];
}

// ---- the board's sprites -----------------------------------------------------------------
typedef struct { int x, y; } at_t;
// the board reads a sprite's lines where its counter's top 3 bits are set:
// 32 lines from here (zaxxon_v.cpp, find_minimum_y and _x)
static inline int sprite_X(uint8_t y) {         // its left
    const int top = (0xE0 - (y + 0xF2) + 1) & 255, X = 208 - top;
    return X < -32 ? X + 256 : X;
}
static inline int sprite_Y(uint8_t x) {         // its top
    const int Y = (x + 0xF0) & 255;
    return Y >= 224 ? Y - 256 : Y;
}
// The sprites that fly with the screen; the others stand on the ground and
// move with the world (the dump of a game says which: zx.h's sprites'
// steps against the background's)
static inline bool on_screen(int code) { return code <= 0x1A || code == 0x1F || code == 0x28 || code == 0x32 || code == 0x33; }

// the console's, by kind: how many it may take, and what goes first
enum { NO_HW = 0, ENEMY_SHOT, PLANE, CROSS, SHOT, SHADOW };
static inline int kind_of(int code) {
    if (code < 0x0C) return PLANE;
    if (code < 0x10) return SHOT;
    if (code == 0x18) return SHADOW;
    if (code == 0x1F) return CROSS;
    if (code == 0x28) return ENEMY_SHOT;
    return NO_HW;
}

// A sprite as up to 4 of the console's, each 16 x 16 in one colour, in the
// place in its 24 x 24 that holds the most of it
#define LAYERS 4
typedef struct {
    uint16_t key;                       // code, flips and colour, + 1 (0: free)
    uint8_t n, ox, oy;
    uint8_t colour[LAYERS];
    uint16_t rows[LAYERS][16];
} cut_t;
#define CUTS 24
static cut_t cuts[CUTS];
static uint8_t next_cut;

static inline uint8_t sprite_pen(int code, int flips, int x, int y) {       // flips: 1 up/down, 2 left/right
    return small[code][flips & 1 ? 23 - y : y][flips & 2 ? 23 - x : x];
}

static const cut_t *cut_of(int code, int flips, int col) {
    const uint16_t key = (uint16_t)((code | flips << 6 | col << 8) + 1);
    for (int i = 0; i < CUTS; i++)
        if (cuts[i].key == key) return &cuts[i];
    cut_t *const c = &cuts[next_cut];
    next_cut = (uint8_t)((next_cut + 1) % CUTS);
    memset(c, 0, sizeof *c);
    c->key = key;
    const int kind = kind_of(code);
    const uint8_t *const pen = tms_of + col * 8;
    uint8_t px[24][24];
    int n[16] = {0}, nx[24] = {0}, ny[24] = {0};
    for (int y = 0; y < 24; y++)
        for (int x = 0; x < 24; x++) {
            const uint8_t p = sprite_pen(code, flips, x, y);
            px[y][x] = p ? pen[p] : 0;
            if (kind == PLANE && px[y][x] == 10) px[y][x] = 11;        // (the wings' two yellows are one)
            if (kind == PLANE && px[y][x] == 6) px[y][x] = 8;
            if (p) n[px[y][x]]++, nx[x]++, ny[y]++;
        }
    int best = -1;
    for (int o = 0; o <= 8; o++) {
        int s = 0;
        for (int i = 0; i < 16; i++) s += nx[o + i];
        if (s > best) best = s, c->ox = (uint8_t)o;
    }
    best = -1;
    for (int o = 0; o <= 8; o++) {
        int s = 0;
        for (int i = 0; i < 16; i++) s += ny[o + i];
        if (s > best) best = s, c->oy = (uint8_t)o;
    }
    const int most = kind == PLANE ? LAYERS : 1;
    if (most == 1 && kind != SHADOW) n[1] = 0;      // (a shot's colour, not its edge)
    uint8_t order[LAYERS];
    while (c->n < most) {
        int k = 1;
        for (int i = 2; i < 16; i++)
            if (n[i] > n[k]) k = i;
        if (!n[k]) break;
        n[k] = 0;
        order[c->n] = (uint8_t)k;
        c->colour[c->n++] = (uint8_t)k;
    }
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const uint8_t p = px[c->oy + y][c->ox + x];
            if (!p) continue;
            int l = 0;
            for (int i = 0; i < c->n; i++)
                if (order[i] == p) l = i;
            c->rows[l][y] |= (uint16_t)(0x8000 >> x);
            if (l == 3) c->rows[0][y] |= (uint16_t)(0x8000 >> x);      // (under the smallest, if that's left out)
        }
    return c;
}

// ---- what covers the play area: the characters' black corners ---------------------------
// The board's characters make the play area's two black corners, with a
// slope of 2 to 1. A bit a pixel, 1 where they hide the background and the
// sprites, remade when the characters there change.
static uint8_t cover[CELLS][PLAY];
static uint32_t cover_key;

static inline int tx_pen(uint8_t t, int x, int y) {     // a character's pixel as the player sees it
    return (rom->tx[0x800 + t * 8 + 7 - x] >> (7 - y) & 1) << 1 | (rom->tx[t * 8 + 7 - x] >> (7 - y) & 1);
}
// column c (0-27, from the player's left) of row r
static inline uint8_t character(const zx_video_t *v, int r, int c) { return v->vram[(29 - c) * 32 + r]; }
static inline bool see_through(uint8_t t) { return t >= 0x50 && t <= 0x7F; }    // (these show what's under them)
static inline bool slope(uint8_t t) { return t >= 0x5C && t <= 0x5F; }

// 0 not covered, 1 covered, 2 a slope: the message characters of rows 7 to 20 don't count (they're put over the play area)
static int cover_kind(const zx_video_t *v, int r, int c) {
    const uint8_t t = character(v, r, c);
    if (slope(t)) return t - 0x5C + 2;
    if (see_through(t)) return 0;
    if (t >= 0x80) return c == 0 && r >= 8 && r <= 20 ? 0 : 1;          // (the altitude meter has its place elsewhere)
    if (t == 0x10 || r < 7 || r > 20) return 1;
    return 0;
}

static void make_cover(const zx_video_t *v) {
    uint32_t k = 2166136261u;
    uint8_t kind[28][28];
    for (int r = 0; r < 28; r++)
        for (int c = 0; c < 28; c++) {
            kind[r][c] = (uint8_t)cover_kind(v, r, c);
            k = (k ^ kind[r][c]) * 16777619u;
        }
    if (k == cover_key) return;
    cover_key = k;
    for (int cx = 0; cx < CELLS; cx++)
        for (int y = 0; y < PLAY; y++) {
            uint8_t m = 0;
            for (int i = 0; i < 8; i++) {
                int X = (cx * 8 + i + 6) * 4 / 3, Y = y * 4 / 3;
                if (X >= 224) {         // (right of the arcade's picture: along the slope)
                    X -= 16;
                    Y += 8;
                }
                const int q = Y < 224 ? kind[Y >> 3][X >> 3] : 1;
                if (q == 1 || (q >= 2 && tx_pen((uint8_t)(0x5C + q - 2), X & 7, Y & 7))) m |= (uint8_t)(0x80 >> i);
            }
            cover[cx][y] = m;
        }
}

// ---- the console's sprites ------------------------------------------------------------------
static int step;                                // the background's, as drawn: 2 pixels left and 1 down each
static bool bg_on, bg_flash;
static uint32_t in_bitmap = 0xFFFFFFFF;         // the board's sprites that go in the picture, a bit each

// clip a layer to the play area and the corners; false if nothing's left
static bool clip(uint16_t rows[16], int x, int y) {
    uint16_t any = 0;
    for (int r = 0; r < 16; r++) {
        const int yy = y + r;
        if (!rows[r]) continue;
        if (yy < 0 || yy >= PLAY) {
            rows[r] = 0;
            continue;
        }
        uint32_t hide = 0;              // 24 pixels from the cell x is in
        const int cx = x >> 3;
        for (int k = 0; k < 3; k++) hide = hide << 8 | (cx + k < 0 || cx + k >= CELLS ? 0xFF : cover[cx + k][yy]);
        rows[r] &= (uint16_t)~(hide >> (8 - (x & 7)));
        any |= rows[r];
    }
    return any != 0;
}

// The shadow says how high the plane is, and it's black, like the dark
// squares of the floor here (the arcade's are a very dark blue): over
// those it's dark blue instead. Its pixels over black, into *blue.
static void over_black(uint16_t rows[16], int x, int y, uint16_t blue[16]) {
    memset(blue, 0, 16 * sizeof blue[0]);
    for (int r = 0; r < 16; r++) {
        if (!rows[r] || y + r < 0 || y + r >= PLAY) continue;
        uint32_t dark = 0;              // 24 pixels from the cell x is in
        for (int k = 0; k < 3; k++) {
            const int cx = (x >> 3) + k;
            uint8_t m = 0;
            if (cx >= 0 && cx < CELLS) {
                const unsigned a = (unsigned)((y + r) >> 3) * 256 + (unsigned)(PLAY_COL + cx) * 8 + ((unsigned)(y + r) & 7);
                const uint8_t p = scr->vram_pat[a], c = scr->vram_col[a];
                m = (uint8_t)((c >> 4 == ARC_BLACK ? p : 0) | ((c & 15) == ARC_BLACK ? ~p : 0));
            }
            dark = dark << 8 | m;
        }
        blue[r] = rows[r] & (uint16_t)(dark >> (8 - (x & 7)));
        rows[r] &= (uint16_t)~blue[r];
    }
}

void zxpic_sprites(const zx_video_t *v) {
    arc_sprite_t out[ARC_SPR_MAX];
    uint8_t on_line[PLAY + 64] = {0};
    int n = 0;
    uint32_t bitmap = 0;
    static const uint8_t turn[] = {ENEMY_SHOT, PLANE, CROSS, SHOT, SHADOW};
    uint8_t kind[32];
    for (int i = 0; i < 32; i++) {
        kind[i] = (uint8_t)kind_of(v->spr[i * 4 + 1] & 63);
        if (kind[i] == NO_HW) bitmap |= 1u << i;
    }
    for (unsigned t = 0; t < sizeof turn; t++)
        for (int i = 0; i < 32; i++) {
            if (kind[i] != turn[t]) continue;
            const uint8_t *const s = v->spr + i * 4;
            const int X = sprite_X(s[0]), Y = sprite_Y(s[3]);
            if (X >= 232 || Y >= 224) continue;
            const cut_t *const c = cut_of(s[1] & 63, s[1] >> 6, s[2] & 31);
            const int x = ((X * 3) >> 2) - 6 + c->ox, y = ((Y * 3) >> 2) + c->oy;
            // room on its lines for how many?
            int room = 4;
            for (int r = 0; r < 16; r++)
                if (y + r >= 0 && y + r < PLAY && 4 - on_line[y + r] < room) room = 4 - on_line[y + r];
            if (room < 1 || (kind[i] == PLANE && room < 2)) {
                bitmap |= 1u << i;
                zxpic_stats.hw_full++;
                continue;
            }
            for (int l = (c->n < room ? c->n : room) - 1; l >= 0 && n < ARC_SPR_MAX; l--) {
                arc_sprite_t *const o = &out[n];
                memcpy(o->rows, c->rows[l], sizeof o->rows);
                if (l == 0 && c->n > room)      // (the colours left out, as the first)
                    for (int k = room; k < c->n; k++)
                        for (int r = 0; r < 16; r++) o->rows[r] |= c->rows[k][r];
                if (!clip(o->rows, x, y)) continue;
                o->colour = c->colour[l];
                int made = 1;
                if (kind[i] == SHADOW && bg_on) {
                    uint16_t blue[16], black = 0, any = 0;
                    over_black(o->rows, x, y, blue);
                    for (int r = 0; r < 16; r++) black |= o->rows[r], any |= blue[r];
                    if (any && black && room > 1 && n + 1 < ARC_SPR_MAX) made = 2;
                    if (any && (made == 2 || !black)) {
                        memcpy(o[made - 1].rows, blue, sizeof blue);
                        o[made - 1].colour = 4;
                    }
                }
                for (int m = 0; m < made; m++) {
                    o[m].x = (int16_t)(PLAY_COL * 8 + x);
                    o[m].y = (int16_t)y;
                    for (int r = 0; r < 16; r++)
                        if (y + r >= 0) on_line[y + r]++;
                }
                n += made;
                zxpic_stats.hw += (uint32_t)made;
            }
        }
    in_bitmap = bitmap;
    arc_sprites_set(scr, out, n);
}

// ---- the characters --------------------------------------------------------------------------
// Every cell of the console's screen has a key: what's to be there.
#define K_PLAY 0xFFFF                   // the play area's own
#define K_NONE 0xFFFE                   // nothing known
#define K_BLANK 0x0010                  // else a character, its colour << 8, 0x1000 for the colours' second half
static uint16_t want[768], shown[768];
static uint8_t over[CELLS * CELLS];     // a message's character over the play area

static uint16_t char_key(const zx_video_t *v, int r, int c) {
    const uint8_t t = character(v, r, c);
    if (t == 0x60) return K_BLANK;
    return (uint16_t)(t | char_col[r + 32 * ((29 - c) >> 2)] << 8 | (v->fg_col ? 0x1000 : 0));
}

static void draw_char(unsigned cell, uint16_t key) {
    const unsigned a = (cell >> 5) * 256 + (cell & 31) * 8;
    const uint8_t *const pen = tms_of + (key >> 8 & 31) * 8;
    const bool gauge = (key & 0xF0) == 0xF0 && (key & 15) <= 8;    // the fuel's triangles: their red stripes make 3 colours a run
    for (int y = 0; y < 8; y++) {
        uint8_t px[8];
        for (int x = 0; x < 8; x++) {
            const int p = tx_pen((uint8_t)key, x, y);
            px[x] = p ? pen[p] : ARC_BLACK;
            if (gauge && px[x] == 8) px[x] = 11;
        }
        arc_screen_span(scr, a + (unsigned)y, px);
    }
    arc_screen_band(scr, a >> 8);
}

// the play screen: n characters from row r, column c to the console's row and column
static void lay_play(const zx_video_t *v) {
    static const struct { uint8_t r, c, n, row, col; } part[] = {
        {0, 0, 3, 1, 24}, {0, 4, 6, 2, 24},             // TOP and its score
        {2, 0, 3, 4, 24}, {2, 4, 6, 5, 24},             // 1UP
        {4, 0, 3, 7, 24}, {4, 4, 6, 8, 24},             // 2UP (blank with one player)
        {25, 21, 5, 12, 24}, {26, 21, 5, 13, 24}, {27, 21, 5, 14, 24},   // the enemy planes left
        {31, 15, 7, 17, 24}, {31, 23, 4, 18, 26},       // the (c) line
        {28, 0, 28, 21, 2}, {29, 0, 28, 22, 2}, {30, 0, 28, 23, 2}};    // the ships left, the bases won, the fuel
    for (int k = 0; k < 768; k++) want[k] = K_BLANK;
    for (unsigned p = 0; p < sizeof part / sizeof part[0]; p++)
        for (int k = 0; k < part[p].n; k++) want[part[p].row * 32 + part[p].col + k] = char_key(v, part[p].r, part[p].c + k);
    for (int r = 8; r <= 20; r++) want[(r - 3) * 32 + 1] = char_key(v, r, 0);          // the altitude
    for (int y = 0; y < CELLS; y++)
        for (int x = 0; x < CELLS; x++) want[y * 32 + PLAY_COL + x] = K_PLAY;
    // messages over the play area, at the arcade's size, in the middle (the
    // title reaches into the margin: the enemy planes' count makes way)
    bool wide = false;
    for (int r = 7; r <= 24; r++)
        for (int c = 1; c < 28; c++) {
            const uint8_t t = character(v, r, c);
            if (t == 0x10 || t == 0x60 || slope(t) || (r > 20 && t >= 0x80)) continue;
            const int row = r - 5, col = c - 1;     // (18 rows, in the play area's 21)
            if (col >= 24 && row >= 12 && row <= 14 && !wide) {
                for (int k = 0; k < 21; k++) want[(12 + k / 7) * 32 + 24 + k % 7] = K_BLANK;
                wide = true;
            }
            want[row * 32 + col] = char_key(v, r, c);
        }
}

// a screen of characters alone: 32 rows in 24, without 8 of the blank ones
static void lay_text(const zx_video_t *v) {
    static const uint8_t first[32] = {3, 5, 22, 23, 24, 28, 29, 30, 1, 4, 6, 8, 10, 12, 13, 15, 17, 19, 21, 25, 27,
                                      0, 2, 7, 9, 11, 14, 16, 18, 20, 26, 31};
    uint32_t drop = 0;
    int n = 0;
    for (int k = 0; k < 32 && n < 8; k++) {
        bool blank = true;
        for (int c = 0; c < 28; c++) {
            const uint8_t t = character(v, first[k], c);
            if (t != 0x10 && t != 0x60) blank = false;
        }
        if (blank || k >= 24 + n) {
            drop |= 1u << first[k];
            n++;
        }
    }
    for (int k = 0; k < 768; k++) want[k] = K_BLANK;
    int row = 0;
    for (int r = 0; r < 32 && row < 24; r++) {
        if (drop >> r & 1) continue;
        for (int c = 0; c < 28; c++) want[row * 32 + 2 + c] = char_key(v, r, c);
        row++;
    }
}

// ---- the play area --------------------------------------------------------------------------
static uint8_t cell_px[CELLS * CELLS][64];      // the cells sprites are on, their pixels: TMS colours, 0x10 a sprite's
static uint8_t touched[CELLS * CELLS];

static inline const uint8_t *world_at(int cx) { return world + (size_t)((1449 + 4 * cx + step) % (SU / 2)) * SV * 2; }
static inline int world_row(int cx, int y) { return (y + 4 * cx - 39 + SV) % SV; }

// what's under the sprites
static void open_cell(int cell) {
    uint8_t *const px = cell_px[cell];
    const int cx = cell % CELLS, y0 = cell / CELLS * 8;
    touched[cell] = 1;
    if (!bg_on) {
        memset(px, ARC_BLACK, 64);
        return;
    }
    const uint8_t *const w = world_at(cx);
    for (int y = 0; y < 8; y++) {
        const uint8_t *const r = w + world_row(cx, y0 + y) * 2;
        const uint8_t p = r[0], c = bg_flash ? flash2[r[1]] : r[1];
        for (int x = 0; x < 8; x++) px[y * 8 + x] = p >> (7 - x) & 1 ? c >> 4 : c & 15;
    }
}

static void draw_sprite(const uint8_t *s, int pos) {
    const int code = s[1] & 63, flips = s[1] >> 6;
    const int X = sprite_X(s[0]), Y = sprite_Y(s[3]);
    if (X >= 232 || X <= -24 || Y <= -32) return;
    int x0, y0;
    if (on_screen(code)) {
        x0 = ((X * 3) >> 2) - 6;
        y0 = (Y * 3) >> 2;
    } else {
        x0 = (((X + 2 * pos) * 3) >> 2) - 2 * step - 6;
        y0 = (((Y - pos) * 3) >> 2) + step;
    }
    const uint8_t *const pen = tms_of + (s[2] & 31) * 8;
    for (int r = 0; r < 24; r++) {
        const int y = y0 + r;
        if ((unsigned)y >= PLAY) continue;
        const uint8_t *const src = small[code][flips & 1 ? 23 - r : r];
        for (int c = 0; c < 24; c++) {
            const uint8_t p = src[flips & 2 ? 23 - c : c];
            const int x = x0 + c;
            if (!p || (unsigned)x >= PLAY) continue;
            const int cell = (y >> 3) * CELLS + (x >> 3);
            if (!touched[cell]) open_cell(cell);
            cell_px[cell][(y & 7) * 8 + (x & 7)] = pen[p] | 0x10;
        }
    }
}

// a run of the background's to byte a of the screen: as arc_screen_span
// does it, from the two bytes
static inline void put(unsigned a, uint8_t p, uint8_t c) {
    const uint8_t vc = scr->vram_col[a], vp = scr->vram_pat[a], was = scr->want_pat[a], c0 = c & 15;
    if (c >> 4 == c0 || p == 0 || p == 0xFF) {
        const uint8_t one = p == 0xFF ? c >> 4 : c0;
        if (vc >> 4 == one || (vc & 15) == one) {
            c = vc;
            p = vc >> 4 == (vc & 15) ? vp : vc >> 4 == one ? 0xFF : 0x00;
        } else {
            c = (uint8_t)(one * 0x11);
            p = vp;
        }
    } else if (vc == (uint8_t)(c << 4 | c >> 4)) {
        c = vc;
        p = (uint8_t)~p;
    }
    scr->want_pat[a] = p;
    scr->want_col[a] = c;
    if (was != vp && p == vp) scr->vram_pat[a] = (uint8_t)~vp;
}

// A run with sprites on it: two colours, and a sprite's pixel counts for
// three of the background's
static void put_mixed(unsigned a, uint8_t *px) {
    uint8_t n[16] = {0};
    for (int i = 0; i < 8; i++) n[px[i] & 15] += px[i] & 0x10 ? 3 : 1;
    int c0 = 1, c1 = 0;
    for (int k = 2; k < 16; k++)
        if (n[k] > n[c0]) c0 = k;
    for (int k = 1; k < 16; k++)
        if (k != c0 && n[k] && (!c1 || n[k] > n[c1])) c1 = k;
    if (!c1) {
        put(a, 0, (uint8_t)(c0 * 0x11));
        return;
    }
    uint8_t p = 0;
    for (int i = 0; i < 8; i++) {
        const int x = px[i] & 15;
        p = (uint8_t)(p << 1 | (x == c1 || (x != c0 && !arc_nearer(x, c0, c1))));
    }
    put(a, p, (uint8_t)(c1 << 4 | c0));
}

static void draw_play(const zx_video_t *v) {
    memset(touched, 0, sizeof touched);
    for (int i = 31; i >= 0; i--)
        if (in_bitmap >> i & 1) draw_sprite(v->spr + i * 4, v->bg_pos);
    for (int cx = 0; cx < CELLS; cx++) {
        const uint8_t *const w = world_at(cx);
        const uint8_t *const hide = cover[cx];
        int row = world_row(cx, 0);
        for (int cy = 0; cy < CELLS; cy++) {
            const int cell = cy * CELLS + cx;
            const unsigned a0 = (unsigned)(cy * 256 + (PLAY_COL + cx) * 8);
            if (over[cell]) {
                row += 8;
                if (row >= SV) row -= SV;
                continue;
            }
            for (int y = 0; y < 8; y++) {
                const uint8_t m = hide[cy * 8 + y];
                if (m == 0xFF) {
                    put(a0 + (unsigned)y, 0, 0x11);
                } else if (touched[cell]) {
                    uint8_t *const px = cell_px[cell] + y * 8;
                    if (m)
                        for (int x = 0; x < 8; x++)
                            if (m >> (7 - x) & 1) px[x] = ARC_BLACK;
                    put_mixed(a0 + (unsigned)y, px);
                } else if (!bg_on) {
                    put(a0 + (unsigned)y, 0, 0x11);
                } else {
                    const uint8_t p = w[row * 2], c = bg_flash ? flash2[w[row * 2 + 1]] : w[row * 2 + 1];
                    if (m) {
                        uint8_t px[8];
                        for (int x = 0; x < 8; x++) px[x] = m >> (7 - x) & 1 ? ARC_BLACK : p >> (7 - x) & 1 ? c >> 4 : c & 15;
                        put_mixed(a0 + (unsigned)y, px);
                    } else {
                        put(a0 + (unsigned)y, p, c);
                    }
                }
                if (++row == SV) row = 0;
            }
        }
    }
}

// ---- a picture ----------------------------------------------------------------------------------
static zx_video_t last;                         // what the last one was made from
static uint32_t last_bitmap;
static bool drawn;

static bool play_screen(const zx_video_t *v) {  // the play screen's bottom corner is there
    return v->bg_on || (slope(character(v, 21, 26)) && slope(character(v, 27, 14)));
}

bool zxpic_picture(const zx_video_t *v) {
    if (drawn && last_bitmap == in_bitmap && !memcmp(v, &last, sizeof last)) return false;
    const bool play = play_screen(v);
    const int s = (v->bg_pos * 3 + 2) >> 2;
    if (play) {
        lay_play(v);
        make_cover(v);
    } else {
        lay_text(v);
    }
    const bool was_play = shown[PLAY_COL] == K_PLAY;
    const int moved = (s - step) & 1535;
    if (was_play && play && moved && moved < 64) {
        zxpic_stats.steps += (uint32_t)moved;
        zxpic_stats.skipped += (uint32_t)(moved - 1);
    }
    step = s;
    bg_on = v->bg_on;
    bg_flash = v->bg_col != 0;
    memset(over, 0, sizeof over);
    for (unsigned k = 0; k < 768; k++) {
        const unsigned cx = (k & 31) - PLAY_COL, cy = k >> 5;
        if (play && cx < CELLS && cy < CELLS && want[k] != K_PLAY) over[cy * CELLS + cx] = 1;
        if (want[k] == shown[k]) continue;
        shown[k] = want[k];
        if (want[k] != K_PLAY) draw_char(k, want[k]);
    }
    if (play) {
        draw_play(v);
        for (unsigned b = 0; b < CELLS; b++) arc_screen_band(scr, b);
    }
    last = *v;
    last_bitmap = in_bitmap;
    drawn = true;
    scr->cursor = 0;                            // from the top
    arc_screen_done(scr);
    zxpic_stats.pictures++;
    return true;
}

void zxpic_again(void) {
    for (int k = 0; k < 768; k++) shown[k] = K_NONE;
    drawn = false;
}

void zxpic_init(arc_screen_t *s, const zx_roms_t *roms, uint8_t *w) {
    scr = s;
    rom = roms;
    world = w;
    for (int i = 0; i < 256; i++) {
        tms_of[i] = tms(roms->prom[i]);
        char_col[i] = roms->prom[0x100 + i] & 15;
    }
    for (int c = 0; c < 256; c++) flash2[c] = (uint8_t)(flash[c >> 4] << 4 | flash[c & 15]);
    memset(cuts, 0, sizeof cuts);
    next_cut = 0;
    cover_key = 0;
    made_u = next_u = 0;
    left = SU / 2;
    sprites_made = 0;
    zxpic_again();
}
