
#ifndef PSX_ART_H
#define PSX_ART_H
#include <stdint.h>

typedef struct { uint8_t page, u, v; } psx_art_pos;
#define PSX_ART_PAGES 6
#define PSX_ART_SPRITES 821
#define PSX_ART_GLYPHS 96
extern const psx_art_pos psx_art_sprite[PSX_ART_SPRITES];
extern const psx_art_pos psx_art_glyph[PSX_ART_GLYPHS];
#endif
