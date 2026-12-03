// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// snd_host.c -- the sounds on the Mac.
//
//   snd_host wav DIR          a WAV of each sound alone, named after it (sim/psg.c makes them)
//   snd_host triggers TAPS    the sounds a log of the board's port writes sets off
//                             (zx_host's or MAME's taps file), a line each:
//                             frame, sound, 1 on or 0 off
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sim.h"
#include "zxsnd.h"

static const char *const name[ZXS_N] = {"homing-missile", "base-missile", "laser-force-field", "battleship-boss", "s-exp-enemy-hit", "m-exp-plane-lost",
                                        "cannon-player-shot", "shot-enemy-and-coin", "alarm2-target-lock", "alarm3-low-fuel", "ship-c-flight", "ship-d-flight"};
// port, bit
static const uint8_t bit[ZXS_N][2] = {{0, 0x10}, {0, 0x20}, {0, 0x40}, {0, 0x80}, {1, 0x10}, {1, 0x20}, {1, 0x80}, {2, 0x01}, {2, 0x04}, {2, 0x08}, {0, 0x04}, {0, 0x08}};
#define RATE 44100

static void put32(FILE *f, uint32_t v) { for (int i = 0; i < 4; i++) fputc((int)(v >> (8 * i) & 255), f); }
static void put16(FILE *f, uint32_t v) { for (int i = 0; i < 2; i++) fputc((int)(v >> (8 * i) & 255), f); }

static int wavs(const char *dir) {
    for (int k = 0; k < ZXS_N; k++) {
        static int16_t pcm[RATE * 4];
        int n = 0;
        psg_t p;
        psg_init(&p, RATE);
        zxsnd_reset();
        const bool loop = k == ZXS_HOMING || k == ZXS_LASER || k == ZXS_BATTLESHIP || k >= ZXS_SHIP_C;
        const int frames = loop ? 150 : 180;
        for (int f = 0; f < frames; f++) {
            const bool hit = loop ? f == 6 : k == ZXS_ALARM2 ? f >= 6 && f < 66 : k == ZXS_CANNON || k == ZXS_SHOT || k == ZXS_S_EXP ? f == 6 || f == 66 || f == 96 : f == 6;
            const uint8_t off = 0xFF, on = (uint8_t)~bit[k][1];
            if (hit) zxsnd_port(bit[k][0], on);
            if ((hit && !loop) || (loop && f == 135)) zxsnd_port(bit[k][0], off);
            uint8_t b[ZXSND_BYTES];
            const int m = zxsnd_frame(b);
            for (int i = 0; i < m; i++) psg_write(&p, b[i]);
            const int to = (int)((f + 1) * (double)RATE / 59.92);
            psg_render(&p, pcm + n, to - n);
            n = to;
        }
        char path[600];
        snprintf(path, sizeof path, "%s/%s.wav", dir, name[k]);
        FILE *o = fopen(path, "wb");
        if (!o) { perror(path); return 1; }
        fputs("RIFF", o); put32(o, 36 + 2 * (uint32_t)n); fputs("WAVEfmt ", o); put32(o, 16); put16(o, 1); put16(o, 1); put32(o, RATE); put32(o, RATE * 2);
        put16(o, 2); put16(o, 16); fputs("data", o); put32(o, 2 * (uint32_t)n);
        fwrite(pcm, 2, (size_t)n, o);
        fclose(o);
    }
    return 0;
}

static unsigned frame;
static void trace(int k, bool on) { printf("%u %s %d\n", frame, name[k], on); }

static int triggers(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return 1; }
    char l[200];
    unsigned at = 0;
    zxsnd_reset();
    zxsnd_trace = trace;
    while (fgets(l, sizeof l, f)) {
        unsigned fr, a, d;
        if (sscanf(l, "snd2 %u %x %x", &fr, &a, &d) != 3) continue;
        uint8_t b[ZXSND_BYTES];
        while (at < fr) at++, zxsnd_frame(b);
        frame = fr;
        zxsnd_port((int)(a & 3), (uint8_t)d);
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "wav")) return wavs(argv[2]);
    if (argc == 3 && !strcmp(argv[1], "triggers")) return triggers(argv[2]);
    fprintf(stderr, "snd_host wav DIR | triggers TAPS\n");
    return 2;
}
