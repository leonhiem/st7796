/*
 * test_display.c - host test of input/display.c: runs it against
 * fake_st7796.c (a framebuffer instead of SPI) and checks the pixels.
 * Covers the baby pictures (states, the probe and its blink), the APGAR
 * clock (start/pause/continue/reset), the AUTO/MANUAL mode word, the
 * 480x320 landscape layout (nothing off screen, the dividers, the text
 * grid centred) and the panel (setpoint, heater percent + vertical
 * bargraph).
 * Build and run: make -C tests/host check
 */
#include <stdio.h>
#include <string.h>
#include "display.h"
#include "st7796.h"
#include "apgar_timer.h"
#include "baby.h"
#include "gfx.h"
#include "icons.h"
#include "panel.h"
/* the generated sizes (the bitmap headers themselves define arrays, so
 * including them here would define them twice) */
#define DIGIT_W 20
#define DIGIT_H 32
#define COLON_W 12
#define FONT_W  12
#define FONT_H  20
extern uint16_t fb[ST7796_HEIGHT][ST7796_WIDTH];
extern int offscreen_blits;
extern int backlight;                 /* fake_st7796.c: -1 never set, 0 off, 1 on */
#define MODE_W 62                     /* the mode words' cell (icon_bitmaps.h) */
extern const uint16_t icon_auto_on[MODE_W * ICON_H], icon_manual_on[MODE_W * ICON_H];

/* layout, as in display.c */
#define DIV_X    66
#define PIC_X    67                   /* the picture: 323x262 at (67, 0) */
#define COL_X    390                  /* divider: picture | heater column */
#define BOT_Y    262                  /* divider: picture | bottom row */
#define AP_X     150                  /* divider: APGAR | mode word */
#define SET_X    260                  /* divider: mode word | SET */
#define MODE_X   (AP_X + 1 + (SET_X - AP_X - 1 - MODE_W) / 2)   /* 174: the mode word, bottom row */
#define MODE_Y   (BOT_Y + 1 + (ST7796_HEIGHT - BOT_Y - 1 - ICON_H) / 2)
#define SP_W     30                   /* panel_bitmaps.h */
#define SP_H     48
#define SP_DOT_W 13
static const panel_t PANEL = {
    .heater = { COL_X + 1, 0, ST7796_WIDTH - COL_X - 1, BOT_Y },
    .set    = { SET_X + 1, BOT_Y + 1, ST7796_WIDTH - SET_X - 1, ST7796_HEIGHT - BOT_Y - 1 },
};
/* bargraph segments, as panel.c: stacked, segment 0 at the bottom */
#define SEG_X    (PANEL.heater.x0 + PANEL.heater.w / 2 - PANEL_SEG_W / 2)
#define SEG_Y(i) (PANEL_BAR_Y + PANEL_BAR_H - PANEL_SEG_H - (i) * (PANEL_SEG_H + PANEL_SEG_GAP))

/* the APGAR block (92 timer + 8 + 32 clock) centred in x 67..259 */
#define CX ((AP_X - 132) / 2 + 46)    /* the APGAR block (92 + 8 + 32) centred in x 0..149 */
#define TX (CX - (DIGIT_W*4+COLON_W)/2)
#define TY (BOT_Y + 1 + (ST7796_HEIGHT - BOT_Y - 1 - DIGIT_H) / 2)
#define TW (DIGIT_W*4+COLON_W)
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint16_t saved[ST7796_HEIGHT][ST7796_WIDTH];
/* does the timer area show exactly MM:SS of `secs` (hi = yellow set)? */
static int timer_shows(uint32_t secs, bool hi) {
    memcpy(saved, fb, sizeof fb);
    apgar_timer_draw(CX, TY, secs, hi, 0);
    uint16_t want[DIGIT_H][TW];
    for (int y = 0; y < DIGIT_H; y++) memcpy(want[y], &fb[TY+y][TX], sizeof want[y]);
    memcpy(fb, saved, sizeof fb);
    for (int y = 0; y < DIGIT_H; y++) if (memcmp(want[y], &fb[TY+y][TX], sizeof want[y])) return 0;
    return 1;
}
static int timer_blank(void) {
    for (int y = 0; y < DIGIT_H; y++) for (int x = 0; x < TW; x++) if (fb[TY+y][TX+x]) return 0;
    return 1;
}
static int timer_has_yellow(void) {   /* the top-left pixel of a _hi glyph is the yellow fill */
    return fb[TY][TX] == 0xFE60;
}

static int mode_slot_is(const uint16_t *bmp) {
    for (int y = 0; y < ICON_H; y++) for (int x = 0; x < MODE_W; x++)
        if (fb[MODE_Y + y][MODE_X + x] != bmp[y * MODE_W + x]) return 0;
    return 1;
}
/* count pixels in the mode slot: near-white vs coloured (any pixel whose
 * R, G and B differ noticeably - anti-aliased white text is grey) */
static void mode_slot_colours(int *white, int *coloured) {
    *white = *coloured = 0;
    for (int y = 0; y < ICON_H; y++) for (int x = 0; x < MODE_W; x++) {
        uint16_t c = fb[MODE_Y + y][MODE_X + x];
        int r = (c >> 11) << 3, g = ((c >> 5) & 0x3F) << 2, b = (c & 0x1F) << 3;
        if (r > 200 && g > 200 && b > 200) (*white)++;
        int hi = r > g ? (r > b ? r : b) : (g > b ? g : b);
        int lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
        if (hi - lo > 24) (*coloured)++;
    }
}

/* the setpoint number as panel.c lays it out */
static int sp_x0(void) { return panel_set_number_x(&PANEL); }
static int sp_y0(void) { return panel_set_number_y(&PANEL); }
/* does the setpoint area show exactly `x10` (as panel_draw_setpoint)? */
static int setpoint_shows(uint16_t x10, bool visible) {
    memcpy(saved, fb, sizeof fb);
    panel_draw_setpoint(&PANEL, x10, visible, 0);
    int same = memcmp(saved, fb, sizeof fb) == 0;
    memcpy(fb, saved, sizeof fb);
    return same;
}
static int panel_heater_matches(uint8_t pct, bool failed) {
    memcpy(saved, fb, sizeof fb);
    panel_draw_heater(&PANEL, pct, failed, true, 0);
    int same = memcmp(saved, fb, sizeof fb) == 0;
    memcpy(fb, saved, sizeof fb);
    return same;
}

static warmer_display_state_t st;

/* is the whole panel exactly a fresh draw of `st` (not mid-blink)? */
static int panel_is_fresh(void) {
    memcpy(saved, fb, sizeof fb);
    st7796_fill_rect(PANEL.heater.x0, PANEL.heater.y0, PANEL.heater.w, PANEL.heater.h, 0);
    st7796_fill_rect(PANEL.set.x0, PANEL.set.y0, PANEL.set.w, PANEL.set.h, 0);
    panel_draw_frame(&PANEL, 0);
    bool manual = st.mode == MODE_MANUAL;
    panel_draw_heater(&PANEL, st.heater_percent, st.heater_failed, !manual, 0);
    if (manual) panel_draw_set_power(&PANEL, st.heater_percent, st.heater_failed, true, 0);
    else        panel_draw_setpoint(&PANEL, st.setpoint_x10, true, 0);
    int same = memcmp(saved, fb, sizeof fb) == 0;
    memcpy(fb, saved, sizeof fb);
    return same;
}
/* any ink in the small percent row under HEATER? */
static int small_number_ink(void) {
    int n = 0;
    for (int y = PANEL_PC_Y; y < PANEL_PC_Y + 32; y++) for (int x = PANEL.heater.x0; x < ST7796_WIDTH; x++) if (fb[y][x]) n++;
    return n;
}
static int set_power_shows(uint8_t pct, bool failed, bool visible) {
    memcpy(saved, fb, sizeof fb);
    panel_draw_set_power(&PANEL, pct, failed, visible, 0);
    int same = memcmp(saved, fb, sizeof fb) == 0;
    memcpy(fb, saved, sizeof fb);
    return same;
}
/* is the picture area exactly a fresh baby_draw(state, probe)? */
static int picture_is(baby_state_t b, baby_probe_t probe) {
    memcpy(saved, fb, sizeof fb);
    st7796_fill_rect(PIC_X, 0, BABY_PIC_W, BABY_PIC_H, 0x1234);   /* poison */
    baby_draw(PIC_X, 0, b, probe);
    int same = memcmp(saved, fb, sizeof fb) == 0;
    memcpy(fb, saved, sizeof fb);
    return same;
}
static uint32_t now;
static void run_to(uint32_t t) { while (now < t) { now += 10; display_update(&st, now); } }
static void press(void) { st.apgar_press = true; now += 10; display_update(&st, now); st.apgar_press = false; now += 10; display_update(&st, now); }
static void reset(void) { st.apgar_reset = true; now += 10; display_update(&st, now); st.apgar_reset = false; now += 10; display_update(&st, now); }

/* over [now, t): every frame shows either `secs` or (if blinking) blank; count both */
static void watch(uint32_t t, uint32_t secs, int *shown, int *blank, int *yellow) {
    *shown = *blank = *yellow = 0;
    while (now < t) {
        now += 10; display_update(&st, now);
        if (timer_shows(secs, false)) (*shown)++;
        else if (timer_blank()) (*blank)++;
        if (timer_has_yellow()) (*yellow)++;
    }
}

static void watch_setpoint(uint32_t t, uint16_t x10, int *shown, int *blank) {
    *shown = *blank = 0;
    while (now < t) {
        now += 10; display_update(&st, now);
        if (setpoint_shows(x10, true)) (*shown)++;
        else if (setpoint_shows(x10, false)) (*blank)++;
    }
}

int main(void) {
    display_init();
    /* ---- 0. the backlight: off after display_init() (the screen is
     * drawn in the dark), then whatever display_backlight() says ---- */
    CHECK(backlight == 0, "after display_init(): backlight %d, want 0 (off)", backlight);
    int drawn = 0;
    for (int y = 0; y < ST7796_HEIGHT; y++) for (int x = 0; x < ST7796_WIDTH; x++) if (fb[y][x]) drawn++;
    CHECK(drawn > 10000, "display_init() should still draw the warmer screen (%d px)", drawn);
    display_backlight(true);
    CHECK(backlight == 1, "display_backlight(true): backlight %d, want 1 (on)", backlight);
    display_backlight(false);
    CHECK(backlight == 0, "display_backlight(false): backlight %d, want 0 (off)", backlight);
    display_backlight(true);
    st.mode = MODE_AUTO; st.sensor_connected = true; st.baby = BABY_OK;
    now = 0;
    display_update(&st, now);

    /* ---- 1. the baby pictures and the probe ---- */
    CHECK(picture_is(BABY_OK, BABY_PROBE_OK), "BABY_OK, sensor on: picture not a fresh draw");
    /* every row decodes to the full width: drawing over poison leaves none */
    for (baby_state_t b = BABY_COLD; b <= BABY_NONE; b++) {
        st7796_fill_rect(PIC_X, 0, BABY_PIC_W, BABY_PIC_H, 0x1234);
        baby_draw(PIC_X, 0, b, BABY_PROBE_ALARM);
        int poison = 0;
        for (int y = 0; y < BABY_PIC_H; y++) for (int x = PIC_X; x < PIC_X + BABY_PIC_W; x++) if (fb[y][x] == 0x1234) poison++;
        CHECK(poison == 0, "baby %d: %d pixels not drawn", b, poison);
    }
    st.baby = BABY_HOT; run_to(100);       /* puts the screen back */
    /* background: white in every picture (the second sketch, 2026-12-09) */
    static const struct { baby_state_t b; uint16_t bg; } bgs[] = {
        { BABY_COLD, 0xFFFF }, { BABY_OK, 0xFFFF }, { BABY_HOT, 0xFFFF },
        { BABY_NONE, 0xFFFF }, { BABY_WARMING, 0xFFFF },
    };
    for (unsigned k = 0; k < sizeof bgs / sizeof *bgs; k++) {
        st.baby = bgs[k].b; run_to(now + 50);
        CHECK(picture_is(bgs[k].b, BABY_PROBE_OK), "baby %d: not a fresh draw", bgs[k].b);
        CHECK(fb[0][PIC_X] == bgs[k].bg && fb[BABY_PIC_H - 1][PIC_X + BABY_PIC_W - 1] == bgs[k].bg,
              "baby %d: background %04X, want %04X", bgs[k].b, fb[0][PIC_X], bgs[k].bg);
    }
    /* the states look different; WARMING and NONE are the neutral
     * picture (WARMING UP is a text layer, below) */
    static uint16_t pics[5][BABY_PIC_H][BABY_PIC_W];
    for (baby_state_t b = BABY_COLD; b <= BABY_NONE; b++) {
        baby_draw(PIC_X, 0, b, BABY_PROBE_NONE);
        for (int y = 0; y < BABY_PIC_H; y++) memcpy(pics[b][y], &fb[y][PIC_X], sizeof pics[b][y]);
    }
    CHECK(memcmp(pics[BABY_COLD], pics[BABY_OK], sizeof pics[0]) && memcmp(pics[BABY_OK], pics[BABY_HOT], sizeof pics[0]) &&
          memcmp(pics[BABY_HOT], pics[BABY_WARMING], sizeof pics[0]) && memcmp(pics[BABY_COLD], pics[BABY_WARMING], sizeof pics[0]),
          "the four pictures aren't all different");
    CHECK(!memcmp(pics[BABY_WARMING], pics[BABY_NONE], sizeof pics[0]),
          "BABY_WARMING without a probe should be the neutral picture (no picture of its own)");
    /* "COLD" (blue) and "HOT" (red) above the baby: strongly coloured ink
     * in the top strip that the comfortable picture doesn't have there */
    int blue = 0, red = 0, ok_ink = 0, none_ink = 0;
    for (int y = 4; y < 40; y++) for (int x = 120; x < 320; x++) {
        uint16_t c = pics[BABY_COLD][y][x], h = pics[BABY_HOT][y][x], o = pics[BABY_OK][y][x];
        if ((c & 0x1F) > 20 && (c >> 11) < 12) blue++;
        if ((h >> 11) > 22 && ((h >> 5) & 0x3F) < 24) red++;
        if (o != 0xFFFF) ok_ink++;
        if (pics[BABY_NONE][y][x] != 0xFFFF) none_ink++;
    }
    CHECK(blue > 150 && red > 100 && ok_ink == 0 && none_ink == 0,
          "words: COLD %d blue px, HOT %d red px; comfortable %d px, none %d px (want 0)",
          blue, red, ok_ink, none_ink);
    /* the probe: on the picture while connected; without, the alarm probe
     * blinks with the SENSOR icon, only in the probe's box */
    st.baby = BABY_OK; run_to(now + 50);
    CHECK(picture_is(BABY_OK, BABY_PROBE_OK), "sensor on: want the taped probe");
    int16_t bx, by, bw, bh;
    baby_probe_box(&bx, &by, &bw, &bh);
    int16_t tx, ty, tw, th;
    baby_text_box(&tx, &ty, &tw, &th);
    CHECK(bx >= 0 && by >= 0 && bx + bw <= BABY_PIC_W && by + bh <= BABY_PIC_H &&
          tx >= 0 && ty >= 0 && tx + tw <= BABY_PIC_W && ty + th <= BABY_PIC_H &&
          bw * bh + tw * th < BABY_PIC_W * BABY_PIC_H / 2,
          "blink boxes %d,%d %dx%d + %d,%d %dx%d: outside the picture or too big", bx, by, bw, bh, tx, ty, tw, th);
    CHECK(ty >= by + bh, "CHECK SENSOR should be under the probe's box (and under the baby)");
    /* CHECK SENSOR: red ink in its box with the alarm probe, none without */
    baby_draw(PIC_X, 0, BABY_COLD, BABY_PROBE_ALARM);
    int text_red = 0;
    for (int y = ty; y < ty + th; y++) for (int x = tx; x < tx + tw; x++) {
        uint16_t c = fb[y][PIC_X + x];
        if ((c >> 11) > 22 && ((c >> 5) & 0x3F) < 24) text_red++;
    }
    int text_none = 0;
    baby_draw(PIC_X, 0, BABY_COLD, BABY_PROBE_NONE);
    for (int y = ty; y < ty + th; y++) for (int x = tx; x < tx + tw; x++) if (fb[y][PIC_X + x] != 0xFFFF) text_none++;
    CHECK(text_red > 300 && text_none == 0, "CHECK SENSOR: %d red px with the alarm probe, %d px without (want 0)",
          text_red, text_none);
    /* WARMING UP, in the same place: the warming baby with the sensor on
     * (taped probe) only; never with CHECK SENSOR; not for other states */
    struct { baby_state_t b; baby_probe_t p; int want_orange, want_red; } tx_cases[] = {
        { BABY_WARMING, BABY_PROBE_OK,    1, 0 },
        { BABY_WARMING, BABY_PROBE_ALARM, 0, 1 },   /* CHECK SENSOR instead */
        { BABY_WARMING, BABY_PROBE_NONE,  0, 0 },   /* blink's off half / manual */
        { BABY_NONE,    BABY_PROBE_OK,    0, 0 },
        { BABY_OK,      BABY_PROBE_OK,    0, 0 },
        { BABY_COLD,    BABY_PROBE_OK,    0, 0 },
    };
    for (unsigned k = 0; k < sizeof tx_cases / sizeof *tx_cases; k++) {
        baby_draw(PIC_X, 0, tx_cases[k].b, tx_cases[k].p);
        int orange = 0, red2 = 0;
        for (int y = ty; y < ty + th; y++) for (int x = tx; x < tx + tw; x++) {
            uint16_t c = fb[y][PIC_X + x];
            int r = c >> 11, g = (c >> 5) & 0x3F, b = c & 0x1F;
            if (r > 24 && g > 20 && g < 44 && b < 8) orange++;
            else if (r > 22 && g < 20) red2++;
        }
        CHECK((orange > 300) == tx_cases[k].want_orange && (red2 > 300) == tx_cases[k].want_red,
              "text case %u (baby %d, probe %d): %d orange, %d red px", k, tx_cases[k].b, tx_cases[k].p, orange, red2);
    }
    st.baby = BABY_HOT; run_to(now + 20); st.baby = BABY_OK; run_to(now + 20);   /* screen back */
    st.sensor_connected = false;
    int alarm = 0, none = 0, other = 0;
    for (uint32_t t = now + 3000; now < t; ) {
        now += 10; display_update(&st, now);
        if (picture_is(BABY_OK, BABY_PROBE_ALARM)) alarm++;
        else if (picture_is(BABY_OK, BABY_PROBE_NONE)) none++;
        else other++;
    }
    CHECK(alarm > 50 && none > 50 && other == 0, "sensor off: alarm=%d none=%d other=%d (want blinking)", alarm, none, other);
    st.sensor_connected = true; run_to(now + 20);
    CHECK(picture_is(BABY_OK, BABY_PROBE_OK), "sensor back: want the taped probe at once");
    st.sensor_connected = false; st.baby = BABY_COLD; run_to(now + 20);   /* both at once */
    CHECK(picture_is(BABY_COLD, BABY_PROBE_ALARM) || picture_is(BABY_COLD, BABY_PROBE_NONE),
          "sensor off + cold together: picture wrong");
    st.sensor_connected = true; st.baby = BABY_OK; run_to(now + 300);

    /* ---- 2. stopped: 00:00 steady ---- */
    int sh, bl, ye;
    watch(now + 3000, 0, &sh, &bl, &ye);
    CHECK(bl == 0 && ye == 0 && sh > 0, "stopped: shown=%d blank=%d yellow=%d", sh, bl, ye);

    /* ---- 3. press -> running from 0 ---- */
    press(); uint32_t t0 = now;
    run_to(t0 + 7500);
    CHECK(timer_shows(7, false), "running: want 00:07 at +7.5s");

    /* ---- 4. press -> paused: frozen 7, blinks, ---- */
    press();
    watch(now + 5000, 7, &sh, &bl, &ye);
    CHECK(sh > 100 && bl > 100 && ye == 0, "paused: shown=%d blank=%d yellow=%d", sh, bl, ye);

    /* ---- 5. press -> continue from frozen ~7.5s ---- */
    press();
    CHECK(timer_shows(7, false), "continue: want 00:07 at once, steady");
    uint32_t t1 = now;
    run_to(t1 + 1000);
    CHECK(timer_shows(8, false), "continue: want 00:08 one second on");
    watch(now + 2000, 999, &sh, &bl, &ye);
    CHECK(bl == 0, "running after continue: %d blank frames", bl);

    /* ---- 6. checkpoint flash while running; none while paused in a window ---- */
    run_to(t1 + 60000 - 7500 + 2000);   /* ~ 62 s on the clock */
    watch(now + 3000, 999, &sh, &bl, &ye);
    CHECK(ye > 50, "running in 1-min window: no yellow flash (%d)", ye);
    press();                              /* pause at ~65 s, inside the window */
    /* the frozen value: read it within one blink period (the readout
     * may be on its blank half right after the press) */
    uint32_t frozen = 0;
    for (uint32_t t = now + 1000; now < t && !frozen; ) {
        for (uint32_t s = 60; s < 70; s++) if (timer_shows(s, false) || timer_shows(s, true)) frozen = s;
        if (!frozen) { now += 10; display_update(&st, now); }
    }
    watch(now + 3000, frozen, &sh, &bl, &ye);
    CHECK(ye == 0 && sh > 50 && bl > 50, "paused in window (%u s): shown=%d blank=%d yellow=%d", frozen, sh, bl, ye);

    /* ---- 7. pause survives a trip to text mode, and clock stays frozen ---- */
    st.screen_mode = DISPLAY_MODE_TEXT; run_to(now + 4000);
    st.screen_mode = DISPLAY_MODE_GRAPHICAL;
    watch(now + 2000, frozen, &sh, &bl, &ye);
    CHECK(sh > 50 && bl > 50 && ye == 0, "paused after text mode: shown=%d blank=%d yellow=%d", sh, bl, ye);

    /* ---- 8. reset from paused -> 00:00 steady, even on the blank phase ---- */
    reset();
    watch(now + 3000, 0, &sh, &bl, &ye);
    CHECK(bl == 0 && ye == 0 && sh > 0, "after reset (paused): shown=%d blank=%d yellow=%d", sh, bl, ye);
    press(); run_to(now + 3200);
    CHECK(timer_shows(3, false), "press after reset: want 00:03");
    reset();
    watch(now + 3000, 0, &sh, &bl, &ye);
    CHECK(bl == 0 && ye == 0 && sh > 0, "after reset (running): shown=%d blank=%d yellow=%d", sh, bl, ye);

    /* ---- 9. press+reset in the same call -> stopped ---- */
    st.apgar_press = st.apgar_reset = true; run_to(now + 10);
    st.apgar_press = st.apgar_reset = false;
    watch(now + 3000, 0, &sh, &bl, &ye);
    CHECK(bl == 0 && sh > 0, "press+reset together: shown=%d blank=%d", sh, bl);

    /* ---- 10. holding press true doesn't keep toggling ---- */
    st.apgar_press = true; run_to(now + 3000);
    CHECK(timer_shows(2, false) || timer_shows(3, false), "held press: want ~00:03, running once");

    /* ---- 11. mode word: AUTO and MAN, both white, both ways ---- */
    int wh, orr;
    st.mode = MODE_AUTO; run_to(now + 100);
    mode_slot_colours(&wh, &orr);
    CHECK(mode_slot_is(icon_auto_on) && wh > 20 && orr == 0, "AUTO: bitmap=%d white=%d coloured=%d", mode_slot_is(icon_auto_on), wh, orr);
    st.mode = MODE_MANUAL; run_to(now + 100);
    mode_slot_colours(&wh, &orr);
    CHECK(mode_slot_is(icon_manual_on) && wh > 20 && orr == 0, "MANUAL: bitmap=%d white=%d coloured=%d", mode_slot_is(icon_manual_on), wh, orr);
    /* "MANUAL" in full: ink across most of the cell, and the same letter
     * height as "AUTO" (both fitted to MANUAL) */
    int mx0 = 99, mx1 = -1, my0 = 99, my1 = -1;
    for (int y = 0; y < ICON_H; y++) for (int x = 0; x < MODE_W; x++) if (fb[MODE_Y + y][MODE_X + x] > 0x8410) {
        if (x < mx0) mx0 = x;
        if (x > mx1) mx1 = x;
        if (y < my0) my0 = y;
        if (y > my1) my1 = y;
    }
    CHECK(mx1 - mx0 >= 54 && MODE_X + mx0 > AP_X && MODE_X + mx1 < SET_X,
          "MANUAL: ink x %d..%d, want >= 55 wide, between the APGAR and SET dividers", mx0, mx1);
    int man_h = my1 - my0;
    st.mode = MODE_AUTO; run_to(now + 100);
    CHECK(mode_slot_is(icon_auto_on), "MANUAL -> AUTO: slot not redrawn");
    my0 = 99; my1 = -1;
    for (int y = 0; y < ICON_H; y++) for (int x = 0; x < MODE_W; x++) if (fb[MODE_Y + y][MODE_X + x] > 0x8410) {
        if (y < my0) my0 = y;
        if (y > my1) my1 = y;
    }
    CHECK(my1 - my0 == man_h, "AUTO letters %d px tall, MANUAL %d: want the same", my1 - my0, man_h);
    st.mode = MODE_MANUAL; st.screen_mode = DISPLAY_MODE_TEXT; run_to(now + 100);
    st.screen_mode = DISPLAY_MODE_GRAPHICAL; run_to(now + 100);
    CHECK(mode_slot_is(icon_manual_on), "MANUAL after text mode: slot wrong");

    /* ---- 12. no heater element any more: a heater change touches only
     * the heater column ---- */
    st.mode = MODE_AUTO; st.heater_percent = 100; st.heater_failed = false; run_to(now + 100);
    static uint16_t before[ST7796_HEIGHT][ST7796_WIDTH];
    memcpy(before, fb, sizeof fb);
    st.heater_failed = true; run_to(now + 50);
    st.heater_failed = false; st.heater_percent = 40; run_to(now + 50);
    int outside = 0, inside = 0;
    for (int y = 0; y < ST7796_HEIGHT; y++) for (int x = 0; x < ST7796_WIDTH; x++) {
        if (fb[y][x] == before[y][x]) continue;
        if (x > COL_X && y < BOT_Y) inside++;
        else if (!(y > TY - 2 && y < TY + DIGIT_H + 2 && x < AP_X)) outside++;   /* the clock ticks */
    }
    CHECK(inside > 0 && outside == 0, "heater 100%% -> 40%%: %d px changed in the column, %d outside it", inside, outside);

    /* ---- 13. text mode: the 21x16 grid of 12x20 cells, centred ---- */
    st.screen_mode = DISPLAY_MODE_TEXT; run_to(now + 100);
    st.text.cmd = TEXT_CMD_SEEK; st.text.row = 15; st.text.seq++; run_to(now + 20);
    memset(st.text.line, 0, sizeof st.text.line);
    memset(st.text.line, '#', TEXT_COLS);
    st.text.cmd = TEXT_CMD_WRITE; st.text.seq++; run_to(now + 20);
    int x0 = ST7796_WIDTH, x1 = -1, y0 = ST7796_HEIGHT, y1 = -1;
    for (int y = 0; y < ST7796_HEIGHT; y++) for (int x = 0; x < ST7796_WIDTH; x++) if (fb[y][x]) {
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    int gx = (ST7796_WIDTH - TEXT_COLS * FONT_W) / 2, gy = (ST7796_HEIGHT - TEXT_ROWS * FONT_H) / 2;
    CHECK(gx == 114 && gy == 0, "text grid origin %d,%d, want 114,0", gx, gy);
    CHECK(x0 >= gx && x1 < gx + TEXT_COLS * FONT_W && x0 < gx + FONT_W && x1 >= gx + (TEXT_COLS - 1) * FONT_W,
          "text row 15 spans x %d..%d, outside cells %d..%d", x0, x1, gx, gx + TEXT_COLS * FONT_W - 1);
    CHECK(y0 >= gy + 15 * FONT_H && y1 < gy + 16 * FONT_H, "text row 15 spans y %d..%d", y0, y1);
    st.screen_mode = DISPLAY_MODE_GRAPHICAL; run_to(now + 100);

    /* ---- 14. setpoint (auto mode) ---- */
    st.mode = MODE_AUTO; st.heater_failed = false; run_to(now + 100);
    CHECK(setpoint_shows(0, true), "old caller (setpoint 0): want --.-");
    st.setpoint_x10 = 365; run_to(now + 100);
    CHECK(setpoint_shows(365, true), "setpoint: want 36.5");
    st.setpoint_x10 = 95; run_to(now + 100);
    CHECK(setpoint_shows(95, true), "setpoint: want 9.5");
    int lead = 0;
    for (int y = sp_y0(); y < sp_y0() + SP_H; y++) for (int x = 0; x < SP_W; x++) if (fb[y][sp_x0() + x]) lead++;
    CHECK(lead == 0, "setpoint 9.5: leading cell not blank (%d px)", lead);
    st.setpoint_x10 = 1234; run_to(now + 100);
    CHECK(setpoint_shows(999, true), "setpoint 123.4: want capped 99.9");
    st.setpoint_x10 = 370; run_to(now + 100);
    watch_setpoint(now + 3000, 370, &sh, &bl);
    CHECK(sh > 50 && bl == 0, "setpoint steady: shown=%d blank=%d", sh, bl);
    st.setpoint_editing = true;
    watch_setpoint(now + 3000, 370, &sh, &bl);
    CHECK(sh > 50 && bl > 50, "setpoint editing: shown=%d blank=%d (want blinking)", sh, bl);
    st.setpoint_x10 = 375;                /* change while editing: new value, still blinking */
    watch_setpoint(now + 3000, 375, &sh, &bl);
    CHECK(sh > 50 && bl > 50, "setpoint edited to 37.5: shown=%d blank=%d", sh, bl);
    st.setpoint_editing = false; run_to(now + 20);
    CHECK(setpoint_shows(375, true), "editing done: want 37.5 shown at once");
    int unit = 0;
    for (int y = sp_y0(); y < sp_y0() + SP_H; y++) for (int x = sp_x0() + 3 * SP_W + SP_DOT_W; x < ST7796_WIDTH; x++)
        if (fb[y][x]) unit++;
    CHECK(unit > 20, "setpoint: the unit (deg C) is missing");

    /* ---- 15. heater percent + bargraph ---- */
    static const struct { uint8_t pct; int lit; } bars[] = {
        { 0, 0 }, { 1, 1 }, { 5, 1 }, { 10, 1 }, { 11, 2 }, { 70, 7 }, { 99, 10 }, { 100, 10 }, { 150, 10 },
    };
    for (unsigned k = 0; k < sizeof bars / sizeof *bars; k++) {
        st.heater_percent = bars[k].pct; run_to(now + 50);
        CHECK(panel_lit_segments(bars[k].pct) == bars[k].lit, "%u%%: lit_segments %d, want %d",
              bars[k].pct, panel_lit_segments(bars[k].pct), bars[k].lit);
        uint16_t on = COLOR_RED;        /* bright red at any percent (2026-12-09) */
        for (int i = 0; i < 10; i++) {
            uint16_t c = fb[SEG_Y(i) + PANEL_SEG_H / 2][SEG_X + PANEL_SEG_W / 2], edge = fb[SEG_Y(i)][SEG_X];
            if (i < bars[k].lit) CHECK(c == on, "%u%%: segment %d not lit", bars[k].pct, i);
            else CHECK(c == 0 && edge == COLOR_DIM_GREY, "%u%%: segment %d not an unlit outline", bars[k].pct, i);
        }
        CHECK(panel_heater_matches(bars[k].pct, false), "%u%%: panel readout/bar differs from a fresh draw", bars[k].pct);
    }
    st.heater_percent = 70; st.heater_failed = true; run_to(now + 50);
    CHECK(panel_heater_matches(70, true), "heater failed: panel differs from a fresh failed draw");
    for (int i = 0; i < 10; i++) CHECK(fb[SEG_Y(i) + 5][SEG_X + 8] == 0, "heater failed: segment %d lit", i);
    st.heater_failed = false; run_to(now + 50);
    CHECK(fb[SEG_Y(6) + 5][SEG_X + 8] == COLOR_RED, "failed -> ok: bar not back");
    CHECK(fb[SEG_Y(7) + 5][SEG_X + 8] == 0 && fb[SEG_Y(0) + 5][SEG_X + 8] != 0,
          "70%%: want the bar filled from the bottom");

    /* ---- 16. the dividers: the borders round the picture ---- */
    for (int y = 0; y < BOT_Y; y++)
        if (fb[y][DIV_X] != COLOR_DIM_GREY) { CHECK(0, "icon divider broken at y=%d", y); break; }
    for (int y = 0; y < BOT_Y; y++)
        if (fb[y][COL_X] != COLOR_DIM_GREY) { CHECK(0, "heater column divider broken at y=%d", y); break; }
    for (int x = 0; x < ST7796_WIDTH; x++)
        if (fb[BOT_Y][x] != COLOR_DIM_GREY) { CHECK(0, "bottom divider broken at x=%d", x); break; }
    for (int y = BOT_Y; y < ST7796_HEIGHT; y++)
        if (fb[y][AP_X] != COLOR_DIM_GREY || fb[y][SET_X] != COLOR_DIM_GREY) {
            CHECK(0, "bottom row dividers broken at y=%d", y); break;
        }
    CHECK(fb[BOT_Y + 5][COL_X] != COLOR_DIM_GREY && fb[BOT_Y + 5][DIV_X] != COLOR_DIM_GREY &&
          fb[BOT_Y - 5][SET_X] != COLOR_DIM_GREY && fb[BOT_Y - 5][AP_X] != COLOR_DIM_GREY,
          "the column dividers should stop at the bottom divider, the bottom row's start there");
    /* the icon column ends above the bottom row: nothing of it below */
    for (int y = BOT_Y + 1; y < ST7796_HEIGHT; y++) for (int x = 0; x < DIV_X; x++)
        if (fb[y][x] && !(y >= TY && y < TY + DIGIT_H)) { CHECK(0, "icon column leftovers at %d,%d", x, y); y = ST7796_HEIGHT; break; }

    /* ---- 17. where things are: bargraph, HEATER, percent top to bottom in
     * the column; the APGAR clock bottom left, SET bottom right ---- */
    CHECK(PANEL_BAR_Y + PANEL_BAR_H < PANEL_HEATER_LABEL_Y && PANEL_HEATER_LABEL_Y + 20 <= PANEL_PC_Y &&
          PANEL_PC_Y + 32 <= BOT_Y, "heater column rows out of order or below the bottom divider");
    CHECK(TX >= 0 && TX + TW < AP_X && TY > BOT_Y && TY + DIGIT_H <= ST7796_HEIGHT, "APGAR clock not bottom left");
    CHECK(MODE_X > AP_X && MODE_X + MODE_W < SET_X && MODE_Y > BOT_Y && MODE_Y + ICON_H <= ST7796_HEIGHT,
          "mode word not between APGAR and SET");
    CHECK(sp_x0() > SET_X && sp_y0() > BOT_Y && sp_y0() + SP_H <= ST7796_HEIGHT, "SET not bottom right");
    int col_ink = 0, set_ink = 0;
    for (int y = 0; y < BOT_Y; y++) for (int x = COL_X + 1; x < ST7796_WIDTH; x++) if (fb[y][x]) col_ink++;
    for (int y = BOT_Y + 1; y < ST7796_HEIGHT; y++) for (int x = SET_X + 1; x < ST7796_WIDTH; x++) if (fb[y][x]) set_ink++;
    st.heater_percent = 0; st.setpoint_x10 = 0; run_to(now + 50);
    int col_ink0 = 0, set_ink0 = 0;
    for (int y = 0; y < BOT_Y; y++) for (int x = COL_X + 1; x < ST7796_WIDTH; x++) if (fb[y][x]) col_ink0++;
    for (int y = BOT_Y + 1; y < ST7796_HEIGHT; y++) for (int x = SET_X + 1; x < ST7796_WIDTH; x++) if (fb[y][x]) set_ink0++;
    CHECK(col_ink != col_ink0, "heater change didn't show in the heater column");
    CHECK(set_ink != set_ink0, "setpoint change didn't show in SET");

    /* ---- 18. manual mode: no setpoint; the heater power big in the SET
     * row instead, and no small number under HEATER ---- */
    st.mode = MODE_AUTO; st.setpoint_x10 = 365; st.heater_percent = 70; st.heater_failed = false;
    st.setpoint_editing = false; run_to(now + 100);
    CHECK(panel_is_fresh() && small_number_ink() > 0, "auto: panel not as expected");
    st.mode = MODE_MANUAL; run_to(now + 100);
    CHECK(panel_is_fresh(), "auto -> manual: panel isn't a fresh manual draw (leftover setpoint?)");
    CHECK(set_power_shows(70, false, true), "manual: SET row should show 70%%");
    /* the picture: the neutral baby without the probe, whatever baby and
     * sensor say; no blink with the sensor off; back to normal in auto */
    CHECK(picture_is(BABY_NONE, BABY_PROBE_NONE), "manual: want the neutral baby without the probe");
    st.baby = BABY_COLD; run_to(now + 100);
    CHECK(picture_is(BABY_NONE, BABY_PROBE_NONE), "manual, cold: picture changed");
    st.sensor_connected = false;
    int changes = 0;
    for (uint32_t t = now + 2000; now < t; ) {
        now += 10; display_update(&st, now);
        if (!picture_is(BABY_NONE, BABY_PROBE_NONE)) changes++;
    }
    CHECK(changes == 0, "manual, sensor off: the picture blinked (%d frames)", changes);
    st.mode = MODE_AUTO; run_to(now + 20);
    CHECK(picture_is(BABY_COLD, BABY_PROBE_ALARM) || picture_is(BABY_COLD, BABY_PROBE_NONE),
          "manual -> auto (cold, sensor off): picture wrong");
    st.sensor_connected = true; run_to(now + 20);
    CHECK(picture_is(BABY_COLD, BABY_PROBE_OK), "auto, cold, sensor on: picture wrong");
    st.mode = MODE_MANUAL; run_to(now + 20);
    CHECK(picture_is(BABY_NONE, BABY_PROBE_NONE), "auto -> manual: want the neutral baby without the probe");
    st.screen_mode = DISPLAY_MODE_TEXT; run_to(now + 100);
    st.screen_mode = DISPLAY_MODE_GRAPHICAL; run_to(now + 100);
    CHECK(picture_is(BABY_NONE, BABY_PROBE_NONE), "manual after text mode: picture wrong");
    st.baby = BABY_OK; run_to(now + 20);
    CHECK(small_number_ink() == 0, "manual: small percent under HEATER still shown");
    st.setpoint_x10 = 370; run_to(now + 100);
    CHECK(panel_is_fresh(), "manual: a setpoint change showed up");
    st.heater_percent = 45; run_to(now + 100);
    CHECK(panel_is_fresh() && set_power_shows(45, false, true), "manual: SET row didn't follow the heater (45%%)");
    st.heater_percent = 100; run_to(now + 100);
    CHECK(set_power_shows(100, false, true), "manual: want 100%%");
    st.heater_percent = 5; run_to(now + 100);
    CHECK(set_power_shows(5, false, true), "manual: want 5%%");
    st.setpoint_editing = true;
    sh = bl = 0;
    for (uint32_t t = now + 3000; now < t; ) {
        now += 10; display_update(&st, now);
        if (set_power_shows(5, false, true)) sh++;
        else if (set_power_shows(5, false, false)) bl++;
    }
    CHECK(sh > 50 && bl > 50, "manual editing: shown=%d blank=%d (want blinking)", sh, bl);
    st.setpoint_editing = false; run_to(now + 20);
    st.heater_failed = true; run_to(now + 100);
    CHECK(panel_is_fresh() && set_power_shows(5, true, true), "manual, failed: want --%%");
    st.heater_failed = false; st.heater_percent = 70; run_to(now + 100);
    st.screen_mode = DISPLAY_MODE_TEXT; run_to(now + 100);
    st.screen_mode = DISPLAY_MODE_GRAPHICAL; run_to(now + 100);
    CHECK(panel_is_fresh(), "manual after text mode: panel wrong");
    st.mode = MODE_AUTO; run_to(now + 100);
    CHECK(panel_is_fresh() && setpoint_shows(370, true) && small_number_ink() > 0,
          "manual -> auto: setpoint / small percent not back, or leftovers");

    /* ---- 19. nothing was ever blitted (partly) off screen ---- */
    CHECK(offscreen_blits == 0, "%d bitmap blits fell (partly) off the 320x480 screen", offscreen_blits);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
