// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zxgame.h -- the game, a list at a time: the board for a frame, its
// picture, its sound and the list that takes them to the console. The
// plugin (main.c), the Mac's hosts and the speed bench all run this.
//
// A list is a plain one, a TV frame long (59.92 a second), and the board
// makes 60 frames a second, so each list runs one board frame: the game
// goes at 99.9% of the arcade's speed, and never skips or repeats a frame.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "arcade/arcscreen.h"
#include "zx.h"
#include "zxpic.h"

typedef struct {
    bool up, down, left, right, fire;   // the cabinet's stick: up (forward) dives, down (back) climbs
    bool start1, start2, coin;          // coin: the switch is closed
} zxgame_in_t;

extern arc_screen_t zx_screen;
extern arc_heal_t zx_heal;

void zxgame_screen(void);               // the screen's tables, black (before anything is drawn on it)
// the picture's tables (then zxpic_prepare() until 100). roms and world can
// be in the PSRAM; program is the board's program, roms->cpu, in RAM.
void zxgame_init(const zx_roms_t *roms, const uint8_t *program, uint8_t *world);
void zxgame_power_on(void);             // the board from power on, with its DIP switches as they are
void zxgame_again(void);                // something else was on the screen: draw everything again
size_t zxgame_list(const zxgame_in_t *in, uint8_t *out);       // the next list (CVF_LIST_MAX of room); its length
