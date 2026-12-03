// zaxxon_dips.h -- made by tools/mkdips.py from MAME 0.288's zaxxon (Zaxxon (set 1, rev D)); don't edit.
// Its ports: 0 DSW02, 1 DSW03.
// Command: tools/mkdips.py zaxxon --title ZAXXON -o src/zaxxon_dips.h
#pragma once
#include "dips/dips.h"

static const dips_switch_t zaxxon_dips_sw[] = {
    {"BONUS LIFE", 0, 0x03, 0, 4},   // DSW02 Bonus Life
    {"LIVES", 0, 0x30, 4, 4},   // DSW02 Lives
    {"SOUND", 0, 0x40, 8, 2},   // DSW02 Sound
    {"COIN A", 1, 0xf0, 10, 16},   // DSW03 Coin A
};

static const dips_option_t zaxxon_dips_opt[] = {
    {0x03, DIPS_ALWAYS, 0, 0, "10000"},
    {0x01, DIPS_ALWAYS, 0, 0, "20000"},
    {0x02, DIPS_ALWAYS, 0, 0, "30000"},
    {0x00, DIPS_ALWAYS, 0, 0, "40000"},
    {0x30, DIPS_ALWAYS, 0, 0, "3"},
    {0x10, DIPS_ALWAYS, 0, 0, "4"},
    {0x20, DIPS_ALWAYS, 0, 0, "5"},
    {0x00, DIPS_ALWAYS, 0, 0, "FREE PLAY"},
    {0x00, DIPS_ALWAYS, 0, 0, "OFF"},
    {0x40, DIPS_ALWAYS, 0, 0, "ON"},
    {0xf0, DIPS_ALWAYS, 0, 0, "4 COINS/1 CREDIT"},
    {0x70, DIPS_ALWAYS, 0, 0, "3 COINS/1 CREDIT"},
    {0xb0, DIPS_ALWAYS, 0, 0, "2 COINS/1 CREDIT"},
    {0x60, DIPS_ALWAYS, 0, 0, "2C/1C 5C/3C 6C/4C"},
    {0xa0, DIPS_ALWAYS, 0, 0, "2C/1C 3C/2C 4C/3C"},
    {0x30, DIPS_ALWAYS, 0, 0, "1 COIN/1 CREDIT"},
    {0x20, DIPS_ALWAYS, 0, 0, "1C/1C 5C/6C"},
    {0xc0, DIPS_ALWAYS, 0, 0, "1C/1C 4C/5C"},
    {0x40, DIPS_ALWAYS, 0, 0, "1C/1C 2C/3C"},
    {0xd0, DIPS_ALWAYS, 0, 0, "1 COIN/2 CREDITS"},
    {0x80, DIPS_ALWAYS, 0, 0, "1C/2C 5C/11C"},
    {0x00, DIPS_ALWAYS, 0, 0, "1C/2C 4C/9C"},
    {0x50, DIPS_ALWAYS, 0, 0, "1 COIN/3 CREDITS"},
    {0x90, DIPS_ALWAYS, 0, 0, "1 COIN/4 CREDITS"},
    {0x10, DIPS_ALWAYS, 0, 0, "1 COIN/5 CREDITS"},
    {0xe0, DIPS_ALWAYS, 0, 0, "1 COIN/6 CREDITS"},
};

static const dips_game_t zaxxon_dips = {
    "ZAXXON", "zaxxon", 2, 4, 0,
    {0x7f, 0x33},
    {0x73, 0xf0},
    zaxxon_dips_sw, zaxxon_dips_opt,
};
