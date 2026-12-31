



#ifdef PLATFORM_PSX
float sinf(float x);
float cosf(float x);
#else
#include <math.h>
#endif
#include <stdio.h>
#include <string.h>
#include "draw.h"
#include "art.h"
#include "inner.h"
#include "np_text.h"
#ifdef PLATFORM_PSX
#include "gfx.h"
#endif

#ifdef PLATFORM_PSX
#define BAND 240
#else
#define BAND 16
#endif
#define BAR 22
#define KEYS 214
#define MIDY ((BAR + KEYS) / 2)
#define RGB(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
#define BLACK 0
#define WHITE 0xFFFF
#define YELLOW 0xFFA0
#define GREEN 0x07FA
#define GREY 0xBDD7
#define DIM RGB(70, 70, 70)
#define SHADE RGB(28, 28, 28)

#ifdef HOST
int tm_clipped;
const char *tm_clipped_text;
#endif

#ifndef PLATFORM_PSX
static uint16_t strip[320 * BAND];
#endif
static int band;
static bool ink_only;
static uint32_t now_ms;


static uint16_t mix(uint16_t a, uint16_t b, int n) {
  int r = ((a >> 11) * n + (b >> 11) * (256 - n)) >> 8;
  int g = (((a >> 5) & 63) * n + ((b >> 5) & 63) * (256 - n)) >> 8;
  int bl = ((a & 31) * n + (b & 31) * (256 - n)) >> 8;
  return (uint16_t)(r << 11 | g << 5 | bl);
}

static uint16_t pulse(uint16_t c0, uint16_t c1, uint32_t t, uint32_t period) {
  uint32_t k = t % (2 * period);
  if (k >= period) k = 2 * period - k;
  int f = (int)(k * 256 / period);
  f = f * f * (768 - 2 * f) >> 16;
  return mix(c1, c0, f);
}
static void fill(int x, int y, int w, int h, uint16_t c) {
#ifdef PLATFORM_PSX
  gfx_fill(x, y, w, h, c);
#else
  int x0 = x < 0 ? 0 : x, x1 = x + w > 320 ? 320 : x + w;
  int y0 = y < band ? band : y, y1 = y + h > band + BAND ? band + BAND : y + h;
  for (int j = y0; j < y1; j++)
    for (int i = x0; i < x1; i++) strip[(j - band) * 320 + i] = c;
#endif
}
static void frame(int x, int y, int w, int h, int t, uint16_t c) {
  fill(x, y, w, t, c), fill(x, y + h - t, w, t, c), fill(x, y, t, h, c), fill(x + w - t, y, t, h, c);
}
static void dots_line(int x, int y, int w, uint16_t c) {
  for (int i = 0; i < w; i += 2) fill(x + i, y, 1, 1, c);
}



static void spr_at(int id, int x, int y, int r, bool flip, uint16_t tint, int s) {
#ifdef PLATFORM_PSX
  gfx_sprite(id, x, y, r, flip, tint, s, ink_only);
#else
  if (id < 0 || id >= TM_SPRITES) return;
  const tm_sprite *sp = &tm_sprites[id];
  int w = sp->w, h = sp->h, bw = (r & 1 ? h : w) * s, bh = (r & 1 ? w : h) * s;
  if (y >= band + BAND || y + bh <= band || x >= 320 || x + bw <= 0) return;
  const uint8_t *cov = tm_cover + sp->at, *ink = tm_ink + sp->at;
  int ya = y < band ? band : y, yb = y + bh > band + BAND ? band + BAND : y + bh;
  int xa = x < 0 ? 0 : x, xb = x + bw > 320 ? 320 : x + bw;
  for (int yy = ya; yy < yb; yy++) {
    int j = (yy - y) / s;
    uint16_t *out = strip + (yy - band) * 320;
    for (int xx = xa; xx < xb; xx++) {
      int i = (xx - x) / s, u, v;
      switch (r & 3) {
        case 0: u = i, v = j; break;
        case 1: u = j, v = h - 1 - i; break;
        case 2: u = w - 1 - i, v = h - 1 - j; break;
        default: u = w - 1 - j, v = i; break;
      }
      if (flip) u = w - 1 - u;
      int k = v * w + u;
      if (!(cov[k >> 3] & (128 >> (k & 7)))) continue;
      if (ink[k >> 3] & (128 >> (k & 7))) out[xx] = tint;
      else if (!ink_only) out[xx] = BLACK;
    }
  }
#endif
}

static void spr(int id, int cx, int cy, int r, bool flip, uint16_t tint) {
  if (id < 0 || id >= TM_SPRITES) return;
  const tm_sprite *sp = &tm_sprites[id];
  int bw = r & 1 ? sp->h : sp->w, bh = r & 1 ? sp->w : sp->h;
  spr_at(id, cx - bw / 2, cy - bh / 2, r, flip, tint, 1);
}


static void backdrop(void) {
  fill(0, 0, 320, 240, RGB(5, 7, 14));
  int off = (int)((now_ms / 95) % 44);
  for (int row = 0; row < 8; row++) {
    int y = row * 34 - 4;
    int shift = (row & 1) ? 22 : 0;
    for (int col = -1; col < 9; col++) {
      int x = col * 44 + shift - off;
      if (x > 320) continue;
      uint16_t b = ((row + col) & 1) ? RGB(12, 16, 27) : RGB(9, 12, 21);
      fill(x + 2, y + 2, 40, 29, b);
      fill(x + 2, y + 2, 40, 1, RGB(20, 27, 43));
    }
  }
  int phase = (int)((now_ms / 16) % 720);
  bool left = phase >= 360;
  int bx = (left ? 360 - (phase - 360) : phase) - 22;
  int frame = (int)((now_ms / 75) % S_CHAR12_RUN_N);
  spr_at(S_CHAR12_RUN + frame, bx, 184, 0, left, RGB(64, 80, 118), 2);
}


#if NP_TEXT_EXTRA


static unsigned glyph_cp(uint32_t c, int *acc) {
  *acc = 0;
  if (c >= 128) {
    char base, second;
    *acc = np_latin(c, &base, &second);
    c = (unsigned char)base;
  }
  if (c >= 'a' && c <= 'z') c -= 32;
  return c < 32 || c > 127 ? '?' - 32 : c - 32;
}
static bool cjk(uint32_t c) { return c >= 0x2000 && np_xglyph(c); }
static int text_w(const char *s) {
  int w = 0, acc;
  while (*s) {
    uint32_t c = np_utf8(&s);
    w += cjk(c) ? np_xadvance(c, 1) : tm_glyphs[glyph_cp(c, &acc)].advance;
  }
  return w;
}
static void dot(int xx, int yy, uint16_t col) {
  if (yy >= band && yy < band + BAND && (unsigned)xx < 320) strip[(yy - band) * 320 + xx] = col;
}
static void xplot(int x, int y, void *ctx) { dot(x, y, *(const uint16_t *)ctx); }

static const uint8_t accent_rows[][2] = {{0, 0}, {0x0C, 0x30}, {0x30, 0x0C}, {0x18, 0x66}, {0x66, 0x66},
                                         {0x18, 0x30}, {0x32, 0x4C}, {0x18, 0x18}};
static int text(const char *s, int x, int y, uint16_t col) {
#ifdef HOST
  if (band == 0 && (x < 0 || x + text_w(s) > 320 || y - 2 < 0 || y + 11 > 240)) tm_clipped++, tm_clipped_text = s;
#endif
  while (*s) {
    uint32_t cp = np_utf8(&s);
    if (cjk(cp)) {
      x += np_xdraw(cp, x, y - 1, 1, xplot, &col);
      continue;
    }
    int acc;
    unsigned c = glyph_cp(cp, &acc);
    const tm_glyph *gl = &tm_glyphs[c];
    if (c) {
      int x0 = x + gl->x, y0 = y + gl->y;
      for (int j = 0; j < gl->h; j++) {
        int yy = y0 + j;
        if (yy < band || yy >= band + BAND) continue;
        for (int i = 0; i < gl->w; i++) {
          int k = j * gl->w + i, xx = x0 + i;
          if ((unsigned)xx < 320 && (tm_font_bits[gl->at + (k >> 3)] & (128 >> (k & 7)))) strip[(yy - band) * 320 + xx] = col;
        }
      }
      if (acc > 0 && acc < (int)(sizeof accent_rows / sizeof *accent_rows))
        for (int j = 0; j < 2; j++)
          for (int i = 0; i < 8; i++)
            if (accent_rows[acc][j] & (128 >> i)) dot(x + i, acc == NP_ACC_CEDIL ? y + 9 + j : y - 2 + j, col);
    }
    x += gl->advance;
  }
  return x;
}
#else
static unsigned glyph_of(char ch) {
  unsigned c = (unsigned char)ch;
  if (c >= 'a' && c <= 'z') c -= 32;
  return c < 32 || c > 127 ? '?' - 32 : c - 32;
}
static int text_w(const char *s) {
  int w = 0;
  for (; *s; s++) w += tm_glyphs[glyph_of(*s)].advance;
  return w;
}
static int text(const char *s, int x, int y, uint16_t col) {
#ifdef PLATFORM_PSX
  for (; *s; s++) {
    unsigned c = glyph_of(*s);
    if (c) gfx_glyph((int)c, x, y, col);
    x += tm_glyphs[c].advance;
  }
  return x;
#else
#ifdef HOST
  if (band == 0 && (x < 0 || x + text_w(s) > 320 || y < 0 || y + 10 > 240)) tm_clipped++, tm_clipped_text = s;
#endif
  for (; *s; s++) {
    unsigned c = glyph_of(*s);
    const tm_glyph *gl = &tm_glyphs[c];
    if (c) {
      int x0 = x + gl->x, y0 = y + gl->y;
      for (int j = 0; j < gl->h; j++) {
        int yy = y0 + j;
        if (yy < band || yy >= band + BAND) continue;
        for (int i = 0; i < gl->w; i++) {
          int k = j * gl->w + i, xx = x0 + i;
          if ((unsigned)xx < 320 && (tm_font_bits[gl->at + (k >> 3)] & (128 >> (k & 7)))) strip[(yy - band) * 320 + xx] = col;
        }
      }
    }
    x += gl->advance;
  }
  return x;
#endif
}
#endif
static void ctext(const char *s, int cx, int y, uint16_t col) { text(s, cx - text_w(s) / 2, y, col); }
static void rtext(const char *s, int rx, int y, uint16_t col) { text(s, rx - text_w(s), y, col); }
#if NP_TEXT_EXTRA

static bool cjk_start(uint32_t c) {
  static const uint16_t closing[] = {0x3001, 0x3002, 0x3009, 0x300B, 0x300D, 0x300F, 0xFF01, 0xFF09, 0xFF0C, 0xFF1A,
                                     0xFF1B, 0xFF1F};
  if (c < 0x2E80) return false;
  for (unsigned i = 0; i < sizeof closing / sizeof *closing; i++)
    if (c == closing[i]) return false;
  return true;
}

static int wrap(const char *s, int x, int y, int w, int step, uint16_t col, bool centred) {
  char line[160];
  while (*s) {
    int n = 0, last = -1;
    while (s[n] && s[n] != '\n') {
      const char *p = s + n;
      uint32_t c = np_utf8(&p);
      int m = (int)(p - s);
      if (m >= (int)sizeof line) break;
      memcpy(line, s, (size_t)m), line[m] = 0;
      if (text_w(line) > w) break;
      if (c == ' ') last = n;
      else if (n && cjk_start(c)) last = n;
      n = m;
    }
    int cut = n;
    if (s[n] && s[n] != '\n' && last > 0) cut = last;
    memcpy(line, s, (size_t)cut), line[cut] = 0;
    if (centred) ctext(line, x + w / 2, y, col);
    else text(line, x, y, col);
    s += cut;
    while (*s == ' ' || *s == '\n') {
      bool nl = *s == '\n';
      s++;
      if (nl) break;
    }
    y += step;
  }
  return y;
}
#else

static int wrap(const char *s, int x, int y, int w, int step, uint16_t col, bool centred) {
  char line[48];
  while (*s) {
    int n = 0, last = -1;
    while (s[n] && s[n] != '\n') {
      if (n >= 47) break;
      memcpy(line, s, (size_t)n + 1), line[n + 1] = 0;
      if (text_w(line) > w) break;
      if (s[n] == ' ') last = n;
      n++;
    }
    int cut = n;
    if (s[n] && s[n] != '\n' && last > 0) cut = last;
    memcpy(line, s, (size_t)cut), line[cut] = 0;
    if (centred) ctext(line, x + w / 2, y, col);
    else text(line, x, y, col);
    s += cut;
    while (*s == ' ' || *s == '\n') {
      bool nl = *s == '\n';
      s++;
      if (nl) break;
    }
    y += step;
  }
  return y;
}

#endif


static int cam_px, cam_py, shake_x, shake_y;
static uint16_t c_main, c_sub, c_wall, c_dot, c_enemy, c_spike, c_lava, c_wall_full;
static uint16_t wall_tints[8];
static uint8_t world_clip;
static int intro_gate_alpha = 77, intro_player_alpha, intro_player_dy, intro_player_glow, intro_bar_y;
#define CACHE_W 48
#define CACHE_H 48
static int cache_x0, cache_y0, cache_w, cache_h;
static uint16_t cache_tl[CACHE_H * CACHE_W];
static uint8_t cache_mask[CACHE_H * CACHE_W];
static int to_px(int32_t u) { return (u * 3) >> 10; }
static int sx_of(int32_t wx) { return 160 + to_px(wx) - cam_px + shake_x; }
static int sy_of(int32_t wy) { return MIDY - (to_px(wy) - cam_py) + shake_y; }

static int lane_of(int x) {
  x &= TM_W - 1;
  if (x < TM_LANE) return 0;
  if (x >= TM_LANE + TM_GAP && x < 2 * TM_LANE + TM_GAP) return 1;
  return -1;
}
static unsigned vary(int x, int y, int q) { return (unsigned)(x * 7349 + y * 1931 + q * 977) * 2654435761u >> 24; }
static bool hidden_rect(int x, int y, int w, int h) {
  if (!world_clip) return false;
  if (x >= 68 && y >= 4 && x + w <= 252 && y + h <= 46) return true;
  if (world_clip == 1) return x >= 46 && y >= 54 && x + w <= 274 && y + h <= 196;
  return x >= 72 && y >= 112 && x + w <= 248 && y + h <= 138;
}


static void wall_cell(int x, int y, int px, int py, int set, uint16_t c, bool alone, uint8_t m) {
#ifdef PLATFORM_PSX
  if (set < 5) {
    int sv = (int)(vary(x, y, 9) & 7);
    int v = (int)(vary(x, y, 37) & 3);
    gfx_wall_cell(set, v, alone ? 0 : (int)m, px, py, wall_tints[sv]);
    return;
  }
#endif
  for (int q = 0; q < 4; q++) {
    int hx = (q & 1) ? 1 : -1, vy = q < 2 ? 1 : -1;
    bool h = !alone && (m & (1u << ((q & 1) ? 1 : 0)));
    bool v = !alone && (m & (1u << (q < 2 ? 2 : 3)));
    bool d = !alone && (m & (1u << (4 + q)));
    int part;
    if (!h && !v) part = q;
    else if (h && v && !d) part = 4 + q;
    else if (!h && v) part = hx < 0 ? 9 : 10;
    else if (h && !v) part = vy > 0 ? 8 : 11;
    else continue;
    int qx = px + (q & 1) * 6, qy = py + (q >> 1) * 6;
    uint16_t qc = c;
    if (set < 5) {
      int first = tm_wall_part[set][part][0], n = tm_wall_part[set][part][1];
      int sv = (int)(vary(x, y, q * 13 + 9) & 7);
      qc = wall_tints[sv];
      spr_at(first + (int)(vary(x, y, q) & (unsigned)(n - 1)), qx, qy, 0, false, qc, 1);
    } else {
      spr_at(S_SECRET + part, qx, qy, 0, false, c, 1);
    }
  }
}


#ifndef PLATFORM_PSX
static void wall_detail(int x, int y, int px, int py, bool inner, uint16_t c, uint8_t m) {
  unsigned v = vary(x, y, 17);
  uint16_t hi = mix(WHITE, c, 58);
  uint16_t lo = mix(BLACK, c, 84);
  uint16_t deep = mix(BLACK, c, 135);
  if (!(m & 4)) fill(px + 2, py, 8, 1, hi);
  if (!(m & 1)) fill(px, py + 2, 1, 8, hi);
  if (!(m & 8)) fill(px + 2, py + 11, 8, 1, lo);
  if (!(m & 2)) fill(px + 11, py + 2, 1, 8, lo);
  if ((v & 3) == 0) {
    int ox = 2 + (int)((v >> 2) % 6), oy = 2 + (int)((v >> 5) % 5);
    fill(px + ox, py + oy, 2, 1, lo);
    fill(px + ox + 1, py + oy + 1, 1, 2, lo);
  } else if ((v & 7) == 3) {
    int ox = 3 + (int)((v >> 3) % 5), oy = 2 + (int)((v >> 6) % 6);
    fill(px + ox, py + oy, 1, 3, deep);
    fill(px + ox + 1, py + oy + 1, 2, 1, deep);
  }
  if (!inner && (v & 15) == 7) {
    int ox = 2 + (int)((v >> 4) % 6);
    fill(px + ox, py, 3, 1, RGB(34, 120, 82));
    fill(px + ox + 1, py + 1, 2, 1, RGB(24, 86, 60));
  }
  if (inner && (v & 15) == 9) {
    int ox = 2 + (int)((v >> 4) % 7);
    fill(px + ox, py + 1, 2, 2, RGB(126, 78, 45));
  }
}

#endif

static void spike_cell(int x, int y, int px, int py, int first, uint16_t c, uint8_t m) {
  (void)x; (void)y;
  for (int q = 0; q < 4; q++) {
    int hx = (q & 1) ? 1 : -1, vy = q < 2 ? 1 : -1;
    bool h = m & (1u << ((q & 1) ? 1 : 0)), v = m & (1u << (q < 2 ? 2 : 3));
    int part;
    if (!h && !v) part = q;
    else if (!h) part = hx < 0 ? 5 : 6;
    else if (!v) part = vy > 0 ? 4 : 7;
    else continue;
    spr_at(first + part, px + (q & 1) * 6, py + (q >> 1) * 6, 0, false, c, 1);
  }
}


static int dir_turn(int dx, int dy) { return dy > 0 ? 0 : dx > 0 ? 1 : dy < 0 ? 2 : 3; }
static int dir_turn_r(int dx, int dy) { return dx > 0 ? 0 : dy < 0 ? 1 : dx < 0 ? 2 : 3; }

static void cell(const tm_game *g, int x, int y, int idx) {
  uint16_t tl = cache_tl[idx];
  uint8_t t = (uint8_t)tl;
  if (t == T_EMPTY && !(g->mode == MODE_ARCADE && lane_of(x) < 0)) return;
  uint8_t m = cache_mask[idx];
  if ((t == T_EMPTY || t == T_WALL || t == T_INNER) && m == 0xFF) return;
  int px = 160 + x * 12 - cam_px + shake_x - 6;
  int py = MIDY - (y * 12 - cam_py) + shake_y - 6;
  if (hidden_rect(px, py, 12, 12)) return;
  int cx = px + 6, cy = py + 6;
  if (py >= band + BAND || py + 12 <= band) {
    if (t != T_TEETH_R && t != T_TEETH_L && t != T_FISH) return;
  }
  uint32_t tick = g->tick;
  int set = (tl >> 8) & 7;
  if (set > 5) set = 0;
  switch (t) {
    case T_EMPTY:
    case T_WALL:
    case T_INNER:
      if ((t == T_EMPTY || (tl & 0x800)) && m != 0xFF) {
        wall_cell(x, y, px, py, set, c_wall, false, m);
        if (t != T_EMPTY) {
#ifndef PLATFORM_PSX
          wall_detail(x, y, px, py, t == T_INNER, c_wall, m);
#endif
        }
      }
      break;
    case T_BONUS_WALL: wall_cell(x, y, px, py, 5, c_wall, false, m); break;
    case T_BRICK: wall_cell(x, y, px, py, set, c_wall, true, m); break;
    case T_SPIKES: spike_cell(x, y, px, py, S_SPIKES, c_spike, m); break;
    case T_MSPIKES: spike_cell(x, y, px, py, S_MSPIKES, c_wall, m); break;
    case T_DOT: spr(S_DOT, cx, cy, 0, false, c_dot); break;
    case T_COIN: spr(S_COIN + (int)(tick / 6 % 4), cx, cy, 0, false, c_dot); break;
    case T_STAR: spr(S_STAR + (int)(tick / 6 % 4), cx, cy, 0, false, YELLOW); break;
    case T_EXIT: spr(S_EXIT + (int)(tick / 6 % 3), cx, cy, 0, false, YELLOW); break;
    case T_ICE: spr(S_ICE, cx, cy, 0, false, YELLOW); break;
    case T_DOOR: spr(S_DOOR, cx, cy, 0, false, YELLOW); break;
    case T_ADDICT: spr(S_ADDICT + (int)(tick / 6 % 4), cx, cy, 0, false, YELLOW); break;
    case T_FREEZE: spr(S_FREEZE + (int)(tick / 6 % 4), cx, cy, 0, false, YELLOW); break;
    case T_MAGNET: spr(S_MAGNET + (int)(tick / 6 % 4), cx, cy, 0, false, YELLOW); break;
    case T_BOOST: spr(S_BOOST + (int)(tick / 6 % 4), cx, cy, 0, false, YELLOW); break;
    case T_ROTOR_CW:
    case T_ROTOR_CCW: spr(S_ROTOR, cx, cy, 0, t == T_ROTOR_CCW, c_wall); break;
    case T_FISH:
      if (g->fish_frame > 0) spr(S_FISH_ATTACK + (g->fish_frame > 4 ? 4 : g->fish_frame), cx, cy, 0, false, c_wall);
      else spr(S_FISH + (int)(tick / 6 % 4), cx, cy, 0, false, c_wall);
      break;
    case T_TEETH_R:
    case T_TEETH_L: spr(S_TEETH + (int)(tick / 6 % 6), cx + (t == T_TEETH_R ? 6 : -6), cy, 0, t == T_TEETH_L, c_enemy); break;
    case T_TIMER_WALL: {
      int f = 0;
      for (int i = 0; i < TM_TIMER_WALLS; i++)
        if (g->tw[i].left > 0 && g->tw[i].x == x && g->tw[i].y == y) f = g->tw[i].left > 110 ? 10 - (g->tw[i].left - 110) : 10;
      spr(S_TIMERWALL + (f < 0 ? 0 : f > 10 ? 10 : f), cx, cy, 0, false, c_wall);
      break;
    }
    case T_CLOSE:
      dots_line(px, py, 12, c_wall), dots_line(px, py + 11, 12, c_wall);
      for (int j = 0; j < 12; j += 2) fill(px, py + j, 1, 1, c_wall), fill(px + 11, py + j, 1, 1, c_wall);
      break;
    default:
      if (tm_is_portal(t)) spr(S_PORTAL + (int)(tick / 4 % 11), cx, cy, t >= 61 ? 1 : 0, false, c_wall);
      else if (tm_is_tramplin(t)) spr(S_TRAMPLIN, cx, cy, t == T_TRAMP_UR ? 0 : t == T_TRAMP_DR ? 1 : t == T_TRAMP_DL ? 2 : 3, false, c_wall);
      else if (tm_is_cannon(t)) {
        int dx = t == T_CANNON_R ? 1 : t == T_CANNON_L ? -1 : 0, dy = t == T_CANNON_U ? 1 : t == T_CANNON_D ? -1 : 0;
        spr(S_CANNON + (g->cannon_flash > 0 && g->pw_time[PW_FREEZE] <= 0), cx, cy, dir_turn_r(dx, dy), false, c_enemy);
      }
      break;
  }
}


static int mask_set(int m) { return m < 16 ? m : 8 + (m & 7); }
static uint16_t mask_tint(int m) {
  static const uint16_t extra[8] = {RGB(255, 100, 100), RGB(255, 170, 70), RGB(255, 230, 90), RGB(120, 240, 120),
                                    RGB(110, 220, 255), RGB(140, 150, 255), RGB(220, 130, 255), RGB(255, 140, 220)};
  return m < 16 ? YELLOW : extra[m - 16];
}


static void player(const tm_game *g) {
  if (!g->alive || g->ev_won) return;
  int cx = sx_of(g->x), cy = sy_of(g->y);
  if (cy - 16 >= band + BAND || cy + 16 <= band) return;
  int m = g->p.mask, base = S_CHAR0_ARRIVE + mask_set(m) * (S_CHAR1_ARRIVE - S_CHAR0_ARRIVE);
  bool moving = !tm_standing(g);
  if (moving && g->trail > 0 && !g->running) {

    int len = to_px(g->trail) > 36 ? 36 : to_px(g->trail);
    if (g->dx) fill(g->dx > 0 ? cx - len : cx, cy - 4, len, 8, YELLOW);
    else fill(cx - 4, g->dy > 0 ? cy : cy - len, 8, len, YELLOW);
  }
  int id, r;
  uint16_t tint = g->blink & 4 ? DIM : mask_tint(m);
  if (g->pstate == ST_ARRIVE && g->tick < TM_INTRO_STEPS) {
    if (intro_player_alpha <= 0) return;
    cy += intro_player_dy;
    tint = mix(BLACK, mask_tint(m), intro_player_alpha);
    tint = mix(WHITE, tint, intro_player_glow);
  }
  if (g->pstate == ST_ARRIVE) id = base + (g->anim < 8 ? g->anim : 7), r = 0;
  else if (g->pstate == ST_RUN) id = base + 8 + 6 + 5 + g->anim % 10, r = 0;
  else if (g->pstate == ST_LONG) id = base + 8 + 6 + g->anim % 5, r = moving ? dir_turn(g->dx, g->dy) : 0;
  else if (moving) id = S_FLIGHT + g->anim % 3, r = dir_turn(g->dx, g->dy);
  else id = base + 8 + g->anim % 6, r = (4 - g->face) & 3;
  spr(id, cx, cy, r, false, tint);
  if (g->pw_time[PW_SHIELD] > 0 && (g->pw_time[PW_SHIELD] > 120 || g->tick & 8)) spr(S_SHIELD_FX + (int)(g->tick / 6 % 2), cx, cy, 0, false, YELLOW);
}

static void actors(const tm_game *g, bool monkeys) {
  for (int i = 0; i < TM_ACTORS; i++) {
    const tm_actor *a = &g->a[i];
    if (!a->type || (a->type == A_MONKEY) != monkeys) continue;
    int cx = sx_of(a->x), cy = sy_of(a->y);
    uint16_t c = a->frozen ? GREY : c_enemy;
    switch (a->type) {
      case A_BAT: spr(S_BAT + a->frame % 5, cx, cy, 0, a->dx < 0, c); break;
      case A_BULLET: if (a->timer) spr(S_BULLET, cx, cy, dir_turn_r(a->dx, a->dy), false, c_enemy); break;
      case A_ROCK: spr(S_ROCK, cx, cy, 0, false, c_enemy); break;
      case A_SPIKESM: if (!a->state) spr(S_SPIKESM + (a->frame > 2 ? 2 : a->frame), cx, cy, dir_turn_r(a->dx, a->dy), false, c); break;
      case A_PULL: spr(a->aux == T_COIN ? S_COIN : S_DOT, cx, cy, 0, false, c_dot); break;
      case A_MONKEY: {
        spr((a->state == 4 || a->state == 2 ? S_MONKEY_EMPTY : S_MONKEY) + a->frame % 8, cx, cy, 0, false, c_enemy);
        break;
      }
      default: break;
    }
  }
}

static void things(const tm_game *g) {
  for (int p = 0; p < TM_PLATFORMS; p++) {
    const tm_platform *pl = &g->plat[p];
    if (!pl->active) continue;
    for (int i = 0; i < pl->count; i++)
      spr(S_PLATFORM + pl->frame % 3, sx_of(pl->x + pl->bx[i] * TT), sy_of(pl->y + pl->by[i] * TT), 0, false, c_wall);
  }

  static const int16_t turn_sin[8] = {0, 57, 111, 160, 200, 231, 250, 256};
  for (int r = 0; r < TM_ROTORS; r++) {
    const tm_rotor *ro = &g->rotor[r];
    if (!ro->active || !ro->turning) continue;
    int k = ro->timer > 7 ? 7 : ro->timer, s = turn_sin[k], c = turn_sin[7 - k];
    int sgn = ro->ccw ? -1 : 1, rcx = sx_of(ro->x * TT), rcy = sy_of(ro->y * TT);
    for (int i = 0; i < ro->count; i++) {
      int ox = ro->px[i] * 12, oy = -ro->py[i] * 12;
      int nx = (ox * c - sgn * oy * s) / 256, ny = (oy * c + sgn * ox * s) / 256;
      if (tm_wallish(ro->tile[i])) fill(rcx + nx - 5, rcy + ny - 5, 10, 10, ro->tile[i] == T_SPIKES ? c_spike : c_wall);
      else frame(rcx + nx - 5, rcy + ny - 5, 10, 10, 1, c_wall);
    }
  }
  for (int s = 0; s < TM_SNAKES; s++) {
    const tm_snake *sn = &g->snake[s];
    if (!sn->active || sn->delay < 0) continue;
    const tm_snake_line *l = &sn->l[sn->line];
    uint16_t c = sn->frozen ? GREY : c_enemy;
    int wx = sx_of(l->x * TT + l->dx * HALF), wy = sy_of(l->y * TT + l->dy * HALF);
    if (sn->delay > 0) {
      spr((l->dy ? S_SNAKE_OUT_UP : S_SNAKE_OUT) + (int)((60 - sn->delay) / 10 % 6), wx, wy, l->dy < 0 ? 2 : 0, l->dx < 0, c);
      uint16_t dlo = mix(BLACK, c, 70), dhi = mix(YELLOW, c, 140);
      for (int i = 0; i < l->n; i++) {
        if (!l->open[i]) continue;
        int ph = (int)((g->tick / 5 + i * 2) % 12);
        int br = ph < 6 ? 70 + ph * 30 : 250 - (ph - 6) * 30;
        int x = sx_of((l->x + l->dx * (i + 1)) * TT), y = sy_of((l->y + l->dy * (i + 1)) * TT);
        fill(x - 2, y - 2, 4, 4, mix(dhi, dlo, br));
      }
      continue;
    }
    int fx = l->dx, fy = -l->dy, px = -fy, py = fx;
    int32_t hq = sn->q < HALF ? HALF : sn->q;
    int hx = sx_of(l->x * TT + l->dx * hq), hy = sy_of(l->y * TT + l->dy * hq);
    uint16_t lo = mix(BLACK, c, 165), hi = mix(WHITE, c, 110);
    bool head_on = hq <= l->n * TT + HALF;
    for (int pass = 0; pass < 2; pass++) {
      int pad = pass ? 0 : 1;
      uint16_t bc = pass ? c : lo;
      for (int i = 0; i < l->n; i++) {
        if (!l->open[i]) continue;
        int32_t d = (i + 1) * TT;
        if (sn->q < d || sn->q - 23 * TT > d) continue;
        int x = sx_of((l->x + l->dx * (i + 1)) * TT), y = sy_of((l->y + l->dy * (i + 1)) * TT);
        if (l->dy) fill(x - 4 - pad, y - 8 - pad, 8 + 2 * pad, 16 + 2 * pad, bc);
        else fill(x - 8 - pad, y - 4 - pad, 16 + 2 * pad, 8 + 2 * pad, bc);
      }
    }
    for (int i = 0; i < l->n; i++) {
      if (!l->open[i]) continue;
      int32_t d = (i + 1) * TT;
      if (sn->q < d || sn->q - 23 * TT > d) continue;
      int x = sx_of((l->x + l->dx * (i + 1)) * TT), y = sy_of((l->y + l->dy * (i + 1)) * TT);
      if (l->dy) fill(x - 1, y - 6, 2, 12, hi);
      else fill(x - 6, y - 1, 12, 2, hi);
      if (!((i + (int)(g->tick / 8)) & 1)) fill(x - 1, y - 1, 2, 2, mix(WHITE, c, 150));
    }
    if (head_on) {
      if (!sn->frozen && ((g->tick / 6) & 1)) {
        int mx = hx + fx * 5, my = hy + fy * 5, tx = hx + fx * 7, ty = hy + fy * 7;
        uint16_t tongue = RGB(255, 90, 90);
        fill(mx - 1, my - 1, 2, 2, tongue);
        fill(tx, ty, 1, 1, tongue);
        fill(tx + px, ty + py, 1, 1, tongue);
        fill(tx - px, ty - py, 1, 1, tongue);
      }
      fill(hx - 5, hy - 5, 10, 10, lo);
      fill(hx - 4, hy - 4, 8, 8, c);
      for (int side = -1; side <= 1; side += 2) {
        int ex = hx + fx * 2 + px * side * 2, ey = hy + fy * 2 + py * side * 2;
        fill(ex - 1, ey - 1, 2, 2, sn->frozen ? DIM : WHITE);
        if (!sn->frozen) fill(ex - 1 + fx, ey - 1 + fy, 1, 1, BLACK);
      }
    }
  }
  for (int b = 0; b < TM_BALLS; b++) {
    const tm_ball *bl = &g->ball[b];
    if (bl->active) spr(S_LIGHTBALL + (int)(g->tick / 4 % 4), sx_of(bl->x), sy_of(bl->y), 0, false, bl->awake ? c_enemy : DIM);
  }
}

static void effects(const tm_game *g) {
  for (int i = 0; i < TM_FX; i++) {
    const tm_actor *f = &g->fx[i];
    if (!f->type) continue;
    int cx = sx_of(f->x), cy = sy_of(f->y), t = f->timer;
    switch (f->type) {
      case FX_LANDING:
        if (t < 18) spr(S_LANDING + t / 3, cx + f->dx * 6, cy - f->dy * 6, dir_turn(-f->dx, -f->dy), false, YELLOW);
        break;
      case FX_DOT: if (t < 12) spr(S_DOT_FX + t / 4, cx, cy, 0, false, c_dot); break;
      case FX_COIN: if (t < 16) spr(S_COIN_FX + t / 4, cx, cy, 0, false, YELLOW); break;
      case FX_POWER: if (t < 20) spr(S_POWER_FX + t / 4, cx, cy, 0, false, YELLOW); break;
      case FX_ICE: if (t < 16) spr(S_ICE_FX + t / 4, cx, cy, 0, false, YELLOW); break;
      case FX_PORTAL: if (t < 21) spr(S_PORTAL_FX + t / 3, cx, cy, 0, false, c_wall); break;
      case FX_BANG: if (t < 12) spr(S_BANG + t / 3, cx, cy, 0, false, c_enemy); break;
      case FX_DEATH: if (t < 40) spr(S_DEATH + t / 4, cx, cy, 0, false, YELLOW); break;
      case FX_JUMP: if (t < 6) spr(S_JUMP_FX + t / 3, cx - f->dx * 8, cy + f->dy * 8, dir_turn(f->dx, f->dy), false, YELLOW); break;
      case FX_BRICK: if (t < 8) frame(cx - 6, cy - 6, 12, 12, 1, WHITE); break;
      default: break;
    }
  }
}

static void lava(const tm_game *g) {
  if (!g->lava_max) return;
  int top = sy_of(tm_lava_shown(g));
  if (top >= band + BAND) return;
  int y0 = top < band ? band : top;
  fill(0, y0, 320, band + BAND - y0, c_lava);
  if (top >= band) {

    for (int x = 0; x < 320; x++) {
      int w = (x + (int)(g->tick / 2)) % 12;
      if (w < 4) fill(x, top - 1, 1, 1, c_lava);
    }
    fill(0, top + 2, 320, 1, mix(WHITE, c_lava, 80));
  }
}

static void gate_fx(const tm_game *g, int gx, int gy) {
  if (g->tick >= TM_INTRO_STEPS) return;
  static const int8_t cs[16] = {100, 92, 71, 38, 0, -38, -71, -92, -100, -92, -71, -38, 0, 38, 71, 92};
  static const int8_t sn[16] = {0, 38, 71, 92, 100, 92, 71, 38, 0, -38, -71, -92, -100, -92, -71, -38};
  int t = (int)g->tick;
  if (t < 8) return;
  int charge = t >= TM_INTRO_GATE_START ? 256 : (t - 8) * 256 / (TM_INTRO_GATE_START - 8);
  uint16_t base = pulse(mix(c_wall_full, WHITE, 90), WHITE, (uint32_t)t, 12);
  for (int ring = 0; ring < 2; ring++) {
    int rx = ring ? 36 : 28, ry = ring ? 22 : 17;
    int bright = charge * (ring ? 140 : 200) / 256;
    int sh = (t * (ring ? 5 : 7) + ring * 24) & 31;
    bright += (ring ? 40 : 60) * sh / 31;
    if (bright > 256) bright = 256;
    uint16_t c = mix(base, BLACK, bright);
    for (int i = 0; i < 16; i++) {
      int x = gx + cs[i] * rx / 100, y = gy + sn[i] * ry / 100;
      fill(x - 1, y - 1, 2, 2, c);
      if (!ring) fill(x, y, 1, 1, mix(c, WHITE, 160));
    }
  }
  int sparks = (t - 8) / 4;
  if (sparks > 16) sparks = 16;
  for (int i = 0; i < sparks; i++) {
    int age = (t - 8 - i * 4) % 44;
    int sx = gx - 30 + ((i * 37 + (age >> 1)) % 61);
    int sy = gy + 16 - age * 22 / 44;
    int b = 230 - age * 4;
    if (b < 30) b = 30;
    uint16_t c = mix(i & 1 ? base : pulse(c_wall_full, YELLOW, (uint32_t)t, 20), BLACK, b);
    fill(sx, sy, 2, 2, c);
  }
  if (t >= TM_INTRO_GATE_END && t < TM_INTRO_GATE_END + 18) {
    int age = t - TM_INTRO_GATE_END;
    int rr = 30 + age * 2;
    int b = 256 - age * 14;
    if (b < 0) b = 0;
    uint16_t c = mix(WHITE, c_wall_full, 128);
    c = mix(c, BLACK, b);
    for (int i = 0; i < 16; i++) {
      int x = gx + cs[i] * rr / 100, y = gy + sn[i] * (rr * 2 / 3) / 100;
      fill(x - 1, y - 1, 2, 2, c);
    }
  }
}

static void world(const tm_game *g) {
  int x0 = (cam_px - 172) / 12 - 1, x1 = (cam_px + 172) / 12 + 1;
  int ytop = (cam_py + MIDY - band + 20) / 12 + 1, ybot = (cam_py + MIDY - band - BAND - 20) / 12 - 1;
  cache_x0 = x0 - 1;
  cache_y0 = ybot - 1;
  cache_w = x1 - x0 + 3;
  cache_h = ytop - ybot + 3;
  bool arcade = g->mode == MODE_ARCADE;
  int sw = g->w, sh = g->h, ring_top = g->ring_top;
  int lane_base0 = g->lane_base[0], lane_base1 = g->lane_base[1];
  const uint8_t *tiles = g->tile, *looks = g->look;
  int cw = cache_w, ch = cache_h;
  int cols_x[CACHE_W];
  uint8_t cols_lane[CACHE_W];
  int cols_base[CACHE_W];
  for (int k = 0; k < cw; k++) {
    int x = cache_x0 + k;
    cols_x[k] = x & (TM_W - 1);
    if (arcade) {
      int l = lane_of(x);
      cols_lane[k] = (uint8_t)(l + 1);
      cols_base[k] = l == 0 ? lane_base0 : l == 1 ? lane_base1 : 0;
    }
  }
  uint8_t wall_rows[3][CACHE_W];
  int slot = 0;
  for (int yy = 0; yy < ch; yy++) {
    int y = cache_y0 + yy;
    int row = yy * cw;
    uint16_t *pt = cache_tl + row;
    uint8_t *rw = wall_rows[slot];
    if (arcade) {
      int low = ring_top - TM_H;
      if (y >= ring_top) {
        for (int k = 0; k < cw; k++) {
          uint16_t wl = (uint16_t)(cols_lane[k] == 0);
          rw[k] = (uint8_t)wl;
          pt[k] = (uint16_t)(T_EMPTY | (wl << 11));
        }
      } else if (y < low) {
        for (int k = 0; k < cw; k++) {
          rw[k] = 1;
          pt[k] = (uint16_t)(T_WALL | 0x800);
        }
      } else {
        int rowbase = (y & (TM_H - 1)) * TM_W;
        for (int k = 0; k < cw; k++) {
          int j = rowbase + cols_x[k];
          uint8_t t = tiles[j], lk = looks[j];
          int l = (int)cols_lane[k] - 1;
          if (l >= 0 && y < cols_base[k]) t = T_WALL;
          uint8_t wl;
          if (l < 0) wl = (uint8_t)(t != T_EMPTY || !(lk & 128));
          else wl = (uint8_t)(t == T_WALL || t == T_INNER || t == T_SPIKES || t == T_MSPIKES || t == T_BONUS_WALL);
          rw[k] = wl;
          pt[k] = (uint16_t)(t | ((lk & 7) << 8) | ((uint16_t)wl << 11));
        }
      }
    } else if (y < 0 || y >= sh) {
      for (int k = 0; k < cw; k++) {
        rw[k] = 1;
        pt[k] = (uint16_t)(T_WALL | 0x800);
      }
    } else {
      int rowbase = y * sw;
      for (int k = 0; k < cw; k++) {
        int x = cache_x0 + k;
        uint8_t t, lk;
        if ((unsigned)x < (unsigned)sw) t = tiles[rowbase + x], lk = looks[rowbase + x];
        else t = T_WALL, lk = 0;
        uint8_t wl = (uint8_t)(t == T_WALL || t == T_INNER || t == T_SPIKES || t == T_MSPIKES || t == T_BONUS_WALL);
        rw[k] = wl;
        pt[k] = (uint16_t)(t | ((lk & 7) << 8) | ((uint16_t)wl << 11));
      }
    }
    if (yy >= 2) {
      int ps = slot + 1, ms = slot + 2;
      if (ps >= 3) ps -= 3;
      if (ms >= 3) ms -= 3;
      const uint8_t *prow = wall_rows[ps], *mine = wall_rows[ms], *nrow = rw;
      uint8_t *pm = cache_mask + (yy - 1) * cw;
      for (int k = 1; k < cw - 1; k++) {
        pm[k] = (uint8_t)(mine[k - 1] | (mine[k + 1] << 1) | (nrow[k] << 2) | (prow[k] << 3) |
                          (nrow[k - 1] << 4) | (nrow[k + 1] << 5) | (prow[k - 1] << 6) | (prow[k + 1] << 7));
      }
    }
    if (++slot == 3) slot = 0;
  }
  for (int y = ybot; y <= ytop; y++) {
    int row = (y - cache_y0) * cw + (x0 - cache_x0);
    for (int x = x0; x <= x1; x++, row++) cell(g, x, y, row);
  }
  things(g);
  actors(g, false);
  actors(g, true);
  player(g);
  {
    int gx = sx_of(g->start_x), gy = sy_of(g->start_y - 2 * TT);
    if (g->tick < TM_INTRO_STEPS) {
      int t = (int)g->tick;
      if (t > 28 && t < TM_INTRO_GATE_START) {
        gx += (t / 2) & 1 ? 1 : -1;
        if (t > 52) gy += (t / 3) & 1 ? 1 : -1;
      }
      gate_fx(g, gx, gy);
    }
    uint16_t gt = mix(c_wall_full, BLACK, intro_gate_alpha);
    if (g->tick < TM_INTRO_STEPS) {
      int tf = S_TORCH + (int)(g->tick / 6 % S_TORCH_N);
      uint16_t tc = pulse(YELLOW, WHITE, g->tick, 9);
      spr(tf, gx - 34, gy + 3, 0, false, tc);
      spr(tf, gx + 34, gy + 3, 0, false, tc);
    }
    spr(S_GATES + g->gate_frame, gx, gy, 0, false, gt);
  }
  effects(g);
  lava(g);
}

static void num(char *b, size_t n, const char *fmt, unsigned v) { snprintf(b, n, fmt, v); }
static void num2(char *b, size_t n, const char *fmt, unsigned a, unsigned c) { snprintf(b, n, fmt, a, c); }

static void bar(const tm_game *g, int oy) {
  if (oy <= -BAR) return;
  fill(0, oy, 320, BAR, BLACK);
  fill(0, oy + BAR - 1, 320, 1, SHADE);
  char b[32];
  if (g->mode == MODE_ARCADE) {
    spr(S_DOT, 8, oy + 14, 0, false, YELLOW);
    num(b, sizeof b, "%u", g->score);
    text(b, 16, oy + 10, YELLOW);
  } else {
    if (g->stage >= TM_CUSTOM_BASE) num(b, sizeof b, T("CUSTOM %u"), (unsigned)(g->stage - TM_CUSTOM_BASE) + 1);
    else num(b, sizeof b, T("STAGE %u"), (unsigned)g->stage + 1);
    text(b, 4, oy + 10, YELLOW);
    for (int i = 0; i < g->stars_all; i++) spr(S_STAR_SMALL, 112 + i * 12, oy + 14, 0, false, i < g->stars ? YELLOW : DIM);
  }

  static const int icon[PW_COUNT] = {S_SHIELD_ICON, S_ADDICT, S_FREEZE, S_MAGNET, S_BOOST};
  int x = g->mode == MODE_ARCADE ? 150 : 160;
  for (int i = 0; i < PW_COUNT; i++) {
    if (g->pw_time[i] <= 0) continue;
    spr(icon[i], x, oy + 14, 0, false, YELLOW);
    int w = (int)(g->pw_time[i] * 10 / (g->pw_full[i] ? g->pw_full[i] : 1));
    fill(x - 5, oy + 20, w, 1, YELLOW);
    x += 16;
  }
  num(b, sizeof b, "%u", g->p.coins);
  int w = text_w(b);
  rtext(b, 316, oy + 10, YELLOW);
  spr(S_COIN_ICON, 316 - w - 8, oy + 14, 0, false, YELLOW);
}

static void keyline(const char *s) {
  fill(0, KEYS, 320, 240 - KEYS, BLACK);
  fill(0, KEYS, 320, 1, SHADE);
  ctext(s, 160, KEYS + 3, WHITE);
}


static void panel(int x, int y, int w, int h) {
  fill(x, y, w, h, BLACK);
  frame(x, y, w, h, 2, YELLOW);
}

static void row(int x, int y, int w, bool on, const char *left, const char *right) {
  if (on) {
    fill(x, y, w, 14, YELLOW);
    for (int k = 0; k < 4; k++) fill(x + 4 + k, y + 3 + k, 1, 8 - 2 * k, BLACK);
  }
  uint16_t c = on ? BLACK : WHITE;
  text(left, x + 14, y + 2, c);
  if (right) rtext(right, x + w - 6, y + 2, on ? BLACK : YELLOW);
}

static void compact_row(int x, int y, int w, bool on, const char *left, const char *right) {
  if (on) {
    fill(x, y, w, 11, YELLOW);
    for (int k = 0; k < 4; k++) fill(x + 4 + k, y + 2 + k, 1, 7 - 2 * k, BLACK);
  }
  uint16_t c = on ? BLACK : WHITE;
  text(left, x + 14, y + 1, c);
  if (right) rtext(right, x + w - 6, y + 1, on ? BLACK : YELLOW);
}

static void tomb_shell(void) {
  uint32_t t = now_ms;
#ifdef PLATFORM_PSX
  gfx_scanlines(RGB(10, 4, 22));
#endif
#ifndef PLATFORM_PSX
  for (int y = 1; y < 240; y += 2) fill(0, y, 320, 1, RGB(10, 4, 22));
#endif
  uint16_t col0 = pulse(RGB(210, 110, 255), RGB(90, 24, 160), t, 700);
  uint16_t col1 = pulse(RGB(88, 22, 160), RGB(26, 8, 58), t, 700);
  static const uint8_t seg[16] = {5, 2, 4, 3, 6, 2, 5, 3, 4, 2, 6, 3, 5, 2, 4, 3};
  for (int y = 0; y < 240; y += 8) {
    int k = (y / 8 + (int)(t / 130)) & 15;
    int h = seg[k];
    uint16_t c = (k & 4) ? col1 : col0;
    fill(9, y + 1, 5, h, c);
    fill(306, y + 1, 5, h, c);
    fill(17 + (k & 1) * 3, y + 4, 2, 2, col1);
    fill(301 - (k & 1) * 3, y + 4, 2, 2, col1);
  }
  for (int x = 24; x < 300; x += 10) {
    int k = (x / 10 + (int)(t / 170)) & 7;
    fill(x, 8 + (k & 1) * 2, 6, 2, (k & 2) ? col1 : col0);
  }
  frame(3, 3, 314, 208, 1, RGB(46, 16, 84));
}

static void tomb_logo(void) {
  uint32_t t = now_ms;
  uint16_t col0 = pulse(RGB(210, 110, 255), RGB(90, 24, 160), t, 700);
  uint16_t col1 = pulse(RGB(88, 22, 160), RGB(26, 8, 58), t, 700);
  fill(68, 4, 184, 42, RGB(12, 4, 26));
  frame(68, 4, 184, 42, 1, RGB(58, 20, 104));
  uint16_t logo_c = pulse(YELLOW, WHITE, t, 520);
  spr(S_LOGO, 162, 24, 0, false, RGB(74, 16, 120));
  spr(S_LOGO, 160, 22, 0, false, logo_c);
  fill(114, 39, 92, 1, col0);
  fill(136, 41, 48, 1, col1);
}

static void creators_screen(void) {
  fill(0, 0, 320, 240, RGB(5, 7, 14));
  tomb_shell();
  tomb_logo();
  static const char *const names[4] = {T("OPENCODE"), T("DEEPSEEK"), T("FREECARHUNGARY2026-DEL"), T("MINECRAFTBEFILE-MAKER")};
  panel(28, 86, 264, 118);
  ctext(T("CREATORS"), 160, 92, YELLOW);
  for (int i = 0; i < 4; i++) {
    int y = 108 + i * 23;
    frame(40, y, 240, 19, 1, RGB(58, 20, 104));
    ctext(names[i], 160, y + 6, i == 0 ? YELLOW : WHITE);
  }
}

static const char *const title_items[M_COUNT] = {T("ARCADE"), T("STAGES"), T("SHOP"), T("MASKS"), T("MISSIONS"),
                                                 T("CHEST"), T("EDITOR"), T("CREATORS"), T("SETTINGS")};

static void title(const tm_game *g, const tm_ui *v) {
  tomb_shell();
  tomb_logo();
  fill(46, 54, 228, 142, RGB(10, 6, 20));
  frame(46, 54, 228, 142, 1, RGB(46, 16, 84));
  char b[40];
  unsigned lv = tm_level(g->p.xp);
  num(b, sizeof b, T("LEVEL %u"), lv);
  text(b, 58, 58, YELLOW);
  spr(S_COIN_ICON, 220, 59, 0, false, YELLOW);
  num(b, sizeof b, "%u", g->p.coins);
  text(b, 230, 58, YELLOW);

  if (lv < 20) {
    uint32_t a = tm_level_xp[lv - 1], z = tm_level_xp[lv];
    int w = (int)((uint64_t)(g->p.xp - a) * 116 / (z - a));
    frame(100, 69, 120, 7, 1, DIM), fill(102, 71, w, 3, YELLOW);
  }
  int ready = 0;
  for (int i = 0; i < 3; i++) ready += tm_mission_ready(&g->p, i);
  for (int i = 0; i < M_COUNT; i++) {
    const char *right = NULL;
    char r[24];
    if (i == M_ARCADE && g->p.best) num(r, sizeof r, T("BEST %u"), g->p.best), right = r;
    if (i == M_STAGES) num2(r, sizeof r, "%u/%u", (unsigned)g->p.reached + 1, (unsigned)TM_LEVELS), right = r;
    if (i == M_MISSIONS && ready) num(r, sizeof r, T("%u READY"), (unsigned)ready), right = r;
    if (i == M_CHEST && tm_chest_free(&g->p)) right = T("FREE");
    if (i == M_EDITOR) num(r, sizeof r, "%u/8", (unsigned)g->p.custom_count), right = r;
    compact_row(64, 81 + i * 11, 192, v->sel == i, title_items[i], right);
  }
  if (v->cheat_msg && v->clock < v->cheat_msg) ctext(T("CHEAT ACTIVATED"), 160, 201, YELLOW);
  else if (v->save_failed) ctext(T("THE SAVE COULD NOT BE WRITTEN"), 160, 201, RGB(255, 90, 90));
}

static void stages(const tm_game *g, const tm_ui *v) {
  backdrop();
  char b[32];
  if (v->stage_sel >= TM_CUSTOM_BASE) {
    text(T("CUSTOM STAGES"), 8, 10, YELLOW);
    num(b, sizeof b, "%u/8", (unsigned)g->p.custom_count);
    rtext(b, 312, 10, YELLOW);
    for (int k = 0; k < TM_CUSTOM_MAX; k++) {
      int x = 22 + (k % 4) * 70, y = 32 + (k / 4) * 72;
      bool on = v->stage_sel == TM_CUSTOM_BASE + k, used = k < g->p.custom_count, fresh = k == g->p.custom_count && k < TM_CUSTOM_MAX;
      if (on) fill(x, y, 64, 64, YELLOW);
      else frame(x, y, 64, 64, 1, used || fresh ? DIM : SHADE);
      num(b, sizeof b, "C%u", (unsigned)k + 1);
      if (used) {
        ctext(b, x + 32, y + 18, on ? BLACK : WHITE);
        ctext(T("PLAY"), x + 32, y + 38, on ? BLACK : YELLOW);
      } else if (fresh) {
        ctext(T("NEW"), x + 32, y + 22, on ? BLACK : YELLOW);
        ctext(T("STAGE"), x + 32, y + 34, on ? BLACK : YELLOW);
      } else {
        ctext(b, x + 32, y + 28, SHADE);
      }
    }
    return;
  }
  int page = v->stage_sel / 40;
  num(b, sizeof b, T("STAGES %u-"), (unsigned)page * 40 + 1);
  char e[12];
  num(e, sizeof e, "%u", (unsigned)page * 40 + 40);
  strcat(b, e);
  text(b, 8, 10, YELLOW);
  unsigned stars = 0;
  for (int i = 0; i < TM_LEVELS; i++) stars += g->p.stars[i];
  num(b, sizeof b, "%u", stars);
  rtext(b, 312, 10, YELLOW);
  spr(S_STAR_SMALL, 312 - text_w(b) - 8, 14, 0, false, YELLOW);
  for (int k = 0; k < 40; k++) {
    int s = page * 40 + k, x = 8 + (k % 8) * 38, y = 24 + (k / 8) * 37;
    bool open = s <= g->p.reached, on = s == v->stage_sel;
    if (on) fill(x, y, 36, 34, YELLOW);
    else frame(x, y, 36, 34, 1, open ? DIM : SHADE);
    num(b, sizeof b, "%u", (unsigned)s + 1);
    if (open) ctext(b, x + 18, y + 5, on ? BLACK : WHITE);
    else ink_only = on, spr(S_LOCK, x + 18, y + 11, 0, false, on ? BLACK : DIM), ink_only = false;
    ink_only = on;
    if (open)
      for (int i = 0; i < 3; i++) spr(S_STAR_SMALL, x + 7 + i * 11, y + 24, 0, false, i < g->p.stars[s] ? (on ? BLACK : YELLOW) : (on ? RGB(150, 140, 0) : SHADE));
    ink_only = false;
  }
}

static const char *const vol_label[5] = {T("OFF"), T("25%"), T("50%"), T("75%"), T("100%")};

static void settings_screen(const tm_game *g, const tm_ui *v) {
  backdrop();
  text(T("SETTINGS"), 8, 10, YELLOW);
  static const char *const names[3] = {T("MASTER VOLUME"), T("MUSIC"), T("SOUND EFFECTS")};
  uint8_t vals[3] = {g->p.vol_master, g->p.vol_music, g->p.vol_sfx};
  for (int i = 0; i < 3; i++) {
    int y = 38 + i * 38;
    bool on = v->settings_sel == i;
    if (on) fill(30, y, 260, 30, YELLOW);
    else frame(30, y, 260, 30, 1, SHADE);
    uint16_t c = on ? BLACK : WHITE, c2 = on ? BLACK : YELLOW;
    text(names[i], 44, y + 10, c);
    rtext(vol_label[vals[i] >= 5 ? 4 : vals[i]], 274, y + 10, c2);
    for (int k = 0; k < 5; k++) {
      int bx = 170 + k * 12;
      if (k < vals[i]) fill(bx, y + 10, 9, 10, c2);
      else frame(bx, y + 10, 9, 10, 1, on ? BLACK : DIM);
    }
  }
  if (v->settings_dirty) ctext(T("UNSAVED CHANGES"), 160, 178, YELLOW);
}

static const char *const ed_brush_name[ED_BRUSH_COUNT] = {
  T("EMPTY"), T("WALL"), T("DOT"), T("COIN"), T("STAR"), T("EXIT"), T("ENTER"), T("SPIKES"), T("ICE"),
  T("PORTAL"), T("TRAMPOLINE"), T("CANNON"), T("BAT")
};

static void editor(const tm_game *g, const tm_ui *v) {
  (void)g;
  backdrop();
  char b[32];
  text(T("EDITOR"), 6, 10, YELLOW);
  num(b, sizeof b, "C%u", (unsigned)v->ed_slot + 1);
  rtext(b, 314, 10, YELLOW);
  int x0 = 40, y0 = 30, cw = 12, ch = 12;
  frame(x0 - 1, y0 - 1, TM_CUSTOM_W * cw + 2, TM_CUSTOM_H * ch + 2, 1, DIM);
  for (int i = 1; i < TM_CUSTOM_W; i++) fill(x0 + i * cw, y0, 1, TM_CUSTOM_H * ch, SHADE);
  for (int j = 1; j < TM_CUSTOM_H; j++) fill(x0, y0 + j * ch, TM_CUSTOM_W * cw, 1, SHADE);
  for (int y = 0; y < TM_CUSTOM_H; y++)
    for (int x = 0; x < TM_CUSTOM_W; x++) {
      uint8_t t = v->draft.cells[y * TM_CUSTOM_W + x];
      int px = x0 + x * cw, py = y0 + (TM_CUSTOM_H - 1 - y) * ch;
      int cx = px + cw / 2, cy = py + ch / 2;
      switch (t) {
        case T_WALL:
          fill(px + 1, py + 1, cw - 2, ch - 2, RGB(155, 145, 120));
          fill(px + 2, py + 2, cw - 4, 1, RGB(225, 215, 180));
          break;
        case T_DOT: spr(S_DOT, cx, cy, 0, false, YELLOW); break;
        case T_COIN: spr(S_COIN, cx, cy, 0, false, YELLOW); break;
        case T_STAR: spr(S_STAR, cx, cy, 0, false, YELLOW); break;
        case T_EXIT: spr(S_EXIT, cx, cy, 0, false, YELLOW); break;
        case T_ENTER: spr(S_DOOR, cx, cy, 0, false, YELLOW); break;
        case T_SPIKES: spr(S_SPIKES, cx, cy, 0, false, RGB(255, 90, 90)); break;
        case T_ICE: spr(S_ICE, cx, cy, 0, false, RGB(100, 200, 255)); break;
        case T_PORTAL_H: spr(S_PORTAL, cx, cy, 0, false, RGB(100, 200, 255)); break;
        case T_TRAMP_DR: spr(S_TRAMPLIN, cx, cy, 0, false, YELLOW); break;
        case T_CANNON_R: spr(S_CANNON, cx, cy, 0, false, RGB(255, 90, 90)); break;
        case T_BAT_R: spr(S_BAT, cx, cy, 0, false, RGB(255, 90, 90)); break;
        default: break;
      }
    }
  {
    int px = x0 + v->ed_cx * cw, py = y0 + (TM_CUSTOM_H - 1 - v->ed_cy) * ch;
    uint16_t cur = pulse(YELLOW, WHITE, now_ms, 320);
    frame(px - 1, py - 1, cw + 2, ch + 2, 2, cur);
    fill(px + 4, py + 4, 4, 1, cur), fill(px + 4, py + 4, 1, 4, cur);
  }
  snprintf(b, sizeof b, "X%u Y%u", (unsigned)v->ed_cx, (unsigned)v->ed_cy);
  text(b, 6, 201, WHITE);
  rtext(ed_brush_name[v->ed_brush < ED_BRUSH_COUNT ? v->ed_brush : 0], 314, 201, YELLOW);
  if (v->ed_status == 1) ctext(T("SAVED"), 160, 201, GREEN);
  else if (v->ed_status == 2) ctext(T("NEED ENTER AND EXIT"), 160, 201, RGB(255, 90, 90));
  if (v->ed_confirm) {
    panel(54, 74, 212, 88);
    ctext(T("DELETE THIS WORLD?"), 160, 88, RGB(255, 90, 90));
    ctext(T("THIS CANNOT BE UNDONE"), 160, 104, WHITE);
    ctext(T("OK DELETE   BACK CANCEL"), 160, 130, YELLOW);
  } else if (v->ed_menu) {
    panel(64, 42, 192, 132);
    ctext(T("STAGE MENU"), 160, 50, YELLOW);
    static const char *const items[ED_MENU_COUNT] = {T("SAVE STAGE"), T("TEST PLAY"), T("NEW STAGE"), T("DELETE WORLD"), T("EXIT")};
    for (int i = 0; i < ED_MENU_COUNT; i++) row(72, 67 + i * 19, 176, v->ed_sel == i, items[i], NULL);
  }
}

static const char *const upgrade_name[4] = {T("COIN ADDICT"), T("FREEZE"), T("MAGNET"), T("SCORE BOOST")};
static const int upgrade_icon[5] = {S_SHIELD_BIG, S_ADDICT_BIG, S_FREEZE_BIG, S_MAGNET_BIG, S_BOOST_BIG};

static void shop(const tm_game *g, const tm_ui *v) {
  backdrop();
  text(T("SHOP"), 8, 10, YELLOW);
  char b[40];
  num(b, sizeof b, "%u", g->p.coins);
  rtext(b, 312, 10, YELLOW);
  spr(S_COIN_ICON, 312 - text_w(b) - 8, 14, 0, false, YELLOW);
  for (int i = 0; i < 5; i++) {
    int y = 22 + i * 38;
    bool on = v->shop_sel == i;
    if (on) fill(6, y, 308, 36, YELLOW);
    else frame(6, y, 308, 36, 1, SHADE);
    uint16_t c = on ? BLACK : WHITE, c2 = on ? BLACK : YELLOW;
    ink_only = on;
    spr(upgrade_icon[i], 26, y + 18, 0, false, c2);
    ink_only = false;
    if (i == 0) {
      text(T("SHIELD"), 48, y + 5, c);
      num(b, sizeof b, T("%u OF 10"), g->p.shields);
      text(b, 48, y + 20, c);
      if (g->p.shields < 10) num(b, sizeof b, "%u", 200), rtext(b, 306, y + 12, c2);
      else rtext(T("FULL"), 306, y + 12, c2);
    } else {
      int lv = g->p.upgrades[i - 1];
      text(upgrade_name[i - 1], 48, y + 5, c);
      for (int k = 0; k < 9; k++) {
        if (k < lv) fill(48 + k * 12, y + 22, 9, 7, c2);
        else frame(48 + k * 12, y + 22, 9, 7, 1, on ? BLACK : DIM);
      }
      num(b, sizeof b, i == 1 ? T("%u DOTS") : T("%u S"), tm_powerup_secs[i - 1][lv]);
      text(b, 160, y + 20, c);
      if (lv < 9) num(b, sizeof b, "%u", tm_upgrade_cost[lv]), rtext(b, 306, y + 12, c2);
      else rtext(T("MAX"), 306, y + 12, c2);
    }
  }
}

static void mask_line(int m, char *b, size_t n) {

  b[0] = 0;
  for (int k = 0; k < 3; k++) {
    int f = tm_mask_feature[m][k][0], val = tm_mask_feature[m][k][1];
    char part[32];
    static const char *const what[9] = {"", T("COINS"), T("COIN ADDICTS"), T("FREEZES"), T("MAGNETS"), T("BOOSTERS"), T("BONUS ZONES"), T("NO SNAKES"), T("NO MONKEYS")};
    if (!f) continue;
    if (f >= 7) snprintf(part, sizeof part, "%s", what[f]);
    else snprintf(part, sizeof part, "%s +%d%%", what[f], val);
    if (b[0]) strncat(b, T(", "), n - strlen(b) - 1);
    strncat(b, part, n - strlen(b) - 1);
  }
  if (!b[0]) snprintf(b, n, T("NO POWERS"));
}

static void masks(const tm_game *g, const tm_ui *v) {
  backdrop();
  text(T("MASKS"), 8, 10, YELLOW);
  char b[96];
  num(b, sizeof b, "%u", g->p.coins);
  rtext(b, 312, 10, YELLOW);
  spr(S_COIN_ICON, 312 - text_w(b) - 8, 14, 0, false, YELLOW);
  for (int m = 0; m < TM_MASKS; m++) {
    int x = 20 + (m % 8) * 36, y = 18 + (m / 8) * 34;
    bool on = v->mask_sel == m, have = g->p.masks >> m & 1, open = tm_mask_open(&g->p, m);
    if (on) frame(x - 4, y - 4, 36, 36, 3, YELLOW);
    else if (m == g->p.mask) frame(x - 2, y - 2, 32, 32, 1, YELLOW);
    int id = S_CHAR0_IDLE + mask_set(m) * (S_CHAR1_ARRIVE - S_CHAR0_ARRIVE);
    spr_at(id, x + 1, y + 1, 0, false, have ? mask_tint(m) : open ? WHITE : DIM, 2);
    if (!have && !open) spr(S_LOCK, x + 24, y + 26, 0, false, DIM);
  }
  int m = v->mask_sel;
  bool have = g->p.masks >> m & 1, open = tm_mask_open(&g->p, m);
  panel(6, 122, 308, 84);
  ctext(tm_mask_name[m], 160, 130, mask_tint(m));
  mask_line(m, b, sizeof b);
  wrap(b, 14, 146, 292, 13, WHITE, true);
  if (m == g->p.mask) snprintf(b, sizeof b, T("WEARING IT"));
  else if (have) snprintf(b, sizeof b, T("YOURS"));
  else if (!open) snprintf(b, sizeof b, T("OPENS AT LEVEL %u"), tm_mask_level[m]);
  else snprintf(b, sizeof b, T("%u COINS"), tm_mask_cost[m]);
  ctext(b, 160, 190, have || open ? YELLOW : DIM);
}

static void mission_text(int type, unsigned goal, char *b, size_t n) {
  switch (type) {
    case 0: snprintf(b, n, T("COMPLETE STAGE %u"), goal); break;
    case 1: snprintf(b, n, goal == 1 ? T("PLAY THE ARCADE ONCE") : T("PLAY THE ARCADE %u TIMES"), goal); break;
    case 2: snprintf(b, n, T("COLLECT %u DOTS"), goal); break;
    case 3: snprintf(b, n, T("COLLECT %u STARS"), goal); break;
    case 4: snprintf(b, n, T("STAGE %u WITHOUT A REVIVE"), goal); break;
    case 5: snprintf(b, n, T("ALL DOTS IN %u STAGES"), goal); break;
    case 6: snprintf(b, n, T("SCORE %u IN ONE RUN"), goal); break;
    default: snprintf(b, n, T("SPIN THE WHEEL %u TIMES"), goal); break;
  }
}

static void missions(const tm_game *g, const tm_ui *v) {
  backdrop();
  text(T("MISSIONS"), 8, 10, YELLOW);
  char b[48];
  static const int icon[8] = {0, 1, 2, 3, 4, 5, 6, 0};
  for (int i = 0; i < 3; i++) {
    int y = 24 + i * 64, t = g->p.mission_type[i];
    bool on = v->mission_sel == i, ready = tm_mission_ready(&g->p, i);
    if (on) fill(6, y, 308, 58, YELLOW);
    else frame(6, y, 308, 58, 1, ready ? YELLOW : SHADE);
    uint16_t c = on ? BLACK : WHITE, c2 = on ? BLACK : YELLOW;
    ink_only = on;
    spr(t == 7 ? S_CHEST : S_MISSION_ICONS + icon[t], 30, y + 29, 0, false, c2);
    unsigned goal = tm_mission_goal_of(&g->p, i);
    mission_text(t, goal, b, sizeof b);
    wrap(b, 58, y + 6, 250, 12, c, false);
    if (tm_mission_kind(t) == 2) snprintf(b, sizeof b, ready ? T("DONE") : T("NOT YET"));
    else snprintf(b, sizeof b, "%u/%u", (unsigned)tm_mission_shown(&g->p, i), goal);
    text(b, 58, y + 40, c2);
    num(b, sizeof b, "+%u", tm_mission_reward[g->p.mission_index[i]]);
    int w = text_w(b);
    rtext(b, 306, y + 40, c2);
    spr(S_COIN_ICON, 306 - w - 8, y + 44, 0, false, c2);
    if (ready) rtext(T("READY"), 306, y + 6, c2);
    ink_only = false;
  }
}


static void chest(const tm_game *g, const tm_ui *v) {
  backdrop();
  text(T("CHEST"), 8, 10, YELLOW);
  char b[40];
  num(b, sizeof b, "%u", g->p.coins);
  rtext(b, 312, 10, YELLOW);
  spr(S_COIN_ICON, 312 - text_w(b) - 8, 14, 0, false, YELLOW);
  static const char *const prize[8] = {"25", "200", "25", T("BOX"), "25", "250", "25", T("SHIELD")};
  const tm_wheel *w = &v->wheel;
  float turn = (float)w->angle / 1024.0f;
  int cx = 160, cy = 118;
  spr(S_WHEEL_MIDDLE, cx, cy, 0, false, YELLOW);
  for (int s = 0; s < 8; s++) {

    float a = (s * 45.0f + 22.5f + turn) * 3.14159265f / 180.0f;
    int x = cx + (int)(sinf(a) * 70.0f), y = cy - (int)(cosf(a) * 70.0f);
    bool won = w->done && w->sector == s;
    if (won) fill(x - 24, y - 8, 48, 16, YELLOW);
    ctext(prize[s], x, y - 4, won ? BLACK : s == 3 || s == 7 ? YELLOW : WHITE);
  }
  for (int i = 0; i < 8; i++) {
    float a = (i * 45.0f + turn) * 3.14159265f / 180.0f;
    fill(cx + (int)(sinf(a) * 56.0f) - 1, cy - (int)(cosf(a) * 56.0f) - 1, 3, 3, YELLOW);
  }

  for (int k = 0; k < 6; k++) fill(cx - 6 + k, cy - 98 + k, 12 - 2 * k, 1, WHITE);
  if (w->done) {
    if (w->kind == 1) snprintf(b, sizeof b, T("THE %s MASK"), tm_mask_name[w->amount]);
    else if (w->kind == 3) snprintf(b, sizeof b, T("A SHIELD"));
    else snprintf(b, sizeof b, T("%u COINS"), (unsigned)w->amount);
    ctext(b, 160, 198, YELLOW);
  } else if (!w->spinning) {
    if (tm_chest_free(&g->p)) snprintf(b, sizeof b, T("FREE SPIN"));
    else {
      unsigned s = g->p.chest_wait;
      snprintf(b, sizeof b, T("%u COINS (FREE IN %u:%02u OF PLAY)"), TM_CHEST_COST, s / 3600, s / 60 % 60);
    }
    ctext(b, 160, 198, YELLOW);
  }
}


static void pause_menu(const tm_ui *v) {
  static const char *const items[PAUSE_COUNT] = {T("RESUME"), T("RESTART"), T("HOW TO PLAY"), T("QUIT GAME")};
  panel(70, 60, 180, 100);
  ctext(T("PAUSED"), 160, 68, YELLOW);
  for (int i = 0; i < PAUSE_COUNT; i++) row(78, 84 + i * 18, 164, v->sel == i, items[i], NULL);
}

static void quit_box(const tm_ui *v) {
  panel(60, 80, 200, 70);
  ctext(T("QUIT THIS RUN?"), 160, 90, YELLOW);
  row(80, 112, 70, v->sel == 0, T("NO"), NULL);
  row(170, 112, 70, v->sel == 1, T("YES"), NULL);
}

static const char *const help[TM_HELP_PAGES] = {
  T("ARROWS DASH. YOU FLY UNTIL A WALL STOPS YOU, THEN DASH AGAIN.\nYOU CANNOT DASH INTO THE WALL YOU STAND ON.\nDOTS GIVE POINTS. COINS PAY FOR THE SHOP, MASKS AND CHESTS."),
  T("ARCADE: CLIMB, THE LAVA RISES BEHIND YOU.\nTAKE POWERUPS: COIN ADDICT, FREEZE, MAGNET, SCORE BOOST.\nOK USES A SHIELD FROM THE SHOP: IT TAKES ONE HIT."),
  T("STAGES: REACH THE EXIT. TAKE THE THREE STARS.\nALL THE DOTS OF A STAGE PAY 25 COINS (EVERY THIRD STAGE A SHIELD).\nBACK OR START PAUSES.")};

static void help_box(const tm_ui *v) {
  panel(10, 24, 300, 184);
  char b[24];
  snprintf(b, sizeof b, T("HOW TO PLAY %u/%u"), (unsigned)v->page + 1, TM_HELP_PAGES);
  ctext(b, 160, 32, YELLOW);
  wrap(help[v->page], 20, 52, 280, 14, WHITE, false);
}

static void revive_box(const tm_game *g, const tm_ui *v) {
  panel(50, 60, 220, 110);
  ctext(T("REVIVE?"), 160, 70, YELLOW);
  char b[40];
  snprintf(b, sizeof b, T("200 COINS (YOU HAVE %u)"), (unsigned)g->p.coins);
  ctext(b, 160, 90, g->p.coins >= 200 ? WHITE : DIM);
  int left = tm_revives_left(g);
  snprintf(b, sizeof b, left == 1 ? T("%d REVIVE LEFT") : T("%d REVIVES LEFT"), left);
  ctext(b, 160, 106, WHITE);
  int w = (int)(v->revive_left * 196 / 5000);
  frame(60, 126, 200, 8, 1, DIM), fill(62, 128, w, 4, YELLOW);
  if (g->p.coins < 200) ctext(T("NOT ENOUGH COINS"), 160, 146, DIM);
}

static void results(const tm_game *g, const tm_ui *v) {
  panel(30, 30, 260, 178);
  char b[48];
  int y = 40;
  if (g->mode == MODE_ARCADE) {
    ctext(T("GAME OVER"), 160, y, YELLOW);
    snprintf(b, sizeof b, T("SCORE %u"), (unsigned)g->score);
    ctext(b, 160, y += 24, WHITE);
    snprintf(b, sizeof b, g->score >= g->p.best ? T("NEW BEST") : T("BEST %u"), (unsigned)g->p.best);
    ctext(b, 160, y += 16, YELLOW);
  } else if (g->stage >= TM_CUSTOM_BASE) {
    snprintf(b, sizeof b, g->ev_won ? T("CUSTOM %u CLEAR") : T("CUSTOM %u FAILED"), (unsigned)(g->stage - TM_CUSTOM_BASE) + 1);
    ctext(b, 160, y, YELLOW);
    int n = g->stars_all;
    for (int i = 0; i < n; i++) spr(S_STAR_BIG, 160 - (n - 1) * 20 + i * 40, y + 34, 0, false, i < g->stars ? YELLOW : SHADE);
    y += 48;
    snprintf(b, sizeof b, T("DOTS %u/%u"), g->dots, g->dots_all);
    ctext(b, 160, y += 8, WHITE);
  } else {
    snprintf(b, sizeof b, g->ev_won ? T("STAGE %u CLEAR") : T("STAGE %u FAILED"), (unsigned)g->stage + 1);
    ctext(b, 160, y, YELLOW);
    int n = g->stars_all;
    for (int i = 0; i < n; i++) spr(S_STAR_BIG, 160 - (n - 1) * 20 + i * 40, y + 34, 0, false, i < g->stars ? YELLOW : SHADE);
    y += 48;
    snprintf(b, sizeof b, T("DOTS %u/%u"), g->dots, g->dots_all);
    ctext(b, 160, y += 8, WHITE);
  }
  snprintf(b, sizeof b, T("COINS +%u"), (unsigned)(g->p.coins >= v->run_coins ? g->p.coins - v->run_coins : 0));
  ctext(b, 160, y += 16, WHITE);
  if (g->ev_reward == 1) ctext(T("ALL DOTS: +25 COINS"), 160, y += 16, YELLOW);
  if (g->ev_reward == 2) ctext(T("ALL DOTS: +1 SHIELD"), 160, y += 16, YELLOW);
  unsigned lv = tm_level(g->p.xp);
  snprintf(b, sizeof b, T("LEVEL %u"), lv);
  ctext(b, 160, y += 20, WHITE);
  if (lv < 20) {
    uint32_t a = tm_level_xp[lv - 1], z = tm_level_xp[lv];
    int w = (int)((uint64_t)(g->p.xp - a) * 196 / (z - a));
    frame(60, y + 14, 200, 8, 1, DIM), fill(62, y + 16, w, 4, YELLOW);
  }
}


static const char *keys_for(const tm_game *g, const tm_ui *v, char *b, size_t n) {
  switch (v->screen) {
    case V_START: return T("PRESS START OR CROSS");
    case V_TITLE: return T("UP DOWN CHOOSE  OK START");
    case V_STAGES: return v->stage_sel >= TM_CUSTOM_BASE ? T("OK PLAY  START EDIT  BACK MENU") : T("ARROWS CHOOSE  OK PLAY  BACK MENU");
    case V_CREATORS: return T("BACK MENU");
    case V_SETTINGS: return T("UP DOWN  LEFT RIGHT  BACK SAVE");
    case V_EDITOR: return v->ed_confirm ? T("OK DELETE   BACK CANCEL") :
                       v->ed_menu ? T("UP DOWN CHOOSE  OK SELECT  BACK CLOSE") :
                       T("ARROWS MOVE OK PAINT START BRUSH BACK");
    case V_PLAY:
      snprintf(b, n, T("ARROWS DASH  OK SHIELD (%u)  START PAUSE"), g->p.shields);
      return b;
    case V_PAUSE: return T("UP DOWN CHOOSE  OK SELECT  BACK RESUME");
    case V_QUIT: return T("LEFT RIGHT CHOOSE  OK SELECT");
    case V_HELP: return v->first_run ? T("LEFT RIGHT PAGES  OK PLAY") : T("LEFT RIGHT PAGES  BACK CLOSE");
    case V_REVIVE: return g->p.coins >= 200 ? T("OK REVIVE  BACK GIVE UP") : T("BACK GIVE UP");
    case V_RESULTS:
      return g->mode == MODE_STAGE && g->ev_won && g->stage < TM_CUSTOM_BASE - 1 ? T("OK NEXT STAGE  BACK MAP") :
             g->mode == MODE_STAGE ? T("OK AGAIN  BACK MAP") : T("OK AGAIN  BACK MENU");
    case V_SHOP: return T("UP DOWN CHOOSE  OK BUY  BACK MENU");
    case V_MASKS: {
      int m = v->mask_sel;
      if (g->p.masks >> m & 1) return m == g->p.mask ? T("ARROWS CHOOSE  BACK MENU") : T("ARROWS CHOOSE  OK WEAR  BACK MENU");
      return T("ARROWS CHOOSE  OK BUY  BACK MENU");
    }
    case V_MISSIONS: return T("UP DOWN CHOOSE  OK CLAIM  BACK MENU");
    default:
      if (v->wheel.spinning) return T("THE WHEEL IS TURNING");
      return v->wheel.done ? T("OK SPIN AGAIN  BACK MENU") : T("OK SPIN  BACK MENU");
  }
}

static void scene_colors(const tm_game *g) {
  bool frozen = g->pw_time[PW_FREEZE] > 0;
  int ci = g->colors % 13;
  c_main = frozen ? GREY : tm_colors[0][ci], c_sub = frozen ? GREY : tm_colors[1][ci];
  c_wall_full = pulse(c_main, c_sub, g->tick, 30);
  c_wall = c_wall_full;
  c_dot = pulse(YELLOW, c_main, g->tick, 12);
  c_enemy = frozen ? GREY : GREEN;
  uint32_t sp = g->tick % 36;
  c_spike = frozen ? GREY : sp < 12 ? mix(c_main, GREEN, (int)(sp * 256 / 12)) : c_main;
  c_lava = pulse(GREEN, c_main, g->tick, 12);
  intro_gate_alpha = 77;
  intro_player_alpha = 0;
  intro_player_dy = 0;
  intro_player_glow = 0;
  intro_bar_y = 0;
  int pan = 0;
  if (g->tick < TM_INTRO_STEPS) {
    int t = (int)g->tick;
    int reveal = t <= 8 ? 0 : t >= TM_INTRO_BG_END ? 256 :
                 ((t - 8) * 256 + (TM_INTRO_BG_END - 8) / 2) / (TM_INTRO_BG_END - 8);
    reveal = reveal * reveal * (768 - 2 * reveal) >> 16;
    c_wall = mix(c_wall_full, BLACK, reveal);
    int subrev = t <= 28 ? 0 : t >= TM_INTRO_BG_END ? 256 :
                 ((t - 28) * 256 + (TM_INTRO_BG_END - 28) / 2) / (TM_INTRO_BG_END - 28);
    int sub = 256 - subrev;
    c_dot = mix(c_wall, c_dot, sub);
    c_enemy = mix(c_wall, c_enemy, sub);
    c_spike = mix(c_wall, c_spike, sub);
    c_lava = mix(c_wall, c_lava, sub);
    intro_gate_alpha = t <= TM_INTRO_DELAY ? 256 :
                       t >= TM_INTRO_GATE_END ? 77 :
                       256 - (179 * (t - TM_INTRO_DELAY) + 45) / (TM_INTRO_GATE_END - TM_INTRO_DELAY);
    intro_player_alpha = t <= TM_INTRO_GATE_START ? 0 :
                         t >= TM_INTRO_GATE_END ? 256 :
                         ((t - TM_INTRO_GATE_START) * 256 + (TM_INTRO_GATE_END - TM_INTRO_GATE_START) / 2) /
                         (TM_INTRO_GATE_END - TM_INTRO_GATE_START);
    if (t <= TM_INTRO_GATE_START) intro_player_dy = 24;
    else if (t < TM_INTRO_GATE_END) {
      int span = TM_INTRO_GATE_END - TM_INTRO_GATE_START;
      int rem = TM_INTRO_GATE_END - t;
      intro_player_dy = 24 * rem * rem / (span * span);
    }
    if (t >= 96) {
      if (t < TM_INTRO_GATE_END) intro_player_glow = (t - 96) * 256 / (TM_INTRO_GATE_END - 96);
      else intro_player_glow = (TM_INTRO_STEPS - t) * 256 / (TM_INTRO_STEPS - TM_INTRO_GATE_END);
    }
    if (t >= 104) {
      if (t >= 130) intro_bar_y = 0;
      else intro_bar_y = -BAR + (t - 104) * BAR / 26;
    } else intro_bar_y = -BAR;
    if (t < 70) {
      int k = 70 - t;
      pan = 10 * k * k / (70 * 70);
    }
  }
  cam_px = to_px(g->cam_x);
  cam_py = to_px(g->cam_y) + pan;
  shake_x = shake_y = 0;
  if (g->shake > 0) {
    int s = g->shake > 4 ? 2 : 1;
    shake_x = g->tick & 2 ? s : -s;
    shake_y = g->tick & 4 ? s : -s;
  }
  for (int i = 0; i < 8; i++) wall_tints[i] = mix(BLACK, c_wall, i * 3);
}

static void start_screen(const tm_ui *v) {
  (void)v;
  tomb_shell();
  tomb_logo();
  if (v->trans) return;
  uint32_t t = now_ms;
  uint16_t col0 = pulse(RGB(210, 110, 255), RGB(90, 24, 160), t, 700);
  uint16_t pc = pulse(YELLOW, WHITE, t, 420);
  fill(72, 112, 176, 26, RGB(8, 3, 18));
  frame(72, 112, 176, 26, 1, col0);
  fill(81, 122, 4, 8, pc);
  fill(235, 122, 4, 8, pc);
  ctext(T("PRESS START"), 160, 121, pc);
}

static void start_zoom_mask(const tm_ui *v) {
  if (v->trans != 1) return;
  int total = TM_TRANS_ZOOM;
  int k = v->trans_t;
  if (k > total) k = total;
  int e = (int)((int64_t)k * k * (3 * total - 2 * k) * 256 / ((int64_t)total * total * total));
  int cx = 160, cy = 112;
  int aw = 320 - (320 - 56) * e / 256;
  int ah = 240 - (240 - 40) * e / 256;
  fill(0, 0, 320, cy - ah / 2, BLACK);
  fill(0, cy + ah / 2, 320, 240 - (cy + ah / 2), BLACK);
  fill(0, cy - ah / 2, cx - aw / 2, ah, BLACK);
  fill(cx + aw / 2, cy - ah / 2, 320 - (cx + aw / 2), ah, BLACK);
  int sc = 1 + e * 3 / 256;
  if (sc > 4) sc = 4;
  if (k > 3) spr_at(S_GATES + 13, cx - 30 * sc, cy - 17 * sc, 0, false, mix(c_wall_full, BLACK, 70), sc);
  if (k >= total - 4) fill(0, 0, 320, 240, BLACK);
}

static void title_open_mask(const tm_ui *v) {
  if (v->trans != 2) return;
  int total = TM_TRANS_OPEN;
  int k = v->trans_t;
  if (k >= total) return;
  int e = k * 256 / total;
  int cx = 160, cy = 112;
  int aw = 60 + (320 - 60) * e / 256;
  int ah = 40 + (240 - 40) * e / 256;
  fill(0, 0, 320, cy - ah / 2, BLACK);
  fill(0, cy + ah / 2, 320, 240 - (cy + ah / 2), BLACK);
  fill(0, cy - ah / 2, cx - aw / 2, ah, BLACK);
  fill(cx + aw / 2, cy - ah / 2, 320 - (cx + aw / 2), ah, BLACK);
}

void tm_draw(const tm_game *g, const tm_game *demo, const tm_ui *v, tm_push_fn push) {
  now_ms = v->clock;
  char kb[64];
  const char *keys = keys_for(g, v, kb, sizeof kb);
#ifdef PLATFORM_PSX
  gfx_begin();
#endif
  bool in_game = !v->waiting && (v->screen == V_PLAY || v->screen == V_PAUSE || v->screen == V_QUIT ||
                                 v->screen == V_REVIVE || v->screen == V_RESULTS ||
                                 (v->screen == V_HELP && v->under != V_TITLE));
  bool on_start = !v->waiting && demo && (v->screen == V_START || v->screen == V_TITLE);
  if (in_game) scene_colors(g);
  else if (on_start) scene_colors(demo);
  for (band = 0; band < 240; band += BAND) {
    if (v->waiting) {
      fill(0, band, 320, BAND, RGB(5, 7, 14));
      uint16_t accent = pulse(YELLOW, WHITE, now_ms, 420);
      ctext(v->waiting == 1 ? T("SAVING...") : T("LOADING..."), 160, 104, accent);
      static const int8_t ring[8][2] = {{0, -12}, {9, -9}, {12, 0}, {9, 9}, {0, 12}, {-9, 9}, {-12, 0}, {-9, -9}};
      int ph = (int)((now_ms / 80) % 8);
      for (int i = 0; i < 8; i++) {
        int k = (i - ph + 8) & 7;
        uint16_t c = mix(YELLOW, RGB(42, 50, 76), k * 28);
        fill(160 + ring[i][0] - 2, 130 + ring[i][1] - 2, 4, 4, c);
      }
      frame(88, 152, 144, 10, 1, DIM);
      fill(90, 154, 140, 6, SHADE);
      int t = (int)(now_ms % 1000);
      int pos = t < 500 ? t : 1000 - t;
      int bx = 90 + pos * 102 / 500;
      fill(bx, 154, 38, 6, accent);
#ifdef PLATFORM_PSX
      push(0, 0, 320, 240, 0);
#else
      push(0, band, 320, BAND, strip);
#endif
      continue;
    }
    if (in_game) {
#ifndef PLATFORM_PSX
      memset(strip, 0, sizeof strip);
#endif
      world(g);
      if (intro_bar_y == 0) bar(g, 0);
      else if (intro_bar_y > -BAR) {
        int h = BAR + intro_bar_y;
        fill(0, 0, 320, h, BLACK);
        fill(0, h - 1, 320, 1, SHADE);
      }
    }
    switch (v->screen) {
      case V_START:
        if (demo) {
#ifndef PLATFORM_PSX
          memset(strip, 0, sizeof strip);
#endif
          world_clip = 2;
          world(demo);
          world_clip = 0;
          start_screen(v);
        } else fill(0, 0, 320, 240, BLACK);
        break;
      case V_TITLE:
#ifndef PLATFORM_PSX
        memset(strip, 0, sizeof strip);
#endif
        fill(0, 0, 320, 240, RGB(8, 10, 18));
        world_clip = 1;
        if (demo) world(demo);
        world_clip = 0;
        title(g, v);
        break;
      case V_STAGES: stages(g, v); break;
      case V_SHOP: shop(g, v); break;
      case V_MASKS: masks(g, v); break;
      case V_MISSIONS: missions(g, v); break;
      case V_CHEST: chest(g, v); break;
      case V_EDITOR: editor(g, v); break;
      case V_CREATORS: creators_screen(); break;
      case V_SETTINGS: settings_screen(g, v); break;
      case V_PAUSE: pause_menu(v); break;
      case V_QUIT: quit_box(v); break;
      case V_HELP:
        if (v->under == V_TITLE) fill(0, 0, 320, 240, BLACK);
        help_box(v);
        break;
      case V_REVIVE: revive_box(g, v); break;
      case V_RESULTS: results(g, v); break;
      default: break;
    }
    keyline(keys);
    if (v->screen == V_START) start_zoom_mask(v);
    else if (v->screen == V_TITLE) title_open_mask(v);
#ifdef PLATFORM_PSX
    push(0, 0, 320, 240, 0);
#else
    push(0, band, 320, BAND, strip);
#endif
  }
}
