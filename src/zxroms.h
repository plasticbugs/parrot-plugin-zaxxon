// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zxroms.h -- the files of MAME's "zaxxon" set (zaxxon.cpp's ROM_START:
// Zaxxon, set 1, revision D), by size and CRC-32, and where each goes.
// The ROMs are the user's own. None are in this repository.
#pragma once
#include "arcade/arcroms.h"
#include "zx.h"

#define ZX_ROMS_N 17
static inline void zx_roms_list(arc_rom_t r[ZX_ROMS_N], zx_roms_t *z) {
    const arc_rom_t t[ZX_ROMS_N] = {
        {"zaxxon_rom3d.u27", 0x2000, 0x6e2b4a30, z->cpu},
        {"zaxxon_rom2d.u28", 0x2000, 0x1c9ea398, z->cpu + 0x2000},
        {"zaxxon_rom1d.u29", 0x1000, 0x1c123ef9, z->cpu + 0x4000},
        {"zaxxon_rom14.u68", 0x0800, 0x07bf8c52, z->tx},
        {"zaxxon_rom15.u69", 0x0800, 0xc215edcb, z->tx + 0x0800},
        {"zaxxon_rom6.u113", 0x2000, 0x6e07bb68, z->bg},
        {"zaxxon_rom5.u112", 0x2000, 0x0a5bce6a, z->bg + 0x2000},
        {"zaxxon_rom4.u111", 0x2000, 0xa5bf1465, z->bg + 0x4000},
        {"zaxxon_rom11.u77", 0x2000, 0xeaf0dd4b, z->spr},
        {"zaxxon_rom12.u78", 0x2000, 0x1c5369c7, z->spr + 0x2000},
        {"zaxxon_rom13.u79", 0x2000, 0xab4e8a9a, z->spr + 0x4000},
        {"zaxxon_rom8.u91", 0x2000, 0x28d65063, z->map},
        {"zaxxon_rom7.u90", 0x2000, 0x6284c200, z->map + 0x2000},
        {"zaxxon_rom10.u93", 0x2000, 0xa95e61fd, z->map + 0x4000},
        {"zaxxon_rom9.u92", 0x2000, 0x7e42691f, z->map + 0x6000},
        {"mro16.u76", 0x0100, 0x6cc6695b, z->prom},
        {"zaxxon.u72", 0x0100, 0xdeaa21f7, z->prom + 0x0100},
    };
    for (int i = 0; i < ZX_ROMS_N; i++) r[i] = t[i];
}
