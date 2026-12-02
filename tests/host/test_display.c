/*
 * test_display.c - host test of input/display.c: runs it against
 * fake_st7796.c (a framebuffer instead of SPI) and checks the pixels.
 * Covers BABY_NONE, the APGAR clock (start/pause/continue/reset), the
 * AUTO/MAN mode word, and the 320x480 layout (nothing off screen, the
 * text grid centred, heater redraws leaving no stale pixels).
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
/* the generated sizes (the bitmap headers themselves define arrays, so
 * including them here would define them twice) */
#define DIGIT_W 25
#define DIGIT_H 40
#define COLON_W 15
#define FONT_W  12
#define FONT_H  20
extern uint16_t fb[ST7796_HEIGHT][ST7796_WIDTH];
extern int offscreen_blits;
extern const uint16_t icon_auto_on[ICON_W * ICON_H], icon_man_on[ICON_W * ICON_H];

/* layout, as in display.c */
#define CX       198                  /* content centre x */
#define FACE_CY  300
#define FACE_X0  (CX - 100)           /* 200x200 face box */
#define FACE_Y0  (FACE_CY - 100)
#define DIV_X    82
#define DIV2_Y   390
#define THERM_X  262
#define THERM_Y  275
#define THERM_SZ 50
#define MODE_X   5                    /* icon slot 3: x = 5, y = 3 * 120 + 25 */
#define MODE_Y   385

#define TX (CX - (DIGIT_W*4+COLON_W)/2)
#define TY 405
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
    for (int y = 0; y < ICON_H; y++) for (int x = 0; x < ICON_W; x++)
        if (fb[MODE_Y + y][MODE_X + x] != bmp[y * ICON_W + x]) return 0;
    return 1;
}
/* count pixels in the mode slot: near-white vs coloured (any pixel whose
 * R, G and B differ noticeably - anti-aliased white text is grey) */
static void mode_slot_colours(int *white, int *coloured) {
    *white = *coloured = 0;
    for (int y = 0; y < ICON_H; y++) for (int x = 0; x < ICON_W; x++) {
        uint16_t c = fb[MODE_Y + y][MODE_X + x];
        int r = (c >> 11) << 3, g = ((c >> 5) & 0x3F) << 2, b = (c & 0x1F) << 3;
        if (r > 200 && g > 200 && b > 200) (*white)++;
        int hi = r > g ? (r > b ? r : b) : (g > b ? g : b);
        int lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
        if (hi - lo > 24) (*coloured)++;
    }
}

static warmer_display_state_t st;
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

int main(void) {
    display_init();
    st.mode = MODE_AUTO; st.sensor_connected = true; st.baby = BABY_OK;
    now = 0;
    display_update(&st, now);

    /* ---- 1. BABY_NONE ---- */
    st.baby = BABY_NONE; run_to(100);
    int nonblack = 0;
    for (int y = FACE_Y0; y < FACE_Y0 + 200; y++) for (int x = FACE_X0; x < FACE_X0 + 200; x++) {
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
    gfx_hline(DIV_X, DIV2_Y, ST7796_WIDTH - DIV_X, COLOR_DIM_GREY);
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
    CHECK(mode_slot_is(icon_man_on) && wh > 20 && orr == 0, "MAN: bitmap=%d white=%d coloured=%d", mode_slot_is(icon_man_on), wh, orr);
    st.mode = MODE_AUTO; run_to(now + 100);
    CHECK(mode_slot_is(icon_auto_on), "MAN -> AUTO: slot not redrawn");
    st.mode = MODE_MANUAL; st.screen_mode = DISPLAY_MODE_TEXT; run_to(now + 100);
    st.screen_mode = DISPLAY_MODE_GRAPHICAL; run_to(now + 100);
    CHECK(mode_slot_is(icon_man_on), "MAN after text mode: slot wrong");

    /* ---- 12. heater: 100 % then failed (rays off) leaves exactly a
     * fresh failed drawing - no stale ray pixels - and touches nothing
     * outside its own area (the face, icons, dividers) ---- */
    st.heater_percent = 100; st.heater_failed = false; run_to(now + 100);
    st.heater_failed = true; run_to(now + 100);
    memcpy(saved, fb, sizeof fb);
    gfx_fill_rect(DIV_X + 1, 0, ST7796_WIDTH - DIV_X - 1, FACE_Y0, 0);
    heat_indicator_update(CX, 50, 175, 20, 84, 194, 100, true, 0);
    CHECK(memcmp(saved, fb, sizeof fb) == 0, "heater 100%% -> failed: stale pixels above the face");
    st.heater_failed = false; st.heater_percent = 40; run_to(now + 100);
    int ray = 0; for (int y = 84; y < 194; y++) if (fb[y][CX]) ray++;
    CHECK(ray > 50, "heater 40%%: centre ray missing (%d px)", ray);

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
    CHECK(gx == 34 && gy == 80, "text grid origin %d,%d, want 34,80", gx, gy);
    CHECK(x0 >= gx && x1 < gx + TEXT_COLS * FONT_W && x0 < gx + FONT_W && x1 >= gx + (TEXT_COLS - 1) * FONT_W,
          "text row 15 spans x %d..%d, outside cells %d..%d", x0, x1, gx, gx + TEXT_COLS * FONT_W - 1);
    CHECK(y0 >= gy + 15 * FONT_H && y1 < gy + 16 * FONT_H, "text row 15 spans y %d..%d", y0, y1);
    st.screen_mode = DISPLAY_MODE_GRAPHICAL; run_to(now + 100);

    /* ---- 14. nothing was ever blitted (partly) off screen ---- */
    CHECK(offscreen_blits == 0, "%d bitmap blits fell (partly) off the 320x480 screen", offscreen_blits);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
