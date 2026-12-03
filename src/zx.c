// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zx.c -- the board: see zx.h. The memory map, the two LS259 latches, the
// coin latches, the 8255 and the VBLANK interrupt follow MAME 0.288's
// zaxxon.cpp (Nicola Salmoria, BSD-3-Clause), the Z80 is lib/z80.
#include "zx.h"

#include <string.h>

#include "z80/z80.h"

uint8_t zx_sw00, zx_sw01, zx_start;
uint8_t zx_dsw02 = 0x7f, zx_dsw03 = 0x33;   // MAME's defaults

static struct {
    uint8_t ram[0x1000];
    uint8_t spriteram[0x100];
    zx_video_t v;
    uint8_t q1, q2;                     // the LS259s' outputs: U55 and U56
    uint8_t coin[3];
    uint8_t ppi[3], ppi_control;
    uint64_t base;                      // the cycles run before this slice
    uint64_t next_vblank;
    uint32_t frames;
} b;
static uint8_t nothing[256];            // unmapped reads (0)
static uint8_t sink[256];               // unmapped writes, and the ROM's

static uint8_t zx_rd(uint16_t a);
static void zx_wr(uint16_t a, uint8_t d);

#define Z80_CPUS 1
#define Z80_RD(cpu, a) zx_rd(a)
#define Z80_WR(cpu, a, d) zx_wr(a, d)
#ifdef ZX_TRACE
extern void zx_trace(void);
#define Z80_TRACE(cpu) zx_trace()
#endif
// The game's wait loops, taken whole (lib/z80/README.md, "Wait loops")
#define ZX_LOOPS 8
static uint8_t loop_at[256];            // a loop starts at xx(low byte): its number + 1
static void zx_idle(uint16_t pc);
#define Z80_IDLE_IF(cpu, pc) (loop_at[(pc) & 0xff])
#define Z80_IDLE(cpu, pc) zx_idle(pc)
#include "z80/z80.c"

static struct { uint16_t at; z80_wait_t w; } loops[ZX_LOOPS];
static void zx_idle(uint16_t pc) {
    const int i = loop_at[pc & 0xff] - 1;
    if (loops[i].at == pc) z80_idle_wait(0, &loops[i].w);
}
static void find_loops(const uint8_t *cpu) {
    static const uint16_t at[] = {0x0072, 0x199C};
    memset(loop_at, 0, sizeof loop_at);
    int n = 0;
    for (size_t i = 0; i < sizeof at / sizeof at[0]; i++)
        if (at[i] && z80_wait_loop_at(cpu + at[i], 8, at[i], &loops[n].w)) {
            loops[n].at = at[i];
            loop_at[at[i] & 0xff] = (uint8_t)++n;
        }
}

// ---- the latches --------------------------------------------------------------------
static void latch1_w(int bit, int d) {          // U55: coin enables, counters, flip
    const uint8_t q = (uint8_t)((b.q1 & ~(1 << bit)) | d << bit);
    if (q == b.q1) return;
    b.q1 = q;
    if (bit < 3) {
        for (int n = 0; n < 3; n++)
            if (!(q >> n & 1)) b.coin[n] = 0;
    } else if (bit == 6) {
        b.v.flip = !d;
    }
}
static void latch2_w(int bit, int d) {          // U56: the interrupt's enable, the colours and the background
    const uint8_t q = (uint8_t)((b.q2 & ~(1 << bit)) | d << bit);
    if (q == b.q2) return;
    b.q2 = q;
    if (bit == 0) {
        if (!d) z80_set_irq(0, 0);
    } else if (bit == 1) {
        b.v.fg_col = (uint8_t)(d << 7);
    } else if (bit == 6) {
        b.v.bg_col = (uint8_t)(d << 7);
    } else if (bit == 7) {
        b.v.bg_on = (uint8_t)d;
    }
}

void zx_coin(int n, bool closed) {
    static bool was[3];
    if (closed && !was[n] && (b.q1 >> n & 1)) b.coin[n] = 1;
    was[n] = closed;
}

// ---- the 8255, in mode 0 with its ports as outputs (all the game sets) ------------------
static void ppi_w(int r, uint8_t d) {
    if (r < 3) {
        b.ppi[r] = d;
    } else if (d & 0x80) {                      // a mode set clears the outputs
        b.ppi_control = d;
        memset(b.ppi, 0, sizeof b.ppi);
    } else {                                    // a bit of port C
        const int bit = d >> 1 & 7;
        b.ppi[2] = (uint8_t)((b.ppi[2] & ~(1 << bit)) | (d & 1) << bit);
    }
    zx_port_w(r, d);
}

// ---- the bus, where no page is set ------------------------------------------------------
static uint8_t zx_rd(uint16_t a) {
    if ((a & 0xe700) == 0xc000) {               // C000-C003, mirrored by 18FC
        switch (a & 3) {
        case 0: return zx_sw00;
        case 1: return zx_sw01;
        case 2: return zx_dsw02;
        default: return zx_dsw03;
        }
    }
    if ((a & 0xe700) == 0xc100) return (uint8_t)(zx_start | b.coin[0] << 5 | b.coin[1] << 6 | b.coin[2] << 7);
    if ((a & 0xe0fc) == 0xe03c) return (a & 3) < 3 ? b.ppi[a & 3] : b.ppi_control;
    return 0;
}
static void zx_wr(uint16_t a, uint8_t d) {
    if ((a & 0xe700) == 0xc000) {
        latch1_w(a & 7, d & 1);
    } else if ((a & 0xe0fc) == 0xe03c) {
        ppi_w(a & 3, d);
    } else if ((a & 0xe0f4) == 0xe0f0) {        // E0F0-E0F3 and E0F8-E0FB, mirrored by 1F00
        const int a3 = a >> 3 & 1;
        latch2_w(a3 << 2 | (a & 3), d & 1);
        if (a3 && !(a & 2))
            b.v.bg_pos = a & 1 ? (uint16_t)((b.v.bg_pos & 0x0ff) | (d << 8 & 0x700)) : (uint16_t)((b.v.bg_pos & 0x700) | d);
    }
}

void zx_power_on(const uint8_t *cpu) {
    memset(&b, 0, sizeof b);
    for (int p = 0; p < 0x100; p++) {
        const uint8_t *r = nothing;
        uint8_t *w = sink;
        if (p < 0x60) r = cpu + (p << 8);
        else if (p < 0x70) r = w = b.ram + ((p - 0x60) << 8);
        else if (p >= 0x80 && p < 0xa0) r = w = b.v.vram + ((p & 3) << 8);
        else if (p >= 0xa0 && p < 0xc0) r = w = b.spriteram;
        else if (p >= 0xc0) r = NULL, w = NULL;
        z80_rd_page[0][p] = r;
        z80_wr_page[0][p] = w;
    }
    find_loops(cpu);
    z80_start(0);
    z80_reset(0);
    b.v.flip = 1;                               // (the latches' reset: every output 0)
    b.next_vblank = ZX_FRAME;
}

uint64_t zx_time(void) { return b.base + (uint64_t)z80_done(0); }
uint32_t zx_frames(void) { return b.frames; }
const uint8_t *zx_ram(void) { return b.ram; }
const uint8_t *zx_spriteram(void) { return b.spriteram; }
const zx_video_t *zx_video(void) { return &b.v; }
void zx_latches(zx_latches_t *l) {
    l->int_on = b.q2 & 1;
    memcpy(l->coin, b.coin, 3);
}

bool zx_run(uint64_t to) {
    static bool in_vblank;                      // the last call stopped at a VBLANK: its interrupt is due now
    if (!b.frames && !b.base) in_vblank = false;
    if (in_vblank) {
        in_vblank = false;
        if (b.q2 & 1) z80_set_irq(0, 1);
    }
    const uint64_t end = to < b.next_vblank ? to : b.next_vblank;
    while (b.base < end) {
        const int n = z80_run(0, (int)(end - b.base));
        b.base += (uint64_t)n;
    }
    if (b.base < b.next_vblank) return false;
    b.next_vblank += ZX_FRAME;
    b.frames++;
    memcpy(b.v.spr, b.spriteram, sizeof b.v.spr);
    in_vblank = true;
    return true;
}
