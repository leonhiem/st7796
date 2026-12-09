/* fake_st7796.c - st7796.h on the host: draws into fb[][] instead of SPI. */
#include "st7796.h"
#include <string.h>
uint16_t fb[ST7796_HEIGHT][ST7796_WIDTH];
int backlight = -1;              /* -1: never set; 0 off; 1 on */
void st7796_init(void) { backlight = 0; }    /* as the real one: pin low */
void st7796_backlight(bool on) { backlight = on; }
void st7796_set_addr_window(uint16_t a, uint16_t b, uint16_t c, uint16_t d) {(void)a;(void)b;(void)c;(void)d;}
void st7796_write_cmd(uint8_t c) {(void)c;}
void st7796_write_data(uint8_t d) {(void)d;}
void st7796_write_data_buf(const uint8_t *b, size_t n) {(void)b;(void)n;}
void st7796_draw_pixel(int16_t x, int16_t y, uint16_t c) {
    if (x >= 0 && y >= 0 && x < ST7796_WIDTH && y < ST7796_HEIGHT) fb[y][x] = c;
}
void st7796_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) st7796_draw_pixel(x + i, y + j, c);
}
void st7796_fill_screen(uint16_t c) { st7796_fill_rect(0, 0, ST7796_WIDTH, ST7796_HEIGHT, c); }
/* the real driver skips a bitmap that doesn't fit on screen entirely;
 * count those so the test can check the layout never does that */
int offscreen_blits;
void st7796_draw_bitmap(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *b) {
    if (x < 0 || y < 0 || x + w > ST7796_WIDTH || y + h > ST7796_HEIGHT) { offscreen_blits++; return; }
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) st7796_draw_pixel(x + i, y + j, b[j * w + i]);
}
