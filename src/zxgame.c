// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zxgame.c -- see zxgame.h
#include "zxgame.h"

#include "zxsnd.h"

arc_screen_t zx_screen;
arc_heal_t zx_heal;
static arc_sprites_t sprites;
static const uint8_t *prog;

void zx_port_w(int port, uint8_t d) { zxsnd_port(port, d); }

void zxgame_screen(void) {
    arc_screen_init(&zx_screen);
    arc_screen_sprites(&zx_screen, &sprites);
    arc_heal_init(&zx_heal);
}

void zxgame_init(const zx_roms_t *roms, const uint8_t *program, uint8_t *world) {
    prog = program;
    zxpic_init(&zx_screen, roms, world);
}

void zxgame_power_on(void) {
    zxsnd_reset();
    zx_sw00 = zx_sw01 = zx_start = 0;
    zx_power_on(prog);
}

void zxgame_again(void) {
    arc_heal_init(&zx_heal);
    zxpic_again();
}

size_t zxgame_list(const zxgame_in_t *in, uint8_t *out) {
    // player 2's port too: the cocktail table's, if the board ever reads it
    zx_sw00 = zx_sw01 = (uint8_t)((in->right ? ZX_RIGHT : 0) | (in->left ? ZX_LEFT : 0) | (in->down ? ZX_DOWN : 0) | (in->up ? ZX_UP : 0) |
                                  (in->fire ? ZX_FIRE : 0));
    zx_start = (uint8_t)((in->start1 ? 0x04 : 0) | (in->start2 ? 0x08 : 0));
    zx_coin(0, in->coin);
    while (!zx_run(UINT64_MAX)) {}
    const zx_video_t *const v = zx_video();
    zxpic_sprites(v);
    if (!arc_heal_busy(&zx_heal, &zx_screen)) zxpic_picture(v);
    uint8_t psg[ZXSND_BYTES];
    const int n = zxsnd_frame(psg);
    return arc_screen_plain_list_heal(&zx_screen, &zx_heal, out, psg, n, 8, 8);
}
