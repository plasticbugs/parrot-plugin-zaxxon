// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zxsnd.h -- Zaxxon's twelve sounds on the console's own sound chip.
//
// The board makes its sounds with analogue circuits. MAME has no model of
// them: it plays recordings, which aren't part of the ROM set and aren't
// this plugin's to give away. What's known is which bit of the 8255 sets
// off which sound, whether it lasts as long as the bit is low or plays
// once, and what its name on the schematics is (zaxxon_a.cpp, by Nicola
// Salmoria and Frank Palazzolo). The triggers here are those. The sounds
// are this plugin's own, made to suit the names: zaps, sirens and noise.
//
// They are tones and noise, not samples: the lists then have room for three
// times the picture, which is what makes the scroll smooth. The chip's
// third tone isn't heard. It sets the noise's pitch, so that the roar of
// the flight and the explosions each have their own and can fall.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum {                                  // (MAME's channels)
    ZXS_HOMING,                         // while its bit is low
    ZXS_BASE_MISSILE,                   // once
    ZXS_LASER,                          // while low: the force field
    ZXS_BATTLESHIP,                     // while low: the boss
    ZXS_S_EXP,                          // once: an enemy hit
    ZXS_M_EXP,                          // once, if it isn't playing: the player's plane
    ZXS_CANNON,                         // once: the player's shot
    ZXS_SHOT,                           // once: the enemy's, and a coin
    ZXS_ALARM2,                         // once: the target's in the cross
    ZXS_ALARM3,                         // once, if it isn't playing: fuel's low
    ZXS_SHIP_C,                         // while low: the flight
    ZXS_SHIP_D,                         // while low: the flight
    ZXS_N
};

void zxsnd_reset(void);
// a write to the 8255: port 0 A, 1 B, 2 C (its control register, 3, which
// clears the ports for a moment at power on, sets nothing off)
void zxsnd_port(int port, uint8_t d);
// the chip's bytes for the next frame, 60 a second (up to ZXSND_BYTES)
#define ZXSND_BYTES 12
int zxsnd_frame(uint8_t *out);
bool zxsnd_playing(int sound);
// a trigger's started (true) or stopped a sound: for the tests, or NULL
extern void (*zxsnd_trace)(int sound, bool on);
