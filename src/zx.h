// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zx.h -- Zaxxon's board (Sega, 1982): one Z80, its RAM, the coin latches,
// the 8255 that sets off the sound circuits and the video latches, as MAME
// 0.288's zaxxon.cpp has them (Nicola Salmoria). The picture is made
// elsewhere (zxpic.h), from zx_video_t.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ZX_HZ 3041250u                  // the Z80's clock: 48.66 MHz / 16
#define ZX_FRAME 50688u                 // its cycles a frame: 384 x 264 pixels at twice its clock

// The ROMs, as they are on the chips (zxroms.c reads them)
typedef struct {
    uint8_t cpu[0x6000];                // zaxxon_rom3d, 2d, 1d
    uint8_t tx[0x1000];                 // rom14, 15: the 256 characters, 2 planes
    uint8_t bg[0x6000];                 // rom6, 5, 4: the background's 1024 tiles, 3 planes
    uint8_t spr[0x6000];                // rom11, 12, 13: 64 sprites of 32 x 32, 3 planes
    uint8_t map[0x8000];                // rom8, 7 (tile numbers), 10, 9 (the rest and the colours)
    uint8_t prom[0x200];                // mro16 (256 colours), zaxxon.u72 (the characters' colours)
} zx_roms_t;

// What the picture is made from, as it is at a VBLANK
typedef struct {
    uint8_t vram[0x400];                // the characters, 32 x 32
    uint8_t spr[0x80];                  // 32 sprites (the board reads the lower half of the sprite RAM)
    uint16_t bg_pos;                    // 11 bits: the background's place, 2 lines a step
    uint8_t bg_on, bg_col, fg_col, flip; // (the colours: 0 or 0x80)
} zx_video_t;

// The inputs, pressed = 1, as the ports have them
#define ZX_RIGHT 0x01
#define ZX_LEFT  0x02
#define ZX_DOWN  0x04
#define ZX_UP    0x08
#define ZX_FIRE  0x10
extern uint8_t zx_sw00;                 // player 1: the bits above
extern uint8_t zx_sw01;                 // the cocktail cabinet's player 2
extern uint8_t zx_start;                // 0x04 start 1, 0x08 start 2
extern uint8_t zx_dsw02, zx_dsw03;      // the DIP switches
void zx_coin(int n, bool closed);       // coin switch n (0 A, 1 B, 2 service): latched as it closes

// power on: cpu is the program (0x6000 bytes, kept)
void zx_power_on(const uint8_t *cpu);
// run to a VBLANK or to the cycle `to` (zx_time()), whichever is first:
// true at a VBLANK, just before its interrupt
bool zx_run(uint64_t to);
uint64_t zx_time(void);                 // the Z80's cycles since power on
uint32_t zx_frames(void);               // VBLANKs since power on
const zx_video_t *zx_video(void);       // the board's own, live
const uint8_t *zx_ram(void);            // 6000-6FFF
const uint8_t *zx_spriteram(void);      // A000-A0FF

// The 8255's ports as the game writes them, the sound board's triggers
// (zxsnd.h). Called at each write, at zx_time(). port 0 A, 1 B, 2 C, 3 the
// control register.
extern void zx_port_w(int port, uint8_t d);

// for the Mac's compare with MAME
typedef struct { uint8_t int_on, coin[3]; } zx_latches_t;
void zx_latches(zx_latches_t *l);
