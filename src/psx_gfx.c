#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <psxgpu.h>
#include "art.h"
#include "gfx.h"
#include "psx_art.h"

#define PACKET_LEN 262144
#define OT_LEN 4096
#define CLUT_ROWS 4
#define CLUT_PER_ROW 64
#define CLUT_MAX (CLUT_ROWS * CLUT_PER_ROW)
#define CLUT_HASH 256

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
static int16_t clut_hash[CLUT_HASH];

#define CELL_W 12
#define CELL_H 12
#define CELL_PATS 47
#define CELL_COLS 21
#define CELL_ROWS 21
static const uint8_t cell_variants[5] = {4, 2, 2, 1, 1};

typedef struct { uint8_t page, u, v; } CellPos;
static CellPos cell_pos[5][4][CELL_PATS];

static const int8_t cell_parts[47][4] = {
  {0, 1, 2, 3},
  {8, 1, 11, 3},
  {0, 8, 2, 11},
  {8, 8, 11, 11},
  {9, 10, 2, 3},
  {4, 10, 11, 3},
  {9, 5, 2, 11},
  {4, 5, 11, 11},
  {0, 1, 9, 10},
  {8, 1, 6, 10},
  {0, 8, 9, 7},
  {8, 8, 6, 7},
  {9, 10, 9, 10},
  {4, 10, 6, 10},
  {9, 5, 9, 7},
  {4, 5, 6, 7},
  {-1, 10, 11, 3},
  {-1, 5, 11, 11},
  {-1, 10, 6, 10},
  {-1, 5, 6, 7},
  {9, -1, 2, 11},
  {4, -1, 11, 11},
  {9, -1, 9, 7},
  {4, -1, 6, 7},
  {-1, -1, 11, 11},
  {-1, -1, 6, 7},
  {8, 1, -1, 10},
  {8, 8, -1, 7},
  {4, 10, -1, 10},
  {4, 5, -1, 7},
  {-1, 10, -1, 10},
  {-1, 5, -1, 7},
  {4, -1, -1, 7},
  {-1, -1, -1, 7},
  {0, 8, 9, -1},
  {8, 8, 6, -1},
  {9, 5, 9, -1},
  {4, 5, 6, -1},
  {-1, 5, 6, -1},
  {9, -1, 9, -1},
  {4, -1, 6, -1},
  {-1, -1, 6, -1},
  {8, 8, -1, -1},
  {4, 5, -1, -1},
  {-1, 5, -1, -1},
  {4, -1, -1, -1},
  {-1, -1, -1, -1},
};

static const uint8_t wall_pattern[256] = {
  0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
  0, 1, 2, 3, 4, 16, 6, 17, 8, 9, 10, 11, 12, 18, 14, 19,
  0, 1, 2, 3, 4, 5, 20, 21, 8, 9, 10, 11, 12, 13, 22, 23,
  0, 1, 2, 3, 4, 16, 20, 24, 8, 9, 10, 11, 12, 18, 22, 25,
  0, 1, 2, 3, 4, 5, 6, 7, 8, 26, 10, 27, 12, 28, 14, 29,
  0, 1, 2, 3, 4, 16, 6, 17, 8, 26, 10, 27, 12, 30, 14, 31,
  0, 1, 2, 3, 4, 5, 20, 21, 8, 26, 10, 27, 12, 28, 22, 32,
  0, 1, 2, 3, 4, 16, 20, 24, 8, 26, 10, 27, 12, 30, 22, 33,
  0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 34, 35, 12, 13, 36, 37,
  0, 1, 2, 3, 4, 16, 6, 17, 8, 9, 34, 35, 12, 18, 36, 38,
  0, 1, 2, 3, 4, 5, 20, 21, 8, 9, 34, 35, 12, 13, 39, 40,
  0, 1, 2, 3, 4, 16, 20, 24, 8, 9, 34, 35, 12, 18, 39, 41,
  0, 1, 2, 3, 4, 5, 6, 7, 8, 26, 34, 42, 12, 28, 36, 43,
  0, 1, 2, 3, 4, 16, 6, 17, 8, 26, 34, 42, 12, 30, 36, 44,
  0, 1, 2, 3, 4, 5, 20, 21, 8, 26, 34, 42, 12, 28, 39, 45,
  0, 1, 2, 3, 4, 16, 20, 24, 8, 26, 34, 42, 12, 30, 39, 46,
};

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

static void build_scan_pages(void) {
  for (int rel = 0; rel < 2; rel++) {
    memset(page_buf, 0, sizeof page_buf);
    int w = rel == 0 ? 256 : 64;
    for (int y = 1; y < 240; y += 2)
      for (int x = 0; x < w; x++) put_texel(page_buf, x, y, 2u);
    RECT r = {320 + (8 + rel) * 64, 0, 64, 256};
    LoadImage(&r, (uint32_t *)page_buf);
    DrawSync(0);
  }
}

static void build_cell_pages(void) {
  int slot = 0;
  for (int set = 0; set < 5; set++)
    for (int v = 0; v < cell_variants[set]; v++)
      for (int p = 0; p < CELL_PATS; p++) {
        int rel = slot / (CELL_COLS * CELL_ROWS);
        int idx = slot % (CELL_COLS * CELL_ROWS);
        cell_pos[set][v][p].page = (uint8_t)(PSX_ART_PAGES + rel);
        cell_pos[set][v][p].u = (uint8_t)((idx % CELL_COLS) * CELL_W);
        cell_pos[set][v][p].v = (uint8_t)((idx / CELL_COLS) * CELL_H);
        slot++;
      }
  int pages = (slot + CELL_COLS * CELL_ROWS - 1) / (CELL_COLS * CELL_ROWS);
  for (int rel = 0; rel < pages; rel++) {
    memset(page_buf, 0, sizeof page_buf);
    for (int set = 0; set < 5; set++)
      for (int v = 0; v < cell_variants[set]; v++)
        for (int p = 0; p < CELL_PATS; p++) {
          const CellPos *cp = &cell_pos[set][v][p];
          if (cp->page != PSX_ART_PAGES + rel) continue;
          for (int q = 0; q < 4; q++) {
            int part = cell_parts[p][q];
            if (part < 0) continue;
            int first = tm_wall_part[set][part][0];
            int n = tm_wall_part[set][part][1];
            int sv = (v + q) & (n - 1);
            const tm_sprite *sp = &tm_sprites[first + sv];
            const uint8_t *cov = tm_cover + sp->at;
            const uint8_t *ink = tm_ink + sp->at;
            for (int j = 0; j < 6; j++)
              for (int i = 0; i < 6; i++) {
                int k = j * 6 + i;
                if (!(cov[k >> 3] & (128 >> (k & 7)))) continue;
                unsigned val = (ink[k >> 3] & (128 >> (k & 7))) ? 2u : 1u;
                put_texel(page_buf, cp->u + (q & 1) * 6 + i, cp->v + (q >> 1) * 6 + j, val);
              }
          }
        }
    RECT r = {320 + (PSX_ART_PAGES + rel) * 64, 0, 64, 256};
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
  memset(clut_hash, 0, sizeof clut_hash);
  upload_pages();
  build_cell_pages();
  build_scan_pages();
  PutDispEnv(&buffers[0].disp_env);
  SetDispMask(1);
}

void gfx_begin(void) {
  clut_n = 0;
  memset(clut_cols, 0, sizeof clut_cols);
  memset(clut_hash, 0, sizeof clut_hash);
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
  int ink = ink_only ? 1 : 0;
  unsigned h = (unsigned)(tint * 40503u) & (CLUT_HASH - 1);
  int free_slot = -1;
  for (int probe = 0; probe < CLUT_HASH; probe++) {
    int16_t v = clut_hash[h];
    if (!v) { free_slot = (int)h; break; }
    int i = v - 1;
    if (clut_keys[i] == tint && clut_ink[i] == (uint8_t)ink) return i;
    h = (h + 1u) & (CLUT_HASH - 1);
  }
  if (free_slot < 0 || clut_n >= CLUT_MAX) return -1;
  int slot = clut_n++;
  int row = slot / CLUT_PER_ROW;
  int col = slot % CLUT_PER_ROW;
  clut_keys[slot] = tint;
  clut_ink[slot] = (uint8_t)ink;
  clut_hash[free_slot] = (int16_t)(slot + 1);
  if (col + 1 > clut_cols[row]) clut_cols[row] = col + 1;
  uint16_t *c = &clut_buf[row][col * 16];
  unsigned r5 = (tint >> 11) & 31;
  unsigned g5 = ((tint >> 5) & 63) >> 1;
  unsigned b5 = tint & 31;
  for (int i = 0; i < 16; i++) c[i] = 0;
  c[1] = ink ? 0 : 0x8000;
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

static void draw_quad_plain(int page, int u, int v, int w, int h, int x, int y, uint16_t tint) {
  if (x >= 320 || y >= 240 || x + w <= 0 || y + h <= 0) return;
  int slot = clut_slot(tint, false);
  if (slot < 0) return;
  int z;
  POLY_FT4 *p = (POLY_FT4 *)alloc_prim(sizeof(POLY_FT4), &z);
  if (!p) return;
  setPolyFT4(p);
  setRGB0(p, 128, 128, 128);
  setXY4(p, x, y, x + w, y, x, y + h, x + w, y + h);
  setUV4(p, u, v, u + w, v, u, v + h, u + w, v + h);
  setTPage(p, 0, 0, 320 + page * 64, 0);
  setClut(p, (slot % CLUT_PER_ROW) * 16, 480 + slot / CLUT_PER_ROW);
  addPrim(&buffers[active].ot[z], p);
}

void gfx_scanlines(uint16_t tint) {
  draw_quad(8, 0, 0, 128, 240, 0, 0, 0, false, tint, 1, false);
  draw_quad(8, 0, 0, 128, 240, 128, 0, 0, false, tint, 1, false);
  draw_quad(9, 0, 0, 64, 240, 256, 0, 0, false, tint, 1, false);
}

void gfx_wall_cell(int set, int variant, int mask, int x, int y, uint16_t tint) {
  if (set < 0 || set >= 5) return;
  int vc = cell_variants[set];
  variant &= vc - 1;
  int p = wall_pattern[mask & 255];
  const CellPos *cp = &cell_pos[set][variant][p];
  draw_quad_plain(cp->page, cp->u, cp->v, CELL_W, CELL_H, x, y, tint);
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
