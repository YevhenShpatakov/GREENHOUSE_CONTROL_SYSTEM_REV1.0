#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Bufor jak w oryginale: 64 wiersze × 16 bajtów (128 bitów)  :contentReference[oaicite:17]{index=17} */
uint8_t (*lcd_base_frame(void))[16];

/* Font & tekst (API minimalne bez Arduino Print – funkcjonalnie 1:1) */
void lcd_base_set_font(const uint8_t *data);
void lcd_base_set_inverting(bool invert_text, bool invert_space);

/* Tekst (warianty „drawText(...)” – wersje C)  :contentReference[oaicite:18]{index=18} */
void lcd_base_draw_text(uint8_t x, uint8_t y, const char *str);

/* Pojedyncze znaki (UTF-8/Cyr) zgodnie z logiką utf8()/write_char()  :contentReference[oaicite:19]{index=19} */
void lcd_base_write_char(uint16_t ch);

/* Primitives (1:1)  :contentReference[oaicite:20]{index=20} */
void lcd_base_draw_pixel(uint8_t x, uint8_t y, uint8_t pixel);
void lcd_base_draw_hline(uint8_t x, uint8_t y, uint8_t len, uint8_t w, uint8_t pixel);
void lcd_base_draw_vline(uint8_t x, uint8_t y, uint8_t len, uint8_t w, uint8_t pixel);
void lcd_base_draw_box(uint8_t x, uint8_t y, uint8_t ex, uint8_t ey, uint8_t bw, uint8_t pixel);
void lcd_base_draw_fill_box(uint8_t x, uint8_t y, uint8_t ex, uint8_t ey, uint8_t pixel);
void lcd_base_draw_circle(uint8_t x, uint8_t y, uint8_t r, uint8_t pixel);
void lcd_base_draw_fill_circle(uint8_t x, uint8_t y, uint8_t r, uint8_t pixel);
void lcd_base_draw_bitmap(uint8_t x, uint8_t y, float sx, uint8_t sy, const uint8_t *bmp, uint8_t pixel);

/* Bufor – narzędzia */
void lcd_base_fill_buffer(bool fill);
void lcd_base_clear_buffer(void);

/* Ustawienia czcionki/tekstu – takie jak w oryginale  :contentReference[oaicite:21]{index=21} */
extern uint8_t font_length_sysinfo;
extern uint8_t font_characters_space;
extern uint8_t font_space;
extern uint8_t font_x;
extern uint8_t font_y;
extern uint8_t font_size_x;
extern uint8_t font_size_y;
extern bool    inverting_text;
extern bool    inverting_space;
