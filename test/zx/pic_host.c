// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// pic_host.c -- the board, the picture and the lists on the Mac, one board
// frame a list as on the cart: what the console would show, and what the
// lists carry.
//
//   pic_host ZAXXON.ZIP [-frames N] [-script FILE] [-ppm DIR FRAME,FRAME...] [-from N] [-psg FILE]
//
// -psg: each list's sound bytes, a line a list, as the console model's log has them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mame_compare.h"
#include "zxgame.h"
#include "zxroms.h"

static zx_roms_t roms;
static uint8_t scratch[0x10000], zip[0x20000], world[ZXPIC_WORLD_BYTES], out[4096], px[256 * 192];
static zxgame_in_t in;
#define screen zx_screen

static void apply(const char *n, unsigned v) {
    const struct { const char *name; bool *to; } to[] = {{"right", &in.right}, {"left", &in.left}, {"down", &in.down}, {"up", &in.up},
        {"fire", &in.fire}, {"start1", &in.start1}, {"start2", &in.start2}, {"coin", &in.coin}};
    for (size_t i = 0; i < sizeof to / sizeof to[0]; i++)
        if (!strcmp(n, to[i].name)) *to[i].to = v != 0;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    uint32_t frames = 3600, from = 0;
    const char *script = NULL, *dir = NULL, *which = "";
    FILE *psg = NULL;
    for (int i = 2; i + 1 < argc; i++) {
        if (!strcmp(argv[i], "-frames")) frames = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "-from")) from = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "-script")) script = argv[++i];
        else if (!strcmp(argv[i], "-psg")) psg = fopen(argv[++i], "w");
        else if (!strcmp(argv[i], "-ppm") && i + 2 < argc) { dir = argv[++i]; which = argv[++i]; }
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    const size_t zn = fread(zip, 1, sizeof zip, f);
    fclose(f);
    arc_rom_t list[ZX_ROMS_N];
    zx_roms_list(list, &roms);
    if (arc_roms_take_mem(zip, (uint32_t)zn, list, ZX_ROMS_N, 0, scratch, sizeof scratch) != ARC_ROMS_ALL(ZX_ROMS_N)) return 1;
    mc_script_t s;
    if (mc_script_load(script, &s) != 0) { perror(script); return 1; }
    zxgame_screen();
    zxgame_init(&roms, roms.cpu, world);
    while (zxpic_prepare() < 100) {}
    zxgame_power_on();
    uint32_t hist[10] = {0}, since = 0, pics = 0, on = 0;
    zxpic_stats_t z0 = {0};
    arc_screen_stats_t s0 = {0};
    for (uint32_t n = 1; n <= frames; n++) {
        const uint32_t drew = zxpic_stats.pictures;
        zxgame_list(&in, out);
        if (psg && out[0] == 2) {               // (a plain list starts with its sound)
            for (int i = 0; i < out[1]; i++) fprintf(psg, "%s%02X", i ? " " : "", out[2 + i]);
            fputc('\n', psg);
        }
        for (int i = 0; i < s.n; i++)
            if (s.ev[i].frame == n) apply(s.ev[i].name, s.ev[i].value);
        if (n == from) { z0 = zxpic_stats; s0 = screen.stats; memset(hist, 0, sizeof hist); pics = on = 0; }
        since++;
        on += zx_video()->bg_on;
        if (zxpic_stats.pictures != drew) {
            hist[since > 9 ? 9 : since]++;
            since = 0;
            pics++;
        }
        for (const char *p = which; *p;) {
            char *e;
            if (strtoul(p, &e, 10) == n) {
                char path[512];
                snprintf(path, sizeof path, "%s/c%05u.ppm", dir, n);
                FILE *o = fopen(path, "wb");
                if (!o) { perror(path); return 1; }
                arc_screen_shown(&screen, px);
                fprintf(o, "P6\n256 192\n255\n");
                for (int i = 0; i < 256 * 192; i++) {
                    const uint32_t c = arc_tms_rgb[px[i]];
                    fputc((int)(c >> 16), o); fputc((int)(c >> 8 & 255), o); fputc((int)(c & 255), o);
                }
                fclose(o);
            }
            p = *e ? e + 1 : e;
            if (e == p) break;
        }
    }
    const uint32_t steps = zxpic_stats.steps - z0.steps;
    printf("%u lists (%u with the background on): %u pictures, %.1f a second; the background's steps %u, %u not shown (%.1f%%)\n", frames - from, on, pics,
           pics * 59.92 / (frames - from), steps, zxpic_stats.skipped - z0.skipped, steps ? 100.0 * (zxpic_stats.skipped - z0.skipped) / steps : 0.0);
    printf("lists a picture:");
    for (int i = 1; i < 10; i++) printf(" %d:%u", i, hist[i]);
    printf("\nbytes a picture %.0f (patterns %.0f, colours %.0f); hw sprites %u, %u for want of room in the bitmap; longest list %u T\n",
           (double)(screen.stats.pat_bytes + screen.stats.col_bytes - s0.pat_bytes - s0.col_bytes) / pics, (double)(screen.stats.pat_bytes - s0.pat_bytes) / pics,
           (double)(screen.stats.col_bytes - s0.col_bytes) / pics, zxpic_stats.hw - z0.hw, zxpic_stats.hw_full - z0.hw_full, screen.stats.t_max);
    return 0;
}
