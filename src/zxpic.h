// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zxpic.h -- Zaxxon's picture on the console.
//
// The arcade's picture is 224 x 256 with a play area of 216 x 224 that
// scrolls diagonally: all of it changes every other frame. Here the play
// area is at 3/4 (168 x 168), in the middle of the console's 256 x 192.
// The scores, the altitude meter, the enemy count, the ships and the fuel
// gauge keep the arcade's own size, around it, and stay still.
//
// What makes the scroll cheap enough to show every step of it:
//
//   - The background is one long strip (the "world", 4096 x 256). It's
//     made smaller once, at the start, and the board's diagonal shear is
//     applied to the small one, fixed to the world. A picture is then a
//     window on it that moves 2 pixels left and 1 down a step. Nothing in
//     it changes shape as it moves, and the lines along the flight's
//     direction (most of the floor's) stay the same bytes.
//   - Every 8 x 1 run of it a window can need is kept ready as the two
//     bytes the TMS9918 shows (a pattern and two colours), 590 KB in the
//     PSRAM, so drawing the background is copying 3,528 of them.
//   - A picture is made when the last one is all on the console. The lists
//     send what differs (arcscreen.h).
//
// The player's plane, its shadow, the shots and the target's cross are the
// console's own sprites: sharp over the bitmap's two colours a run, and
// they move 60 times a second whatever the background does. The rest of
// the board's sprites are drawn into the bitmap with the background.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "arcade/arcscreen.h"
#include "zx.h"

#define ZXPIC_WORLD_BYTES (1536u * 192u * 2u)   // of the PSRAM

// the picture's tables, from the ROMs; world is ZXPIC_WORLD_BYTES of the
// PSRAM (cached). The ROMs can be there too, and stay: the characters are
// read from them as they change.
void zxpic_init(arc_screen_t *s, const zx_roms_t *roms, uint8_t *world);
// a piece of the making of the sprites, then the world (8 ms each at the
// most on the cart); how much is done, 0-100
int zxpic_prepare(void);

// every VBLANK: the console's sprites
void zxpic_sprites(const zx_video_t *v);
// After it, with the last picture all sent (!s->dirty): draws the next one
// if anything moved. True if it drew one.
bool zxpic_picture(const zx_video_t *v);
// forget what's drawn (something else was on the screen)
void zxpic_again(void);

typedef struct {
    uint32_t pictures;                  // drawn
    uint32_t steps, skipped;            // the background's steps, and those no picture showed
    uint32_t hw, hw_full;               // sprites as the console's, and those drawn in the bitmap for want of room on a line
} zxpic_stats_t;
extern zxpic_stats_t zxpic_stats;
