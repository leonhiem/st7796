/*
 * panel.c - see panel.h.
 */
#include "panel.h"
#include "st7796.h"
#include "gfx.h"
#include "heat_indicator.h"
#include "panel_bitmaps.h"

/* vertical layout inside the box, from its top (box height 320) */
#define SET_LABEL_Y      22
#define SP_Y             52                  /* setpoint row, SP_H = 60 tall */
#define DIVIDER_Y        140
#define HEATER_LABEL_Y   162
#define PC_Y             192                 /* percent row, PC_H = 32 tall */
#define BAR_Y            240
#define BAR_H            52
#define N_SEG            10
#define SEG_W            17
#define SEG_GAP          2
#define BAR_W            (N_SEG * SEG_W + (N_SEG - 1) * SEG_GAP)
#define SEG_OFF_COLOR    COLOR_DIM_GREY      /* unlit segment outline: as the
                                              * dividers. Outline, not fill: at
                                              * low percent the lit colour is a
                                              * dark grey too */

/* setpoint row: "dd.d" + 6px + "°C", centred as one block */
#define SP_VALUE_W       (3 * SP_W + SP_DOT_W)
#define SP_UNIT_GAP      6
#define SP_ROW_W         (SP_VALUE_W + SP_UNIT_GAP + LABEL_UNIT_C_W)

/* percent row: always 3 digit cells + '%' (blank leading cells), so the
 * '%' doesn't move as the number changes */
#define PC_ROW_W         (3 * PC_W + PC_PCT_W)

static const uint16_t *const SP_DIGITS[10] = {
    sp_digit_0, sp_digit_1, sp_digit_2, sp_digit_3, sp_digit_4,
    sp_digit_5, sp_digit_6, sp_digit_7, sp_digit_8, sp_digit_9,
};
static const uint16_t *const PC_DIGITS[10] = {
    pc_digit_0, pc_digit_1, pc_digit_2, pc_digit_3, pc_digit_4,
    pc_digit_5, pc_digit_6, pc_digit_7, pc_digit_8, pc_digit_9,
};

static int16_t cx(const panel_box_t *b) { return b->x0 + b->w / 2; }

void panel_draw_frame(const panel_box_t *b, uint16_t bg) {
    (void)bg;
    st7796_draw_bitmap(cx(b) - LABEL_SET_W / 2, b->y0 + SET_LABEL_Y,
                       LABEL_SET_W, LABEL_SET_H, label_set);
    st7796_draw_bitmap(cx(b) - LABEL_HEATER_W / 2, b->y0 + HEATER_LABEL_Y,
                       LABEL_HEATER_W, LABEL_HEATER_H, label_heater);
    gfx_hline(b->x0, b->y0 + DIVIDER_Y, b->w, COLOR_DIM_GREY);
    /* the unit belongs to the value row but never changes (and stays
     * during the editing blink) */
    int16_t x = cx(b) - SP_ROW_W / 2 + SP_VALUE_W + SP_UNIT_GAP;
    st7796_draw_bitmap(x, b->y0 + SP_Y + 4, LABEL_UNIT_C_W, LABEL_UNIT_C_H, label_unit_c);
}

void panel_draw_setpoint(const panel_box_t *b, uint16_t setpoint_x10,
                         bool visible, uint16_t bg) {
    int16_t x = cx(b) - SP_ROW_W / 2;
    int16_t y = b->y0 + SP_Y;
    if (!visible) {
        st7796_fill_rect(x, y, SP_VALUE_W, SP_H, bg);
        return;
    }
    if (setpoint_x10 > 999) setpoint_x10 = 999;
    const uint16_t *c[3];
    if (setpoint_x10 == 0) {
        c[0] = c[1] = c[2] = sp_minus;
    } else {
        c[0] = SP_DIGITS[setpoint_x10 / 100];
        c[1] = SP_DIGITS[(setpoint_x10 / 10) % 10];
        c[2] = SP_DIGITS[setpoint_x10 % 10];
    }
    if (setpoint_x10 != 0 && setpoint_x10 < 100) {
        st7796_fill_rect(x, y, SP_W, SP_H, bg);      /* " 9.5", no leading 0 */
    } else {
        st7796_draw_bitmap(x, y, SP_W, SP_H, c[0]);
    }
    x += SP_W;
    st7796_draw_bitmap(x, y, SP_W, SP_H, c[1]);     x += SP_W;
    st7796_draw_bitmap(x, y, SP_DOT_W, SP_H, sp_dot); x += SP_DOT_W;
    st7796_draw_bitmap(x, y, SP_W, SP_H, c[2]);
}

int panel_lit_segments(uint8_t percent) {
    if (percent > 100) percent = 100;
    return (percent + 9) / 10;      /* any output at all lights one */
}

void panel_draw_heater(const panel_box_t *b, uint8_t percent,
                       bool heater_failed, uint16_t bg) {
    if (percent > 100) percent = 100;

    /* readout */
    int16_t x = cx(b) - PC_ROW_W / 2;
    int16_t y = b->y0 + PC_Y;
    const uint16_t *c[3] = { 0, 0, 0 };     /* 0 = blank cell */
    if (heater_failed) {
        c[1] = c[2] = pc_minus;
    } else {
        if (percent >= 100) c[0] = PC_DIGITS[1];
        if (percent >= 10)  c[1] = PC_DIGITS[(percent / 10) % 10];
        c[2] = PC_DIGITS[percent % 10];
    }
    for (int i = 0; i < 3; i++, x += PC_W) {
        if (c[i]) st7796_draw_bitmap(x, y, PC_W, PC_H, c[i]);
        else      st7796_fill_rect(x, y, PC_W, PC_H, bg);
    }
    st7796_draw_bitmap(x, y, PC_PCT_W, PC_H, pc_percent);

    /* bar */
    int lit = heater_failed ? 0 : panel_lit_segments(percent);
    uint16_t on = heat_color_for_percent(percent);
    x = cx(b) - BAR_W / 2;
    for (int i = 0; i < N_SEG; i++, x += SEG_W + SEG_GAP) {
        if (i < lit) {
            st7796_fill_rect(x, b->y0 + BAR_Y, SEG_W, BAR_H, on);
        } else {
            st7796_fill_rect(x, b->y0 + BAR_Y, SEG_W, BAR_H, bg);
            gfx_rect(x, b->y0 + BAR_Y, SEG_W, BAR_H, SEG_OFF_COLOR);
        }
    }
}
