// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zx_host.c -- the board on the Mac, for compare.sh: it plays a script and
// writes what tools/mame-compare's dump.lua writes in MAME with
// zaxxon.desc (the records, the pictures, the sound ports' write log).
//
//   zx_host ZAXXON.ZIP OUT [-frames N] [-script FILE] [-pixevery N]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mame_compare.h"
#include "z80/z80.h"
#include "zxref.h"
#include "zxroms.h"

static zx_roms_t roms;
static uint8_t scratch[0x10000], zip[0x20000];
static FILE *taps;

void zx_port_w(int port, uint8_t d) {
    // MAME's time: a whole number of attoseconds a cycle
    const unsigned __int128 at = (unsigned __int128)zx_time() * (1000000000000000000ull / ZX_HZ);
    if (taps) mc_tap_at(taps, "snd2", zx_frames(), 0xFF3C + (unsigned)port, d, (int64_t)(at / MC_ATTOS_PER_SEC), (int64_t)(at % MC_ATTOS_PER_SEC));
}

static void apply(const char *n, unsigned v) {
    const bool on = v != 0;
    static const struct { const char *name; uint8_t *port, bit; } in[] = {
        {"right", &zx_sw00, ZX_RIGHT}, {"left", &zx_sw00, ZX_LEFT}, {"down", &zx_sw00, ZX_DOWN}, {"up", &zx_sw00, ZX_UP},
        {"fire", &zx_sw00, ZX_FIRE}, {"start1", &zx_start, 0x04}, {"start2", &zx_start, 0x08}};
    if (!strcmp(n, "coin")) { zx_coin(0, on); return; }
    for (size_t i = 0; i < sizeof in / sizeof in[0]; i++)
        if (!strcmp(n, in[i].name)) {
            *in[i].port = (uint8_t)(on ? *in[i].port | in[i].bit : *in[i].port & ~in[i].bit);
            return;
        }
    fprintf(stderr, "zx_host: input %s?\n", n);
}

static void record(FILE *f, uint32_t n) {
    const zx_video_t *v = zx_video();
    zx_latches_t l;
    z80_regs_t r;
    zx_latches(&l);
    z80_regs(0, &r);
    mc_begin(f, "ZXFR", n);
    mc_bytes(f, zx_ram(), 0x1000);
    mc_bytes(f, v->vram, 0x400);
    mc_bytes(f, zx_spriteram(), 0x100);
    mc_u16(f, v->bg_pos);
    mc_u8(f, v->bg_on); mc_u8(f, v->bg_col); mc_u8(f, v->fg_col); mc_u8(f, v->flip); mc_u8(f, l.int_on);
    mc_bytes(f, l.coin, 3);
    const uint16_t w[12] = {r.pc, r.sp, r.af, r.bc, r.de, r.hl, r.ix, r.iy, r.af2, r.bc2, r.de2, r.hl2};
    for (int i = 0; i < 12; i++) mc_u16(f, w[i]);
    mc_u8(f, r.i); mc_u8(f, r.r); mc_u8(f, r.iff1); mc_u8(f, r.iff2); mc_u8(f, r.im); mc_u8(f, r.halt);
}

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    uint32_t frames = 3600, pixevery = 0;
    const char *script = NULL;
    for (int i = 3; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "-frames")) frames = (uint32_t)atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "-script")) script = argv[i + 1];
        else if (!strcmp(argv[i], "-pixevery")) pixevery = (uint32_t)atoi(argv[i + 1]);
        else return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    const size_t zn = fread(zip, 1, sizeof zip, f);
    fclose(f);
    arc_rom_t list[ZX_ROMS_N];
    zx_roms_list(list, &roms);
    if (arc_roms_take_mem(zip, (uint32_t)zn, list, ZX_ROMS_N, 0, scratch, sizeof scratch) != ARC_ROMS_ALL(ZX_ROMS_N)) {
        fprintf(stderr, "zx_host: ROMs missing\n");
        return 1;
    }
    ref_init(&roms);
    mc_script_t s;
    if (mc_script_load(script, &s) != 0) { perror(script); return 1; }
    char path[1024];
    snprintf(path, sizeof path, "%s/model.dump", argv[2]);
    FILE *dump = fopen(path, "wb");
    snprintf(path, sizeof path, "%s/model.taps", argv[2]);
    taps = fopen(path, "w");
    snprintf(path, sizeof path, "%s/model.pix", argv[2]);
    FILE *pix = pixevery ? fopen(path, "wb") : NULL;
    if (pix) mc_pix_rot(path, 90, 0, 0);
    if (!dump || !taps) { perror(argv[2]); return 1; }
    zx_power_on(roms.cpu);
    static uint16_t pic[2][224][256];
    static uint32_t rgb[224 * 256];
    for (uint32_t n = 1; n <= frames; n++) {
        while (!zx_run(UINT64_MAX)) {}
        if (pix) ref_draw(zx_video(), roms.prom, pic[n & 1]);
        if (pix && n % pixevery == 0) {
            const uint16_t *p = pic[~n & 1][0];
            for (int i = 0; i < 224 * 256; i++) rgb[i] = p[i] < 256 ? ref_rgb[p[i]] : 0;
            mc_pix(pix, n, 256, 224, rgb);
        }
        record(dump, n);                // (MAME sees a coin closed at its next look at the ports: after the record)
        for (int i = 0; i < s.n; i++)
            if (s.ev[i].frame == n) apply(s.ev[i].name, s.ev[i].value);
    }
    fclose(dump);
    fclose(taps);
    if (pix) fclose(pix);
    return 0;
}
