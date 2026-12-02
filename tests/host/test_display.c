/*
 * test_display.c - host test of input/display.c: runs it against
 * fake_st7796.c (a framebuffer instead of SPI) and checks the pixels.
 * Covers BABY_NONE, the APGAR clock (start/pause/continue/reset), the
 * AUTO/MAN mode word, the 480x320 landscape layout (nothing off screen,
 * the text grid centred, heater redraws leaving no stale pixels) and
 * the right-hand panel (setpoint, heater percent + bargraph).
 * Build and run: make -C tests/host check
 */
#include <stdio.h>
#include <string.h>
#include "display.h"
#include "st7796.h"
#include "apgar_timer.h"
#include "baby.h"
#include "cue_icons.h"
#include "gfx.h"
#include "icons.h"
#include "heat_indicator.h"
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
#define MODE_W 62                     /* the mode words' cell (icon_bitmaps.h) */
extern const uint16_t icon_auto_on[MODE_W * ICON_H], icon_manual_on[MODE_W * ICON_H];

/* layout, as in display.c */
#define CX       158                  /* content centre x */
#define FACE_CY  200
#define FACE_SZ  160
#define FACE_X0  (CX - FACE_SZ / 2)   /* 160x160 face box */
#define FACE_Y0  (FACE_CY - FACE_SZ / 2)
#define DIV_X    66
#define PDIV_X   256                  /* panel divider */
#define DIV2_Y   272
#define THERM_X  210
#define THERM_Y  180
#define THERM_SZ 40
#define MODE_X   1                    /* icon slot 3: x = 1, y = 3 * 80 + 12 */
#define MODE_Y   252
static const panel_box_t PANEL = { PDIV_X + 1, 0, ST7796_WIDTH - PDIV_X - 1, ST7796_HEIGHT };
/* bargraph segments, as panel.c: 10 x 17px with 2px gaps, centred */
#define SEG_X(i) (PANEL.x0 + PANEL.w / 2 - (PANEL_N_SEG * PANEL_SEG_W + (PANEL_N_SEG - 1) * PANEL_SEG_GAP) / 2 \
                  + (i) * (PANEL_SEG_W + PANEL_SEG_GAP))
#define SEG_CY   (PANEL_BAR_Y + PANEL_BAR_H / 2)

#define TX (CX - (DIGIT_W*4+COLON_W)/2)
#define TY 284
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

/* the setpoint row as panel.c lays it out: "dd.d" + gap + unit, centred */
static int sp_x0(void) { return PANEL.x0 + PANEL.w / 2 - (3 * 38 + 16 + 6 + 31) / 2; }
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
    st7796_fill_rect(PANEL.x0, PANEL.y0, PANEL.w, PANEL.h, 0);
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
    for (int y = PANEL_PC_Y; y < PANEL_PC_Y + 32; y++) for (int x = PANEL.x0; x < ST7796_WIDTH; x++) if (fb[y][x]) n++;
    return n;
}
static int set_power_shows(uint8_t pct, bool failed, bool visible) {
    memcpy(saved, fb, sizeof fb);
    panel_draw_set_power(&PANEL, pct, failed, visible, 0);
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
    st.mode = MODE_AUTO; st.sensor_connected = true; st.baby = BABY_OK;
    now = 0;
    display_update(&st, now);

    /* ---- 1. BABY_NONE ---- */
    st.baby = BABY_NONE; run_to(100);
    int nonblack = 0;
    for (int y = FACE_Y0; y < FACE_Y0 + FACE_SZ; y++) for (int x = FACE_X0; x < FACE_X0 + FACE_SZ; x++) {
        if (y == DIV2_Y) continue;                      /* horizontal divider */
        if (fb[y][x]) nonblack++;
    }
    CHECK(nonblack == 0, "BABY_NONE: %d non-background pixels in face box", nonblack);
    CHECK(fb[DIV2_Y][CX] == COLOR_DIM_GREY, "BABY_NONE: divider2 gone");
    int therm = 0;
    for (int y = THERM_Y; y < THERM_Y + THERM_SZ; y++) for (int x = THERM_X; x < THERM_X + THERM_SZ; x++) if (fb[y][x]) therm++;
    CHECK(therm == 0, "BABY_NONE: thermometer cue still shown (%d px)", therm);
    st.baby = BABY_HOT; run_to(200);
    memcpy(saved, fb, sizeof fb);
    baby_draw(CX, FACE_CY, BABY_HOT, 0); cue_icon_thermometer_draw(THERM_X, THERM_Y, 0);
    gfx_hline(DIV_X, DIV2_Y, PDIV_X - DIV_X, COLOR_DIM_GREY);
    CHECK(memcmp(saved, fb, sizeof fb) == 0, "BABY_NONE -> HOT: screen doesn't match a fresh face draw");
    st.baby = BABY_OK; run_to(300);

    /* ---- 2. stopped: 00:00 steady ---- */
    int sh, bl, ye;
    watch(3000, 0, &sh, &bl, &ye);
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
    uint32_t frozen = 0; for (uint32_t s = 60; s < 70; s++) if (timer_shows(s, false) || timer_shows(s, true)) frozen = s;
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
    CHECK(mx1 - mx0 >= 54 && MODE_X + mx1 < DIV_X, "MANUAL: ink x %d..%d, want >= 55 wide, left of the divider", mx0, mx1);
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

    /* ---- 12. heater: 100 % then failed (rays off) leaves exactly a
     * fresh failed drawing - no stale ray pixels - and touches nothing
     * outside its own area (the face, icons, dividers) ---- */
    st.heater_percent = 100; st.heater_failed = false; run_to(now + 100);
    st.heater_failed = true; run_to(now + 100);
    memcpy(saved, fb, sizeof fb);
    gfx_fill_rect(DIV_X + 1, 0, PDIV_X - DIV_X - 1, FACE_Y0, 0);
    heat_indicator_update(CX, 28, 140, 16, 54, 116, 100, true, 0);
    CHECK(memcmp(saved, fb, sizeof fb) == 0, "heater 100%% -> failed: stale pixels above the face");
    st.heater_failed = false; st.heater_percent = 40; run_to(now + 100);
    int ray = 0; for (int y = 54; y < 116; y++) if (fb[y][CX]) ray++;
    CHECK(ray > 15, "heater 40%%: centre ray missing (%d px)", ray);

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
    for (int y = PANEL_SP_Y; y < PANEL_SP_Y + 60; y++) for (int x = 0; x < 38; x++) if (fb[y][sp_x0() + x]) lead++;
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
    for (int y = 0; y < ST7796_HEIGHT; y++) for (int x = sp_x0() + 3 * 38 + 16; x < ST7796_WIDTH; x++)
        if (y >= PANEL_SP_Y && y < PANEL_SP_Y + 60 && fb[y][x]) unit++;
    CHECK(unit > 20, "setpoint: the unit (deg C) is missing");

    /* ---- 15. heater percent + bargraph ---- */
    static const struct { uint8_t pct; int lit; } bars[] = {
        { 0, 0 }, { 1, 1 }, { 5, 1 }, { 10, 1 }, { 11, 2 }, { 70, 7 }, { 99, 10 }, { 100, 10 }, { 150, 10 },
    };
    for (unsigned k = 0; k < sizeof bars / sizeof *bars; k++) {
        st.heater_percent = bars[k].pct; run_to(now + 50);
        CHECK(panel_lit_segments(bars[k].pct) == bars[k].lit, "%u%%: lit_segments %d, want %d",
              bars[k].pct, panel_lit_segments(bars[k].pct), bars[k].lit);
        uint16_t on = heat_color_for_percent(bars[k].pct > 100 ? 100 : bars[k].pct);
        for (int i = 0; i < 10; i++) {
            uint16_t c = fb[SEG_CY][SEG_X(i) + 8], edge = fb[PANEL_BAR_Y][SEG_X(i)];
            if (i < bars[k].lit) CHECK(c == on, "%u%%: segment %d not lit", bars[k].pct, i);
            else CHECK(c == 0 && edge == COLOR_DIM_GREY, "%u%%: segment %d not an unlit outline", bars[k].pct, i);
        }
        CHECK(panel_heater_matches(bars[k].pct, false), "%u%%: panel readout/bar differs from a fresh draw", bars[k].pct);
    }
    st.heater_percent = 70; st.heater_failed = true; run_to(now + 50);
    CHECK(panel_heater_matches(70, true), "heater failed: panel differs from a fresh failed draw");
    for (int i = 0; i < 10; i++) CHECK(fb[SEG_CY][SEG_X(i) + 8] == 0, "heater failed: segment %d lit", i);
    st.heater_failed = false; run_to(now + 50);
    CHECK(fb[SEG_CY][SEG_X(6) + 8] == heat_color_for_percent(70), "failed -> ok: bar not back");

    /* ---- 16. the panel stays right of its divider, the left UI left of it ---- */
    for (int y = 0; y < ST7796_HEIGHT; y++)
        if (fb[y][PDIV_X] != COLOR_DIM_GREY) { CHECK(0, "panel divider broken at y=%d", y); break; }
    CHECK(fb[DIV2_Y][PDIV_X - 1] == COLOR_DIM_GREY && fb[DIV2_Y][PDIV_X + 2] != COLOR_DIM_GREY,
          "horizontal divider should end at the panel divider");

    /* ---- 17. order in the panel: bargraph, HEATER + percent, divider,
     * SET + setpoint (2026-12-02) ---- */
    CHECK(PANEL_BAR_Y + PANEL_BAR_H < PANEL_HEATER_LABEL_Y && PANEL_HEATER_LABEL_Y < PANEL_PC_Y &&
          PANEL_PC_Y + 32 < PANEL_DIVIDER_Y && PANEL_DIVIDER_Y < PANEL_SET_LABEL_Y &&
          PANEL_SP_Y + 60 <= ST7796_HEIGHT, "panel rows out of order or off screen");
    CHECK(fb[PANEL_DIVIDER_Y][PANEL.x0 + 5] == COLOR_DIM_GREY, "panel divider missing at y=%d", PANEL_DIVIDER_Y);
    int heater_ink = 0, sp_ink = 0;
    for (int y = 0; y < PANEL_DIVIDER_Y; y++) for (int x = PANEL.x0; x < ST7796_WIDTH; x++) if (fb[y][x]) heater_ink++;
    for (int y = PANEL_DIVIDER_Y + 1; y < ST7796_HEIGHT; y++) for (int x = PANEL.x0; x < ST7796_WIDTH; x++) if (fb[y][x]) sp_ink++;
    st.heater_percent = 0; st.setpoint_x10 = 0; run_to(now + 50);
    int heater_ink0 = 0, sp_ink0 = 0;
    for (int y = 0; y < PANEL_DIVIDER_Y; y++) for (int x = PANEL.x0; x < ST7796_WIDTH; x++) if (fb[y][x]) heater_ink0++;
    for (int y = PANEL_DIVIDER_Y + 1; y < ST7796_HEIGHT; y++) for (int x = PANEL.x0; x < ST7796_WIDTH; x++) if (fb[y][x]) sp_ink0++;
    CHECK(heater_ink != heater_ink0, "heater change didn't show above the panel divider");
    CHECK(sp_ink != sp_ink0, "setpoint change didn't show below the panel divider");

    /* ---- 18. manual mode: no setpoint; the heater power big in the SET
     * row instead, and no small number under HEATER ---- */
    st.mode = MODE_AUTO; st.setpoint_x10 = 365; st.heater_percent = 70; st.heater_failed = false;
    st.setpoint_editing = false; run_to(now + 100);
    CHECK(panel_is_fresh() && small_number_ink() > 0, "auto: panel not as expected");
    st.mode = MODE_MANUAL; run_to(now + 100);
    CHECK(panel_is_fresh(), "auto -> manual: panel isn't a fresh manual draw (leftover setpoint?)");
    CHECK(set_power_shows(70, false, true), "manual: SET row should show 70%%");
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
