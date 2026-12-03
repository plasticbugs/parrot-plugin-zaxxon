// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// bench.c -- what a list costs on the cart, with tools/armcount. A list is
// zxgame_list(): the board's frame, the picture, the sound, the list.
// bench.sh builds and runs it.
#include <stdint.h>
#include <string.h>

#include "arcade/arcroms.h"
#include "benchclock.h"
#include "cvpsram.h"
#include "zxgame.h"
#include "zxroms.h"

uint8_t bench_data[0x13000];            // the user's zaxxon.zip
uint8_t bench_play[18000];              // the controls, a byte a frame (inputs.py)

static uint8_t program[0x6000], buf[0x6000], out[4096];
static uint32_t at;

static void start(void) {
    zx_roms_t *const roms = (zx_roms_t *)(CVPSRAM_CACHED + ZXPIC_WORLD_BYTES);
    arc_rom_t list[ZX_ROMS_N];
    zx_roms_list(list, roms);
    arc_roms_take_mem(bench_data, arc_zip_size(bench_data, sizeof bench_data), list, ZX_ROMS_N, 0, buf, sizeof buf);
    memcpy(program, roms->cpu, sizeof program);
    zxgame_screen();
    zxgame_init(roms, program, CVPSRAM_CACHED);
    while (zxpic_prepare() < 100) {}
    zxgame_power_on();
}

static void bench_list(void) {
    if (!at) start();
    const uint8_t p = bench_play[at < sizeof bench_play ? at : sizeof bench_play - 1];
    at++;
    const zxgame_in_t in = {.right = p & 1, .left = p >> 1 & 1, .down = p >> 2 & 1, .up = p >> 3 & 1, .fire = p >> 4 & 1,
                            .start1 = p >> 5 & 1, .start2 = p >> 6 & 1, .coin = p >> 7 & 1};
    zxgame_list(&in, out);
}

// armcount.py stops at each call: the cycles since the last are one list's
void __attribute__((noinline)) bench_mark(void) { __asm volatile("" ::: "memory"); }

int main(void) {
    for (;;) {
        bench_list();
        bench_mark();
    }
}

extern uint32_t __stack_top;
void __attribute__((naked, noreturn)) _start(void) {
    __asm volatile("ldr sp, =__stack_top\n bl main\n b .");
}
// what newlib asks of a system without one
void *_sbrk(int n) { (void)n; return (void *)-1; }
