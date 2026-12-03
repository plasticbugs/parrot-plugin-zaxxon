// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart
//
// Zaxxon (1982) on the ColecoVision, from the player's own ROM set.
//
// zx.c is the board, zxpic.c its picture on the console, zxsnd.c its
// sounds, and zxgame.c puts a list together from them. This file is the
// rest: the ROMs from the card, the messages, the controls, the DIP page
// and the note on the menu's bottom line.
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"

#include "arcade/arcroms.h"
#include "arcade/arcrun.h"
#include "cvdiag.h"
#include "cvframes.h"
#include "cvinput.h"
#include "cvpsram.h"
#include "cvsd.h"
#include "cvusb.h"
#include "dips/dipsarc.h"
#include "dips/dipscard.h"
#include "font8.h"
#include "gbkernel.h"
#include "handoff.h"
#include "zaxxon_dips.h"
#include "zxgame.h"
#include "zxroms.h"

static uint8_t list[CVF_LIST_MAX];
static uint8_t program[0x6000];         // the board's, in RAM: the rest of its ROMs are in the PSRAM
#define ROMS ((zx_roms_t *)(CVPSRAM_CACHED + ZXPIC_WORLD_BYTES))
static fs_t fs;
static dips_t dips;
static char folder[FS_LNAME];
static uint8_t sector[512];
static arc_late_t late;
static arc_coin_t coin;

// the sound off, every list
static const uint8_t quiet[] = {0x9F, 0xBF, 0xDF, 0xFF};

// ---- the console -------------------------------------------------------------------------
static void tick(void) {
    cvf_task(time_us_32());
    cvusb_task();
}
static void send(size_t n) {
    while (!cvf_publish(list, n)) tick();
    arc_late_published(&late);
    tick();
}

// ---- messages ------------------------------------------------------------------------------
static void text(int row, const char *s, uint8_t colour) {
    char line[33];
    const int len = (int)strlen(s), at = len < 32 ? (32 - len) / 2 : 0;
    memset(line, ' ', 32);
    memcpy(line + at, s, (size_t)(len < 32 ? len : 32));
    line[32] = 0;
    dips_arc_text(&zx_screen, 0, row, line, colour);
}
static void show(void) { send(arc_screen_plain_list(&zx_screen, list, quiet, sizeof quiet)); }

// a message, for good: RESET goes back to the menu
static void __attribute__((noreturn)) stop(const char *note, const char *const lines[], int n) {
    cvf_note(note);
    for (int r = 5; r < 24; r++) text(r, "", 15);
    for (int i = 0; i < n; i++) text(7 + 2 * i, lines[i], i ? 14 : 15);
    text(21, "RESET: BACK TO THE MENU", 14);
    for (;;) show();
}

// ---- the start -----------------------------------------------------------------------------
static uint8_t buf[0x6000];             // a zip's directory and a packed ROM at a time

static void read_roms(void) {
    static const char *const no_psram[] = {"THE CART'S PSRAM DOESN'T ANSWER", "THIS PLUGIN NEEDS IT"};
    if (!cvpsram_init()) stop("ZAXXON: no PSRAM", no_psram, 2);
    static const char *const no_card[] = {"NO SD CARD", "PUT THE CARD BACK IN THE CART", "AND START AGAIN"};
    if (!cvsd_card_in() || !cvsd_init() || fs_mount(&fs, cvsd_read) != FS_OK) stop("ZAXXON: no card", no_card, 3);
    fs.write = cvsd_write;              // (the DIP switches' file)
    arc_rom_t want[ZX_ROMS_N];
    zx_roms_list(want, ROMS);
    bool menu;
    const uint32_t found = arc_roms_need(&fs, 0, CVPLUGIN_NEED0, "/ZAXXON", "/ZAXXON.ZIP", want, ZX_ROMS_N, buf, sizeof buf, tick, &menu);
    if (found == ARC_ROMS_ALL(ZX_ROMS_N)) {
        memcpy(program, ROMS->cpu, sizeof program);
        return;
    }
    if (menu) cvsd_need_bad(0);         // (the menu asks for another set next time)
    const char *first;
    const int missing = arc_roms_missing(want, ZX_ROMS_N, found, &first);
    static char count[33], which[33], note[33];
    snprintf(count, sizeof count, "%d OF ITS %d ROMS ARE MISSING", missing, ZX_ROMS_N);
    snprintf(which, sizeof which, "THE FIRST: %s", first);
    snprintf(note, sizeof note, "ZAXXON: %d ROMs missing", missing);
    const char *const lines[] = {count, which, "PUT MAME'S SET ON THE CARD:", "/ARCADE/ZAXXON.ZIP"};
    stop(note, lines, 4);
}

static void make_world(void) {
    zxgame_init(ROMS, program, CVPSRAM_CACHED);
    int shown = -1;
    for (int done = 0; done < 100;) {
        done = zxpic_prepare();
        tick();
        if (done / 4 == shown) continue;
        shown = done / 4;
        char bar[27];
        for (int i = 0; i < 25; i++) bar[i] = i < shown ? '#' : '.';
        bar[25] = 0;
        text(14, bar, 7);
        show();
    }
}

// ---- the DIP page: keypad 3, or a pad's Home -----------------------------------------------
static void set_switches(void) {
    zx_dsw02 = dips_port(&dips, 0, zx_dsw02);
    zx_dsw03 = dips_port(&dips, 1, zx_dsw03);
}
static void page_open(void *ctx) {
    (void)ctx;
    dips_arc_open(&zx_screen);
}
static void page_list(void *ctx) {
    (void)ctx;
    send(dips_arc_list(&dips, &zx_screen, list, quiet, sizeof quiet));
}
static void page_back(void *ctx, bool changed) {
    (void)ctx;
    if (changed) {
        if (!dips.saved) cvf_note("ZAXXON: settings not saved");
        set_switches();
        zxgame_power_on();              // (the board reads them at power on)
    }
    zxgame_again();
    arc_late_start(&late, cvf_frames(), cvf_waiting());
}
static const dips_calls_t page = {page_open, page_list, page_back};

// ---- the controls --------------------------------------------------------------------------
// The console's controller 1, and either USB pad (two players take turns
// on the cabinet's one stick). Returns the DIP page's keys.
static unsigned controls(zxgame_in_t *in) {
    uint8_t joy, fire, lines;
    cvf_input(&joy, &fire, &lines);
    const int key = cvin_decode_key(lines);
    in->up = !(joy & 1);
    in->right = !(joy & 2);
    in->down = !(joy & 4);
    in->left = !(joy & 8);
    in->fire = (fire & 3) != 3;
    bool put = key == CVIN_STAR || key == CVIN_HASH, home = false;
    in->start1 = key == 1;
    in->start2 = key == 2;
    for (int n = 0; n < CVUSB_PAD_MAX; n++) {
        gamepad_t p;
        if (!cvusb_pad(n, &p)) continue;
        enum { TILT = 800 };            // of 2047
        in->up |= (p.buttons & GP_UP) || p.ly > TILT;
        in->down |= (p.buttons & GP_DOWN) || p.ly < -TILT;
        in->left |= (p.buttons & GP_LEFT) || p.lx < -TILT;
        in->right |= (p.buttons & GP_RIGHT) || p.lx > TILT;
        in->fire |= (p.buttons & (GP_SOUTH | GP_EAST | GP_WEST | GP_NORTH)) != 0;
        put |= (p.buttons & GP_MINUS) != 0;
        if (p.buttons & GP_PLUS) *(n ? &in->start2 : &in->start1) = true;
        home |= (p.buttons & GP_HOME) != 0;
    }
    in->coin = put;
    return dips_keys(in->up, in->down, in->left, in->right, in->fire, key, -1, home);
}

int main(void) {
    static const cvf_config_t cfg = {gbkernel_bin, GBKERNEL_BIN_LEN, handoff_bin, HANDOFF_BIN_LEN};
    cvf_start(&cfg);
    cvd_start();
    cvf_note("ZAXXON");
    cvusb_start();
    zxgame_screen();
    dips_arc_open(&zx_screen);          // (black)
    text(4, "ZAXXON", 15);
    text(12, "GETTING THE GROUND READY", 14);
    show();
    read_roms();
    make_world();
    dips_init(&dips, &zaxxon_dips);
    const char *const where = dips_folder(&fs, NULL, folder);
    if (dips_load(&dips, &fs, where, sector)) set_switches();
    zxgame_power_on();
    zxgame_again();

    uint32_t t_note = time_us_32(), pictures = 0, worst = 0;
    arc_late_start(&late, cvf_frames(), cvf_waiting());
    for (;;) {
        zxgame_in_t in;
        const unsigned keys = controls(&in);
        if (!dips_frame(&dips, keys, &fs, where, sector, &page, NULL)) continue;
        in.coin = arc_coin(&coin, in.coin);
        const uint32_t t0 = time_us_32();
        const size_t n = zxgame_list(&in, list);
        const uint32_t took = time_us_32() - t0;
        if (took > worst) worst = took;
        send(n);
        if (time_us_32() - t_note < 1000000) continue;
        // the note, once a second: pictures a second, lists the console ran
        // again because the next was late, and the longest a list took
        t_note += 1000000;
        static char note[80];
        snprintf(note, sizeof note, "ZAXXON %lu/s %lu late %lu.%lums", (unsigned long)(zxpic_stats.pictures - pictures),
                 (unsigned long)arc_late(&late, cvf_frames(), cvf_waiting()), (unsigned long)(worst / 1000), (unsigned long)(worst / 100 % 10));
        note[32] = 0;                   // (as much as the menu shows)
        cvf_note(note);
        pictures = zxpic_stats.pictures;
    }
}
