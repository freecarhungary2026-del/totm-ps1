#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <psxgpu.h>
#include "art.h"
#include "gfx.h"
#include "psx_art.h"

#define PACKET_LEN 524288
#define OT_LEN 4096
#define CLUT_ROWS 4
#define CLUT_PER_ROW 64
#define CLUT_MAX (CLUT_ROWS * CLUT_PER_ROW)

typedef struct {
  DISPENV disp_env;
  DRAWENV draw_env;
  uint32_t ot[OT_LEN];
  uint8_t buffer[PACKET_LEN] __attribute__((aligned(4)));
} RenderBuffer;

static RenderBuffer buffers[2] __attribute__((aligned(4)));
static int active;
static uint8_t *next_packet;
static int next_z;

static uint16_t page_buf[64 * 256] __attribute__((aligned(4)));
static uint16_t clut_buf[CLUT_ROWS][CLUT_PER_ROW * 16] __attribute__((aligned(4)));
static uint16_t clut_keys[CLUT_MAX];
static uint8_t clut_ink[CLUT_MAX];
static int clut_n;
static int clut_cols[CLUT_ROWS];

static void put_texel(uint16_t *buf, int u, int v, unsigned value) {
  int i = (v << 8) + u;
  int h = i >> 2;
  int sh = (i & 3) * 4;
  uint16_t mask = (uint16_t)(0xFu << sh);
  buf[h] = (uint16_t)((buf[h] & ~mask) | ((uint16_t)(value & 0xFu) << sh));
}

static void build_page_sprite(uint16_t *buf, int id) {
  const tm_sprite *sp = &tm_sprites[id];
  const psx_art_pos *pos = &psx_art_sprite[id];
  int w = sp->w, h = sp->h;
  if (!w || !h) return;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int k = j * w + i;
      if (!(tm_cover[sp->at + (k >> 3)] & (128 >> (k & 7)))) continue;
      unsigned v = (tm_ink[sp->at + (k >> 3)] & (128 >> (k & 7))) ? 2u : 1u;
      put_texel(buf, pos->u + i, pos->v + j, v);
    }
}

static void build_page_glyph(uint16_t *buf, int c) {
  const tm_glyph *gl = &tm_glyphs[c];
  const psx_art_pos *pos = &psx_art_glyph[c];
  int w = gl->w, h = gl->h;
  if (!w || !h) return;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int k = j * w + i;
      if (tm_font_bits[gl->at + (k >> 3)] & (128 >> (k & 7)))
        put_texel(buf, pos->u + i, pos->v + j, 2u);
    }
}

static void upload_pages(void) {
  for (int p = 0; p < PSX_ART_PAGES; p++) {
    memset(page_buf, 0, sizeof page_buf);
    for (int i = 0; i < TM_SPRITES; i++)
      if (psx_art_sprite[i].page == p) build_page_sprite(page_buf, i);
    for (int c = 0; c < 96; c++)
      if (psx_art_glyph[c].page == p) build_page_glyph(page_buf, c);
    RECT r = {320 + p * 64, 0, 64, 256};
    LoadImage(&r, (uint32_t *)page_buf);
    DrawSync(0);
  }
}

void gfx_init(void) {
  SetDefDrawEnv(&buffers[0].draw_env, 0, 0, 320, 240);
  SetDefDispEnv(&buffers[1].disp_env, 0, 240, 320, 240);
  SetDefDispEnv(&buffers[0].disp_env, 0, 0, 320, 240);
  SetDefDrawEnv(&buffers[1].draw_env, 0, 240, 320, 240);
  for (int b = 0; b < 2; b++) {
    setRGB0(&buffers[b].draw_env, 0, 0, 0);
    buffers[b].draw_env.isbg = 1;
    buffers[b].draw_env.dtd = 1;
    ClearOTagR(buffers[b].ot, OT_LEN);
  }
  active = 0;
  next_packet = buffers[0].buffer;
  next_z = OT_LEN - 1;
  clut_n = 0;
  memset(clut_cols, 0, sizeof clut_cols);
  upload_pages();
  PutDispEnv(&buffers[0].disp_env);
  SetDispMask(1);
}

void gfx_begin(void) {
  clut_n = 0;
  memset(clut_cols, 0, sizeof clut_cols);
}

static void *alloc_prim(size_t size, int *z) {
  RenderBuffer *fb = &buffers[active];
  if (next_packet + size > fb->buffer + PACKET_LEN) return 0;
  void *p = next_packet;
  next_packet += size;
  *z = next_z;
  if (next_z > 0) next_z--;
  return p;
}

static int clut_slot(uint16_t tint, bool ink_only) {
  for (int i = 0; i < clut_n; i++)
    if (clut_keys[i] == tint && clut_ink[i] == (uint8_t)ink_only) return i;
  if (clut_n >= CLUT_MAX) return -1;
  int slot = clut_n++;
  int row = slot / CLUT_PER_ROW;
  int col = slot % CLUT_PER_ROW;
  clut_keys[slot] = tint;
  clut_ink[slot] = ink_only ? 1 : 0;
  if (col + 1 > clut_cols[row]) clut_cols[row] = col + 1;
  uint16_t *c = &clut_buf[row][col * 16];
  unsigned r5 = (tint >> 11) & 31;
  unsigned g5 = ((tint >> 5) & 63) >> 1;
  unsigned b5 = tint & 31;
  for (int i = 0; i < 16; i++) c[i] = 0;
  c[1] = ink_only ? 0 : 0x8000;
  c[2] = (uint16_t)(0x8000u | r5 | (g5 << 5) | (b5 << 10));
  return slot;
}

void gfx_fill(int x, int y, int w, int h, uint16_t tint) {
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w > 320 ? 320 : x + w;
  int y1 = y + h > 240 ? 240 : y + h;
  if (x0 >= x1 || y0 >= y1) return;
  int z;
  TILE *p = (TILE *)alloc_prim(sizeof(TILE), &z);
  if (!p) return;
  setTile(p);
  setXY0(p, x0, y0);
  setWH(p, x1 - x0, y1 - y0);
  unsigned r5 = (tint >> 11) & 31, g5 = ((tint >> 5) & 63) >> 1, b5 = tint & 31;
  setRGB0(p, (r5 << 3) | (r5 >> 2), (g5 << 3) | (g5 >> 2), (b5 << 3) | (b5 >> 2));
  addPrim(&buffers[active].ot[z], p);
}

static void draw_quad(int page, int u, int v, int w, int h, int x, int y, int r, bool flip,
                      uint16_t tint, int s, bool ink_only) {
  if (w <= 0 || h <= 0) return;
  int qr = r & 3;
  int bw, bh;
  if (qr == 0 && s == 1) bw = w, bh = h;
  else bw = (qr & 1 ? h : w) * s, bh = (qr & 1 ? w : h) * s;
  if (x >= 320 || y >= 240 || x + bw <= 0 || y + bh <= 0) return;
  int slot = clut_slot(tint, ink_only);
  if (slot < 0) return;
  int z;
  POLY_FT4 *p = (POLY_FT4 *)alloc_prim(sizeof(POLY_FT4), &z);
  if (!p) return;
  setPolyFT4(p);
  setRGB0(p, 128, 128, 128);
  setXY4(p, x, y, x + bw, y, x, y + bh, x + bw, y + bh);
  if (qr == 0 && s == 1 && !flip) {
    setUV4(p, u, v, u + w, v, u, v + h, u + w, v + h);
  } else {
    int uu[4], vv[4];
    switch (qr) {
      case 0: uu[0] = 0, uu[1] = w, uu[2] = 0, uu[3] = w; vv[0] = 0, vv[1] = 0, vv[2] = h, vv[3] = h; break;
      case 1: uu[0] = 0, uu[1] = 0, uu[2] = w, uu[3] = w; vv[0] = h, vv[1] = 0, vv[2] = h, vv[3] = 0; break;
      case 2: uu[0] = w, uu[1] = 0, uu[2] = w, uu[3] = 0; vv[0] = h, vv[1] = h, vv[2] = 0, vv[3] = 0; break;
      default: uu[0] = w, uu[1] = w, uu[2] = 0, uu[3] = 0; vv[0] = 0, vv[1] = h, vv[2] = 0, vv[3] = h; break;
    }
    if (flip) for (int i = 0; i < 4; i++) uu[i] = w - uu[i];
    for (int i = 0; i < 4; i++) uu[i] += u, vv[i] += v;
    setUV4(p, uu[0], vv[0], uu[1], vv[1], uu[2], vv[2], uu[3], vv[3]);
  }
  setTPage(p, 0, 0, 320 + page * 64, 0);
  setClut(p, (slot % CLUT_PER_ROW) * 16, 480 + slot / CLUT_PER_ROW);
  addPrim(&buffers[active].ot[z], p);
}

void gfx_sprite(int id, int x, int y, int r, bool flip, uint16_t tint, int s, bool ink_only) {
  if (id < 0 || id >= TM_SPRITES) return;
  const tm_sprite *sp = &tm_sprites[id];
  const psx_art_pos *pos = &psx_art_sprite[id];
  draw_quad(pos->page, pos->u, pos->v, sp->w, sp->h, x, y, r, flip, tint, s, ink_only);
}

void gfx_glyph(int c, int x, int y, uint16_t tint) {
  if (c <= 0 || c >= 96) return;
  const tm_glyph *gl = &tm_glyphs[c];
  const psx_art_pos *pos = &psx_art_glyph[c];
  draw_quad(pos->page, pos->u, pos->v, gl->w, gl->h, x + gl->x, y + gl->y, 0, false, tint,
            1, false);
}

void gfx_present(void) {
  RenderBuffer *fb = &buffers[active];
  RenderBuffer *other = &buffers[active ^ 1];
  DrawSync(0);
  VSync(0);
  for (int row = 0; row < CLUT_ROWS; row++) {
    int cols = clut_cols[row];
    if (!cols) continue;
    int n = cols * 16, pad = (n + 31) & ~31;
    if (pad > CLUT_PER_ROW * 16) pad = CLUT_PER_ROW * 16;
    for (int i = n; i < pad; i++) clut_buf[row][i] = 0;
    RECT r = {0, (int16_t)(480 + row), (int16_t)n, 1};
    LoadImage(&r, (uint32_t *)clut_buf[row]);
  }
  if (clut_n) DrawSync(0);
  PutDispEnv(&other->disp_env);
  DrawOTagEnv(&fb->ot[OT_LEN - 1], &fb->draw_env);
  active ^= 1;
  next_packet = buffers[active].buffer;
  next_z = OT_LEN - 1;
  ClearOTagR(buffers[active].ot, OT_LEN);
}
