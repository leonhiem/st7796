/*
 * panel.h - The landscape layout's right-hand panel: the temperature
 * setpoint and the heater-power bargraph (see display.h for where it
 * sits, and art/render_panel.py for the glyphs).
 *
 *   SET                    caption
 *   36.5 °C                setpoint, big; "--.-" when there is none;
 *                          blinks while it's being adjusted
 *   ------------------     dim divider
 *   HEATER                 caption
 *   70%                    heater output; "--%" when the heater failed
 *   [■■■■■■■□□□]           10 segments, lit = ceil(percent / 10), filled
 *                          in the heater element's colour for that
 *                          percent (heat_indicator.c); unlit ones are a
 *                          dim outline; all unlit when failed
 */
#ifndef PANEL_H
#define PANEL_H

#include <stdint.h>
#include <stdbool.h>

/* The panel's box; everything is centred on x0 + w / 2. */
typedef struct {
    int16_t x0, y0, w, h;
} panel_box_t;

/* Captions and the divider: static, drawn once per full repaint. */
void panel_draw_frame(const panel_box_t *b, uint16_t bg);

/* The setpoint value, in 0.1 °C (365 = 36.5 °C). 0 shows "--.-";
 * values over 99.9 °C show 99.9. `visible` false blanks the value
 * (the "off" half of the editing blink); the °C unit stays. */
void panel_draw_setpoint(const panel_box_t *b, uint16_t setpoint_x10,
                         bool visible, uint16_t bg);

/* The percent readout and the bargraph. */
void panel_draw_heater(const panel_box_t *b, uint8_t percent,
                       bool heater_failed, uint16_t bg);

/* Number of lit segments for `percent` (0..10), for tests. */
int panel_lit_segments(uint8_t percent);

#endif /* PANEL_H */
