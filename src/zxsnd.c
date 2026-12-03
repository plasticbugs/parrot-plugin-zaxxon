// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// zxsnd.c -- see zxsnd.h. A tone's pitch is 111,861 Hz over its period
// (1-1023), and an attenuation step is 2 dB (15: silent).
#include "zxsnd.h"

#include <string.h>

static struct {
    uint8_t port[3];
    uint8_t vol;                        // the flight's: 0-3, 3 the loudest
    bool on[ZXS_N];
    uint16_t t[ZXS_N];                  // frames since it started
    uint8_t beat;                       // counts frames: the alarm's trill, which goes on however often it's set off again
    uint8_t noise;                      // the noise's kind has been written
} s;

void (*zxsnd_trace)(int sound, bool on);

void zxsnd_reset(void) {
    memset(&s, 0, sizeof s);
    memset(s.port, 0xFF, sizeof s.port);
}

static void start(int k) {
    s.on[k] = true;
    s.t[k] = 0;
    if (zxsnd_trace) zxsnd_trace(k, true);
}
static void stop(int k) {
    s.on[k] = false;
    if (zxsnd_trace) zxsnd_trace(k, false);
}

// zaxxon_a.cpp's zaxxon_sound_a_w, _b_w and _c_w
void zxsnd_port(int port, uint8_t d) {
    static const struct { uint8_t port, bit; uint8_t sound; enum { LOOP, AGAIN, ONCE } how; } trig[] = {
        {0, 0x04, ZXS_SHIP_C, LOOP}, {0, 0x08, ZXS_SHIP_D, LOOP}, {0, 0x10, ZXS_HOMING, LOOP}, {0, 0x20, ZXS_BASE_MISSILE, AGAIN},
        {0, 0x40, ZXS_LASER, LOOP}, {0, 0x80, ZXS_BATTLESHIP, LOOP}, {1, 0x10, ZXS_S_EXP, AGAIN}, {1, 0x20, ZXS_M_EXP, ONCE},
        {1, 0x80, ZXS_CANNON, AGAIN}, {2, 0x01, ZXS_SHOT, AGAIN}, {2, 0x04, ZXS_ALARM2, AGAIN}, {2, 0x08, ZXS_ALARM3, ONCE}};
    if (port > 2) return;
    const uint8_t diff = d ^ s.port[port];
    s.port[port] = d;
    if (port == 0) s.vol = d & 3;
    for (unsigned i = 0; i < sizeof trig / sizeof trig[0]; i++) {
        if (trig[i].port != port || !(diff & trig[i].bit)) continue;
        const int k = trig[i].sound;
        if (d & trig[i].bit) {
            if (trig[i].how == LOOP) stop(k);
        } else if (trig[i].how != ONCE || !s.on[k]) {
            start(k);
        }
    }
}

bool zxsnd_playing(int k) { return s.on[k]; }

typedef struct { int period, att; } note_t;

// each sound at frame t of it; false: it's over
static bool sound(int k, int t, note_t *n) {
    switch (k) {
    case ZXS_CANNON:                    // a zap: 2,400 Hz down to 300 in a seventh of a second
        n->period = 46 + 5 * t * t;
        n->att = 1 + t;
        return t < 9;
    case ZXS_SHOT:                      // a lower one, slower
        n->period = 130 + 28 * t;
        n->att = 1 + t * 3 / 4;
        return t < 14;
    case ZXS_ALARM2:                    // a quick trill
        n->period = s.beat / 3 & 1 ? 79 : 94;
        n->att = 4;
        return t < 6;
    case ZXS_ALARM3:                    // three beeps
        n->period = 140;
        n->att = t % 12 < 8 ? 2 : 15;
        return t < 36;
    case ZXS_HOMING: {                  // a siren
        const int w = t % 16;
        n->period = 110 + 9 * (w < 8 ? w : 16 - w);
        n->att = 4;
        return true;
    }
    case ZXS_LASER: {                   // a buzz, 120 to 360 Hz, a new pitch each frame
        static const uint16_t p[4] = {932, 466, 621, 311};
        n->period = p[t & 3];
        n->att = t & 8 ? 5 : 3;
        return true;
    }
    case ZXS_BATTLESHIP: {              // whoops, from 140 to 450 Hz
        const int w = t % 24;
        n->period = 800 - 23 * w;
        n->att = w < 18 ? 3 : w - 15;
        return true;
    }
    // the noise: the period is its clock's
    case ZXS_S_EXP:                     // a burst that falls for half a second
        n->period = 20 + 7 * t;
        n->att = t < 4 ? 0 : (t - 2) / 2;
        return t < 28;
    case ZXS_M_EXP:                     // a long one, with a second burst in it
        n->period = t < 14 ? 30 + 10 * t : 60 + 6 * (t - 14);
        n->att = t < 14 ? t / 3 : (t - 14) / 7;
        return t < 112;
    case ZXS_BASE_MISSILE:              // a rush that rises as it goes off
        n->period = t < 50 ? 170 - 3 * t : 20;
        n->att = t < 8 ? 8 - t / 2 : t < 34 ? 4 : 4 + (t - 34) / 3;
        return t < 60;
    case ZXS_SHIP_C:                    // the flight: a steady roar,
        n->period = 60 + (t & 2);
        n->att = 6 + (3 - s.vol);
        return true;
    case ZXS_SHIP_D: {                  // and a deeper one that comes and goes
        const int w = t / 6 % 8;
        n->period = 190 + 6 * (w < 4 ? w : 8 - w);
        n->att = 5 + (3 - s.vol) + (w >= 3 && w <= 5);
        return true;
    }
    }
    return false;
}

static int tone(uint8_t *out, int ch, const note_t *n) {
    out[0] = (uint8_t)(0x80 | ch << 5 | (n->period & 15));
    out[1] = (uint8_t)(n->period >> 4 & 63);
    out[2] = (uint8_t)(0x90 | ch << 5 | (n->att > 15 ? 15 : n->att));
    return 3;
}

int zxsnd_frame(uint8_t *out) {
    // the tones' two voices: the shots have the first, the sirens and
    // alarms the second, and the first as well when there's no shot; the
    // noise has one sound at a time. The most important first.
    static const uint8_t alarms[] = {ZXS_ALARM3, ZXS_ALARM2, ZXS_HOMING, ZXS_BATTLESHIP, ZXS_LASER};
    static const uint8_t noises[] = {ZXS_M_EXP, ZXS_S_EXP, ZXS_BASE_MISSILE, ZXS_SHIP_D, ZXS_SHIP_C};
    note_t v[3] = {{1, 15}, {1, 15}, {1, 15}}, n;
    bool have[3] = {false, false, false};
    note_t now[ZXS_N];
    s.beat++;
    for (int k = 0; k < ZXS_N; k++) {
        if (!s.on[k]) continue;
        if (!sound(k, s.t[k], &n)) {
            s.on[k] = false;
            continue;
        }
        now[k] = n;
        s.t[k]++;
    }
    // (of two shots the one that started last)
    const int shot = s.on[ZXS_SHOT] && (!s.on[ZXS_CANNON] || s.t[ZXS_SHOT] < s.t[ZXS_CANNON]) ? ZXS_SHOT : ZXS_CANNON;
    if (s.on[shot]) v[0] = now[shot], have[0] = true;
    for (unsigned i = 0; i < sizeof alarms; i++) {
        if (!s.on[alarms[i]]) continue;
        const int ch = !have[1] ? 1 : !have[0] ? 0 : -1;
        if (ch < 0) break;
        v[ch] = now[alarms[i]];
        have[ch] = true;
    }
    bool fresh = false;
    for (unsigned i = 0; i < sizeof noises && !have[2]; i++)
        if (s.on[noises[i]]) v[2] = now[noises[i]], have[2] = true, fresh = s.t[noises[i]] == 1;
    int o = tone(out, 0, &v[0]);
    o += tone(out + o, 1, &v[1]);
    const note_t clock = {v[2].period, 15};
    o += tone(out + o, 2, &clock);
    // white noise at the third tone's rate. Writing its kind starts it
    // again, which is heard in the middle of a sound, so only in silence and
    // as one starts (a byte the console misread is put right then).
    if (!s.noise || !have[2] || fresh) {
        out[o++] = 0xE7;
        s.noise = 1;
    }
    out[o++] = (uint8_t)(0xF0 | (v[2].att > 15 ? 15 : v[2].att));
    return o;
}
