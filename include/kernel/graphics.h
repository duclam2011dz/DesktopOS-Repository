#ifndef DESKTOPOS_GRAPHICS_H
#define DESKTOPOS_GRAPHICS_H
#include <kernel/types.h>
void graphics_init(void *address,uint64_t width,uint64_t height,uint64_t pitch,uint16_t bpp,uint8_t model,uint8_t rs,uint8_t rshift,uint8_t gs,uint8_t gshift,uint8_t bs,uint8_t bshift);
void graphics_present(void);
void graphics_clear(uint32_t color);
void put_pixel(int x,int y,uint32_t color);
void draw_rect(int x,int y,int w,int h,uint32_t color);
void draw_line(int x0,int y0,int x1,int y1,uint32_t color);
void draw_circle(int cx,int cy,int radius,uint32_t color);
void draw_bitmap(int x,int y,int w,int h,const uint32_t *pixels);
void draw_char(int x,int y,char ch,uint32_t fg,uint32_t bg);
void draw_string(int x,int y,const char *s,uint32_t fg,uint32_t bg);
void graphics_emergency_text(const char *s,uint32_t color);
uint64_t graphics_width(void);
uint64_t graphics_height(void);
#endif
