























#ifndef NP_TEXT_H
#define NP_TEXT_H
#include <stdbool.h>
#include <stdint.h>

#define T(s) (s)
#define NP_TEXT_EXTRA 0
#define NP_TEXT_SHORTS 0


enum { NP_ACC_NONE, NP_ACC_ACUTE, NP_ACC_GRAVE, NP_ACC_CIRC, NP_ACC_DIAER, NP_ACC_CEDIL, NP_ACC_TILDE, NP_ACC_RING };






typedef struct {
  uint8_t adv, w, h;
  int8_t x, y;
} np_xglyph_t;
typedef struct {
  uint32_t count;
  const uint16_t *cps;
  const uint8_t *size;
  const np_xglyph_t *sizes;
  const uint32_t *start;
  const uint8_t *rows;
} np_xfont_t;

extern const np_xfont_t np_xfont;

#if NP_TEXT_EXTRA && !defined(NP_TEXT_HERE)
uint32_t np_utf8(const char **s);
int np_text_cells(const char *s);
int np_latin(uint32_t cp, char *base, char *second);
void np_accent(int acc, int x, int y, int scale, void (*plot)(int x, int y, void *ctx), void *ctx);
int np_xindex(uint32_t cp);
const np_xglyph_t *np_xglyph(uint32_t cp);
uint32_t np_xbit(uint32_t cp);
int np_xdraw(uint32_t cp, int x, int top, int scale, void (*plot)(int x, int y, void *ctx), void *ctx);
int np_xadvance(uint32_t cp, int scale);
#else
#if NP_TEXT_EXTRA
#define NP_TEXT_FN
#else
#define NP_TEXT_FN static inline
#endif

#if NP_TEXT_EXTRA && NP_TEXT_SHORTS && !defined(NP_XFONT)


extern const uint16_t np_xshort[];
#define NP_XSHORT 1
#endif


NP_TEXT_FN uint32_t np_utf8(const char **s) {
  const uint8_t *p = (const uint8_t *)*s;
  uint32_t c = p[0];
  if (c < 0x80) {
    if (c) (*s)++;
    return c;
  }
#ifdef NP_XSHORT
  if (c >= 0xF5 && (p[1] & 0xC0) == 0x80) {
    (*s) += 2;
    return np_xshort[(c - 0xF5) << 6 | (p[1] & 0x3F)];
  }
#endif
  int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  c &= 0x3F >> n;
  for (int i = 1; i <= n; i++) {
    if ((p[i] & 0xC0) != 0x80) {
      (*s) += i;
      return '?';
    }
    c = c << 6 | (p[i] & 0x3F);
  }
  (*s) += n + 1;
  return n ? c : '?';
}



NP_TEXT_FN int np_text_cells(const char *s) {
  int n = 0;
  while (*s) {
    uint32_t c = NP_TEXT_EXTRA ? np_utf8(&s) : (uint8_t)*s++;
    n += c >= 0x2E80 ? 2 : 1;
  }
  return n;
}





NP_TEXT_FN int np_latin(uint32_t cp, char *base, char *second) {
  static const char letters[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
  static const uint8_t accents[] = {
      2, 1, 3, 6, 4, 7, 0, 5, 2, 1, 3, 4, 2, 1, 3, 4, 0, 6, 2, 1, 3, 6, 4, 0, 0, 2, 1, 3, 4, 1, 0, 0,
      2, 1, 3, 6, 4, 7, 0, 5, 2, 1, 3, 4, 2, 1, 3, 4, 0, 6, 2, 1, 3, 6, 4, 0, 0, 2, 1, 3, 4, 1, 0, 4};
  *second = 0;
  if (cp >= 0xC0 && cp <= 0xFF) {
    *base = letters[cp - 0xC0];
    if (cp == 0xC6 || cp == 0xE6) *second = cp == 0xC6 ? 'E' : 'e';
    if (cp == 0xDF) *second = 's';
    return accents[cp - 0xC0];
  }
  *base = 0;
  switch (cp) {
    case 0x152: *base = 'O', *second = 'E'; break;
    case 0x153: *base = 'o', *second = 'e'; break;
    case 0x178: *base = 'Y'; return NP_ACC_DIAER;
    case 0xAB: *base = '<', *second = '<'; break;
    case 0xBB: *base = '>', *second = '>'; break;
    case 0xB0: *base = 'o'; break;
    case 0xA0: case 0x202F: *base = ' '; break;
    case 0x2018: case 0x2019: *base = '\''; break;
    case 0x201C: case 0x201D: *base = '"'; break;
    case 0x2026: *base = '.', *second = '.'; break;
    case 0x2013: case 0x2014: *base = '-'; break;
  }
  return NP_ACC_NONE;
}






NP_TEXT_FN void np_accent(int acc, int x, int y, int scale, void (*plot)(int x, int y, void *ctx), void *ctx) {

  static const uint16_t marks[] = {0, 0x088, 0x082, 0x144, 0x140, 0x0C4, 0x154, 0x14E};
  if (acc <= NP_ACC_NONE || acc > NP_ACC_RING) return;
  for (int j = 0; j < 2; j++)
    for (int i = 0; i < 5; i++)
      if (marks[acc] >> (j * 5 + i) & 1)
        for (int a = 0; a < scale; a++)
          for (int b = 0; b < scale; b++) plot(x + i * scale + b, y + j * scale + a, ctx);
}


NP_TEXT_FN int np_xindex(uint32_t cp) {
  uint32_t lo = 0, hi = np_xfont.count;
  while (lo < hi) {
    uint32_t m = (lo + hi) / 2;
    if (np_xfont.cps[m] < cp) lo = m + 1;
    else hi = m;
  }
  return lo < np_xfont.count && np_xfont.cps[lo] == cp ? (int)lo : -1;
}


NP_TEXT_FN const np_xglyph_t *np_xglyph(uint32_t cp) {
  int k = np_xindex(cp);
  return k < 0 ? 0 : &np_xfont.sizes[np_xfont.size[k]];
}


NP_TEXT_FN uint32_t np_xbit(uint32_t cp) {
  uint32_t k = (uint32_t)np_xindex(cp), bit = np_xfont.start[k / 16];
  for (uint32_t i = k & ~15u; i < k; i++) {
    const np_xglyph_t *g = &np_xfont.sizes[np_xfont.size[i]];
    bit += (uint32_t)g->w * g->h;
  }
  return bit;
}



NP_TEXT_FN int np_xdraw(uint32_t cp, int x, int top, int scale, void (*plot)(int x, int y, void *ctx), void *ctx) {
  const np_xglyph_t *g = np_xglyph(cp);
  if (!g) return 0;
  uint32_t bit = np_xbit(cp);
  for (int j = 0; j < g->h; j++)
    for (int i = 0; i < g->w; i++, bit++)
      if (np_xfont.rows[bit >> 3] >> (bit & 7) & 1)
        for (int a = 0; a < scale; a++)
          for (int b = 0; b < scale; b++) plot(x + (g->x + i) * scale + b, top + (g->y + j) * scale + a, ctx);
  return g->adv * scale;
}
NP_TEXT_FN int np_xadvance(uint32_t cp, int scale) {
  const np_xglyph_t *g = np_xglyph(cp);
  return g ? g->adv * scale : 0;
}
#endif
#endif
