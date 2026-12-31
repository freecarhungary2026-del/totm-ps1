#ifndef TM_GFX_H
#define TM_GFX_H
#include <stdbool.h>
#include <stdint.h>

void gfx_init(void);
void gfx_begin(void);
void gfx_fill(int x, int y, int w, int h, uint16_t tint);
void gfx_sprite(int id, int x, int y, int r, bool flip, uint16_t tint, int s, bool ink_only);
void gfx_wall_cell(int set, int variant, int mask, int x, int y, uint16_t tint);
void gfx_scanlines(uint16_t tint);
void gfx_glyph(int c, int x, int y, uint16_t tint);
void gfx_present(void);

#endif
