#include "lcdBase.h"
#include <string.h>
#include <math.h>

/* ─── Stan jak w klasie ─── */
static uint8_t frame_buffer_[64][16];
uint8_t (*lcd_base_frame(void))[16] { return frame_buffer_; }

uint8_t font_length_sysinfo, font_characters_space, font_space;
uint8_t font_x, font_y, font_size_x, font_size_y;
bool    inverting_text = false, inverting_space = false;

static const uint8_t *font_data;
static uint8_t count_char;
static uint8_t char_utf_8_1, char_utf_8_2;
static uint16_t char_count_utf_8;

/* Makro PROGMEM/pgm_read_* – na ESP-IDF zwykły dostęp do const */
#define pgm_read_byte_near(p) (*(const uint8_t*)(p))

/* ─── UTF-8 jak w oryginale ───  :contentReference[oaicite:22]{index=22} */
static uint16_t utf8_step(uint8_t d)
{
    uint16_t ch = 0;
    if (char_count_utf_8 == 0) { char_utf_8_1 |= d; char_count_utf_8 = 1; }
    else if (char_count_utf_8 == 1) { char_utf_8_2 |= d; char_count_utf_8 = 2; }
    if (char_count_utf_8 == 2) {
        ch = ((uint16_t)char_utf_8_1<<8) | char_utf_8_2;
        char_utf_8_1 = char_utf_8_2 = 0; char_count_utf_8 = 0;
        return ch;
    }
    return 0;
}

/* ─── write_char() 1:1 ───  :contentReference[oaicite:23]{index=23} */
void lcd_base_write_char(uint16_t character)
{
    character -= 32;
    uint8_t temp_data, count_space = 0;
    uint32_t count_var;

    for (uint8_t cx=0; cx<font_size_x; cx++) {
        count_var = cx + font_length_sysinfo + (character * font_size_x);
        if ((uint8_t)pgm_read_byte_near(font_data+count_var) != 0) {
            for (uint8_t cy=0; cy<font_size_y; cy++) {
                temp_data = (((uint8_t)pgm_read_byte_near(font_data+count_var) << (7-cy)) >> 7) & 1;
                if (inverting_text) temp_data ^= 1;
                lcd_base_draw_pixel(font_x + cx - count_space, font_y + cy, temp_data);
            }
            count_char++;
        } else if ((uint8_t)pgm_read_byte_near(font_data+count_var+1) == 0) {
            count_space++;
        }
    }
    font_x += count_char + font_characters_space;
    lcd_base_draw_vline(font_x - 1, font_y, font_size_y, font_characters_space, inverting_space);
    count_char = 0;
}

/* write(uint8_t) portowane – obsługa ASCII/UTF-8  :contentReference[oaicite:24]{index=24} */
static void write_u8(uint8_t c)
{
    if (c - 32 == 0) {
        lcd_base_draw_vline(font_x, font_y, font_size_y, font_space, inverting_space);
        font_x += font_space - 1;
    } else if (c <= 127) {
        lcd_base_write_char(c);
    } else {
        uint16_t cu = utf8_step(c);
        if (cu >= 0xD090 && cu <= 0xD0BF) cu -= 53200;
        else if (cu >= 0xD180 && cu <= 0xD18F) cu -= 53392;
        if (cu != 0) lcd_base_write_char(cu);
    }
}

/* Tekst – minimalny wariant (reszta overloadów z Arduino pomijana)  :contentReference[oaicite:25]{index=25} */
void lcd_base_draw_text(uint8_t x, uint8_t y, const char *s)
{
    count_char = 0; font_x = x; font_y = y;
    while (*s) write_u8((uint8_t)*s++);
    count_char = 0;
}

/* Font init  :contentReference[oaicite:26]{index=26} */
void lcd_base_set_font(const uint8_t *data)
{
    font_length_sysinfo   = data[0];
    font_characters_space = data[1];
    font_space            = data[2];
    font_size_x           = data[3];
    font_size_y           = data[4];
    font_data = data;
}
void lcd_base_set_inverting(bool t, bool s) { inverting_text = t; inverting_space = s; }

/* ─── Primitives (1:1) ───  :contentReference[oaicite:27]{index=27} */
void lcd_base_draw_pixel(uint8_t x, uint8_t y, uint8_t pixel)
{
    if (x <= 127 && y <= 63) {
        uint8_t xb = x/8, bit = x%8;
        if (pixel) frame_buffer_[y][xb] |=  (1 << (7 - bit));
        else       frame_buffer_[y][xb] &= ~(1 << (7 - bit));
    }
}
void lcd_base_draw_hline(uint8_t x, uint8_t y, uint8_t len, uint8_t w, uint8_t p)
{
    for (int i=0;i<len;i++) for (int j=0;j<w;j++) lcd_base_draw_pixel(x+i, y+j, p);
}
void lcd_base_draw_vline(uint8_t x, uint8_t y, uint8_t len, uint8_t w, uint8_t p)
{
    for (int i=0;i<len;i++) for (int j=0;j<w;j++) lcd_base_draw_pixel(x+j, y+i, p);
}
void lcd_base_draw_box(uint8_t x, uint8_t y, uint8_t ex, uint8_t ey, uint8_t bw, uint8_t p)
{
    lcd_base_draw_hline(x, y, ex, bw, p);
    lcd_base_draw_hline(x, y+ey-bw, ex, bw, p);
    lcd_base_draw_vline(x, y, ey, bw, p);
    lcd_base_draw_vline(x+ex-bw, y, ey, bw, p);
}
void lcd_base_draw_fill_box(uint8_t x, uint8_t y, uint8_t ex, uint8_t ey, uint8_t p)
{
    lcd_base_draw_hline(x, y, ex, ey, p);
}
void lcd_base_draw_circle(uint8_t x, uint8_t y, uint8_t r, uint8_t p)
{
    int x0=r,y0=0,dx=1-(r<<1),dy=0,err=0,xc=x,yc=y;
    while (x0>=y0){
        lcd_base_draw_pixel(xc+x0,yc+y0,p); lcd_base_draw_pixel(xc+y0,yc+x0,p);
        lcd_base_draw_pixel(xc-y0,yc+x0,p); lcd_base_draw_pixel(xc-x0,yc+y0,p);
        lcd_base_draw_pixel(xc-x0,yc-y0,p); lcd_base_draw_pixel(xc-y0,yc-x0,p);
        lcd_base_draw_pixel(xc+y0,yc-x0,p); lcd_base_draw_pixel(xc+x0,yc-y0,p);
        y0++; err+=dy; dy+=2;
        if (((err<<1)+dx)>0){ x0--; err+=dx; dx+=2; }
    }
}
void lcd_base_draw_fill_circle(uint8_t x, uint8_t y, uint8_t r, uint8_t p)
{
    int x0=r,y0=0,xchg=1-(r<<1),ychg=0,err=0;	
    while (x0>=y0){
        for (int i=x-x0;i<=x+x0;i++){ lcd_base_draw_pixel(i,y+y0,p); lcd_base_draw_pixel(i,y-y0,p); }
        for (int i = x - y0; i <= x + y0; i++) { lcd_base_draw_pixel(i, y + x0, p); lcd_base_draw_pixel(i, y - x0, p); }
        y0++; err+=ychg; ychg+=2;
        if (((err<<1)+xchg)>0){ x0--; err+=xchg; xchg+=2; }
    }
}
void lcd_base_draw_bitmap(uint8_t x, uint8_t y, float sx, uint8_t sy, const uint8_t *bmp, uint8_t p)
{
    uint8_t xb = x/8, bit = x%8;
    if (x==0 && y==0 && sx==128 && sy==64){
        int k=0; for(int yy=0;yy<64;yy++) for(int xx=0;xx<16;xx++){
            if (p==0) frame_buffer_[yy][xx] &= ~bmp[k];
            else      frame_buffer_[yy][xx] |=  bmp[k];
            k++;
        }
    } else if ((bit==0) && (x + sx <= 128)) {
        int k=0; for(int i=0;i<sy - y;i++) for(int j=0;j<(int)round((sx - x)/8);j++){
            if (p==0) frame_buffer_[i+y][j + x/8] &= ~bmp[k];
            else      frame_buffer_[i+y][j + x/8] |=  bmp[k];
            k++;
        }
    } else {
        uint8_t tb; int off=0;
        for (int yy=0; yy<sy; yy++){
            for (int i=0;i<(int)round(sx/8);i++){
                for (int b=0;b<8;b++){
                    tb = (p==0) ? (uint8_t)~bmp[i+off] : bmp[i+off];
                    tb <<= b; tb >>= 7;
                    lcd_base_draw_pixel(x + b + i*8, y + yy, tb);
                }
            }
            off += (int)round(sx/8);
        }
    }
}

/* Bufor */
void lcd_base_fill_buffer(bool fill){ memset(frame_buffer_, fill?0xFF:0x00, sizeof(frame_buffer_)); }
void lcd_base_clear_buffer(void){ lcd_base_fill_buffer(false); }
