
















#ifndef NP_SAVES_H
#define NP_SAVES_H
#include <stdbool.h>
#include <stdint.h>

#define NP_SAVES_NUMPLAY "numplay_saves.py"



int32_t np_save_read(const char *script, const char *name, void *out, uint32_t cap);


typedef bool np_save_ok(const void *data, uint32_t len);
int32_t np_save_load(const char *script, const char *name, void *out, uint32_t cap, np_save_ok *ok);

bool np_save_write(const char *script, const char *name, const void *data, uint32_t len);

bool np_save_remove(const char *script, const char *name);

uint32_t np_save_room(const char *script, const char *name);


bool np_save_drop_lines(const char *script, const char *prefix);

bool np_save_drop_struck(const char *script);





typedef struct {
  const uint8_t *p;
  uint32_t left, bits;
  int have;
} np_save_reader;
uint8_t *np_save_place(const char *script, const char *name, uint32_t len);
bool np_save_placed(const char *script, const char *name, uint8_t *at, uint32_t len);
bool np_save_open(const char *script, const char *name, np_save_reader *r, uint32_t *size);
uint32_t np_save_next(np_save_reader *r, void *out, uint32_t n);
bool np_save_take(const char *script, const char *name);
#endif

#if defined(NP_SAVES_IMPL) && !defined(NP_SAVES_IMPL_DONE) && (defined(__ez80__) || defined(NP_SAVES_FILES))
#define NP_SAVES_IMPL_DONE

int32_t np_save_load(const char *script, const char *name, void *out, uint32_t cap, np_save_ok *ok) {
  (void)script;
  uint32_t n;
  const uint8_t *d = ef_read(name, &n);
  if (!d || (ok && n > cap)) return -1;
  for (uint32_t i = 0; i < n && i < cap; i++) ((uint8_t *)out)[i] = d[i];
  return !ok || ok(out, n) ? (int32_t)n : -1;
}
int32_t np_save_read(const char *script, const char *name, void *out, uint32_t cap) {
  return np_save_load(script, name, out, cap, 0);
}
bool np_save_write(const char *script, const char *name, const void *data, uint32_t len) {
  (void)script;
  return ef_write(name, data, len);
}
bool np_save_remove(const char *script, const char *name) {
  (void)script;
  return ef_remove(name);
}
uint32_t np_save_room(const char *script, const char *name) {
  (void)script;
  uint32_t n;
  return ef_read(name, &n) ? n : 0;
}
bool np_save_drop_lines(const char *script, const char *prefix) { return (void)script, (void)prefix, true; }
bool np_save_drop_struck(const char *script) { return (void)script, true; }
#endif

#if defined(NP_SAVES_IMPL) && !defined(NP_SAVES_IMPL_DONE)
#define NP_SAVES_IMPL_DONE
#ifndef NP_SAVES_HASH
#define NP_SAVES_HASH 256
#endif


static uint32_t nps_strlen(const char *s) {
  uint32_t n = 0;
  while (s[n]) n++;
  return n;
}
static void nps_move(uint8_t *to, const uint8_t *from, uint32_t n) {
  if (to < from)
    for (uint32_t i = 0; i < n; i++) to[i] = from[i];
  else
    while (n--) to[n] = from[n];
}


#ifdef EPSILON_FILES_H
static const uint8_t *nps_get(const char *name, uint32_t *len) { return ef_read(name, len); }

static uint8_t *nps_size(const char *name, uint32_t len) { return ef_resize(name, len); }

static bool nps_done(const char *name) {
  (void)name;
  EF_CHANGED();
  return true;
}
static bool nps_del(const char *name) { return ef_remove(name); }
static bool nps_put(const char *name, const void *data, uint32_t len) { return ef_write(name, data, len); }
#else
#include <stdio.h>
#include <string.h>
#ifdef NP_SAVES_PLAT
static const uint8_t *nps_get(const char *name, uint32_t *len) { return plat_load(name, len); }
static bool nps_put(const char *name, const void *data, uint32_t len) { return plat_save(name, data, len); }
static bool nps_del(const char *name) {
  plat_remove(name);
  return true;
}
#else
#ifndef NP_SAVES_DIR
#define NP_SAVES_DIR "build/host-saves"
#endif
static uint8_t nps_read_buf[2][65536];
static int nps_turn;
static FILE *nps_open(const char *name, const char *mode) {
  char p[512];
  snprintf(p, sizeof p, "%s/%s", NP_SAVES_DIR, name);
  return fopen(p, mode);
}
static const uint8_t *nps_get(const char *name, uint32_t *len) {
  FILE *f = nps_open(name, "rb");
  if (!f) return NULL;
  uint8_t *b = nps_read_buf[nps_turn ^= 1];
  *len = (uint32_t)fread(b, 1, sizeof nps_read_buf[0], f);
  fclose(f);
  return b;
}
static bool nps_put(const char *name, const void *data, uint32_t len) {
  FILE *f = nps_open(name, "wb");
  if (!f) return false;
  bool ok = fwrite(data, 1, len, f) == len;
  return fclose(f) == 0 && ok;
}
static bool nps_del(const char *name) {
  char p[512];
  snprintf(p, sizeof p, "%s/%s", NP_SAVES_DIR, name);
  remove(p);
  return true;
}
#endif
static uint8_t nps_edit[65536];
static char nps_edit_name[64];
static uint32_t nps_edit_len;
static uint8_t *nps_size(const char *name, uint32_t len) {
  if (len > sizeof nps_edit) return NULL;
  if (strcmp(nps_edit_name, name)) {
    uint32_t n = 0;
    const uint8_t *d = nps_get(name, &n);
    if (d && n > sizeof nps_edit) return NULL;
    memcpy(nps_edit, d ? d : nps_edit, d ? n : 0);
    nps_edit_len = d ? n : 0;
    snprintf(nps_edit_name, sizeof nps_edit_name, "%s", name);
  }
  if (len > nps_edit_len) memset(nps_edit + nps_edit_len, 0, len - nps_edit_len);
  nps_edit_len = len;
  return nps_edit;
}
static bool nps_done(const char *name) {
  nps_edit_name[0] = 0;
  return nps_put(name, nps_edit, nps_edit_len);
}
#endif


static const char nps_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static uint32_t nps_b64_len(uint32_t n) { return (n + 2) / 3 * 4; }




static void nps_b64_encode(const uint8_t *in, uint32_t n, uint8_t *out) {
  for (uint32_t i = 0; i < n; i += 3, out += 4) {
    uint32_t left = n - i, b = left > 1, c = left > 2;
    uint32_t v = (uint32_t)in[i] << 16 | ((uint32_t)in[i + b] << 8 & (0u - b)) | ((uint32_t)in[i + b + c] & (0u - c));
    out[0] = (uint8_t)nps_b64[v >> 18 & 63];
    out[1] = (uint8_t)nps_b64[v >> 12 & 63];
    out[2] = left > 1 ? (uint8_t)nps_b64[v >> 6 & 63] : '=';
    out[3] = left > 2 ? (uint8_t)nps_b64[v & 63] : '=';
  }
}
static int nps_b64_value(uint8_t c) {
  return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52
       : c == '+' ? 62 : c == '/' ? 63 : -1;
}
typedef np_save_reader nps_reader;

static int32_t nps_b64_size(const uint8_t *s, uint32_t n) {
  if (!n || n % 4) return -1;
  uint32_t pad = (s[n - 1] == '=') + (s[n - 1] == '=' && s[n - 2] == '=');
  for (uint32_t i = 0; i < n - pad; i++)
    if (nps_b64_value(s[i]) < 0) return -1;
  return (int32_t)(n / 4 * 3 - pad);
}
static int nps_next(nps_reader *r) {
  if (r->have < 8) {
    if (!r->left || *r->p == '=') return -1;
    r->bits = r->bits << 6 | (uint32_t)nps_b64_value(*r->p++);
    r->left--;
    r->have += 6;
    if (r->have < 8) return nps_next(r);
  }
  r->have -= 8;
  return (int)(r->bits >> r->have & 255);
}




static uint32_t nps_hash(const uint8_t *p) {
  return ((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16) * 2654435761u >> 16;
}

static uint32_t nps_pack(const uint8_t *in, uint32_t n, uint8_t *out, uint16_t *table) {
  for (int i = 0; i < NP_SAVES_HASH; i++) table[i] = 0xFFFF;
  uint32_t o = 0, flag_at = 0, items = 8, i = 0;
  while (i < n) {
    if (items == 8) {
      flag_at = o++;
      if (out) out[flag_at] = 0;
      items = 0;
    }
    uint32_t len = 0, dist = 0;
    if (i + 3 <= n) {
      uint32_t h = nps_hash(in + i) % NP_SAVES_HASH, cand = table[h];
      table[h] = (uint16_t)i;
      if (cand != 0xFFFF && i - cand <= 4096) {
        uint32_t max = n - i < 18 ? n - i : 18;
        while (len < max && in[cand + len] == in[i + len]) len++;
        dist = i - cand;
      }
    }
    if (len >= 3) {
      if (out) {
        out[o] = (uint8_t)(dist - 1);
        out[o + 1] = (uint8_t)((dist - 1) >> 8 | (len - 3) << 4);
      }
      o += 2;
      for (uint32_t k = 1; k < len && i + k + 3 <= n; k++) table[nps_hash(in + i + k) % NP_SAVES_HASH] = (uint16_t)(i + k);
      i += len;
    } else {
      if (out) {
        out[flag_at] |= (uint8_t)(1 << items);
        out[o] = in[i];
      }
      o++, i++;
    }
    items++;
  }
  return o;
}

static bool nps_unpack(nps_reader *r, uint8_t *out, uint32_t size, uint32_t cap) {
  uint32_t o = 0;
  int flags;
  while (o < size && (flags = nps_next(r)) >= 0)
    for (int b = 0; b < 8 && o < size; b++) {
      int x = nps_next(r);
      if (x < 0) return false;
      if (flags >> b & 1) {
        if (o < cap) out[o] = (uint8_t)x;
        o++;
        continue;
      }
      int y = nps_next(r);
      if (y < 0) return false;
      uint32_t dist = ((uint32_t)x | (uint32_t)(y & 15) << 8) + 1, len = (uint32_t)(y >> 4) + 3;
      if (dist > o || o + len > size) return false;
      if (o >= cap) return true;
      for (uint32_t k = 0; k < len; k++, o++)
        if (o < cap) out[o] = out[o - dist];
    }
  return o == size || o >= cap;
}


static bool nps_same(const uint8_t *a, const char *b, uint32_t n) {
  while (n && *a == (uint8_t)*b) a++, b++, n--;
  return !n;
}

static uint32_t nps_text_end(const uint8_t *t, uint32_t n) {
  uint32_t z = 1;
  while (z < n && t[z]) z++;
  return z;
}


static int32_t nps_line(const uint8_t *t, uint32_t n, const char *name, bool struck, uint32_t *len) {
  uint32_t z = nps_text_end(t, n), nl = nps_strlen(name);
  for (uint32_t p = 1; p < z;) {
    uint32_t e = p;
    while (e < z && t[e] != '\n') e++;
    if (e - p > nl + 2 && t[p] == '#' && (t[p + 1] == '>' || t[p + 1] == '=' || (struck && t[p + 1] == '-')) &&
        nps_same(t + p + 2, name, nl) && t[p + 2 + nl] == ':') {
      *len = (e < z ? e + 1 : e) - p;
      return (int32_t)p;
    }
    p = e + 1;
  }
  return -1;
}


static uint8_t *nps_place(const char *script, const char *name, uint32_t L) {
  uint32_t n = 0, old = 0;
  const uint8_t *t = nps_get(script, &n);
  if (!t || !n) n = 0;
  uint32_t z = n ? nps_text_end(t, n) : 1;
  int32_t at = n ? nps_line(t, n, name, true, &old) : -1;
  uint32_t a = at >= 0 ? (uint32_t)at : z, tail = z - a - old, size = a + L + tail + 1, big = size > n ? size : n;
  if (!n && !L) return NULL;
  uint8_t *s = nps_size(script, big);
  if (!s) return NULL;
  if (!n) s[0] = 0;
  nps_move(s + a + L, s + a + old, tail);
  s[a + L + tail] = 0;

  if (size < big) nps_size(script, size);
  return s + a;
}



static bool nps_write(const char *script, const char *name, const void *data, uint32_t len, bool keep) {
  const uint8_t *d = (const uint8_t *)data;
  uint32_t nl = nps_strlen(name);
  if (!nl || nl > 31 || len > 0xC000) return false;
  if (!len) return keep || np_save_remove(script, name);
  uint16_t table[NP_SAVES_HASH];
  uint32_t packed = len > 12 ? nps_pack(d, len, NULL, table) : len, nd = 0;
  for (uint32_t v = len; nd == 0 || v; v /= 10) nd++;
  bool pack = packed < len && nd + 1 + nps_b64_len(packed) < nps_b64_len(len);
  uint32_t body = pack ? nd + 1 + nps_b64_len(packed) : nps_b64_len(len);
  uint8_t *o = nps_place(script, name, 2 + nl + 1 + body + 1);
  uint32_t m;

  if (!o) return !keep && nps_get(name, &m) && nps_put(name, data, len);
  *o++ = '#', *o++ = pack ? '=' : '>';
  nps_move(o, (const uint8_t *)name, nl), o += nl;
  *o++ = ':';
  if (pack) {
    for (uint32_t v = len, k = nd; k; v /= 10) o[--k] = (uint8_t)('0' + v % 10);
    o += nd;
    *o++ = ':';
    uint32_t b = nps_b64_len(packed);
    nps_pack(d, len, o + b - packed, table);
    nps_b64_encode(o + b - packed, packed, o);
    o += b;
  } else {
    nps_b64_encode(d, len, o);
    o += nps_b64_len(len);
  }
  *o = '\n';
  if (!nps_done(script)) return !keep && nps_get(name, &m) && nps_put(name, data, len);

  return keep || nps_del(name) || nps_put(name, data, len);
}
bool np_save_write(const char *script, const char *name, const void *data, uint32_t len) {
  return nps_write(script, name, data, len, false);
}


static int32_t nps_find(const char *script, const char *name, nps_reader *r, bool *packed, uint32_t *room) {
  uint32_t n, len;
  const uint8_t *t = nps_get(script, &n);
  int32_t at = t ? nps_line(t, n, name, false, &len) : -1;
  if (at < 0) return -1;
  *room = len;
  const uint8_t *s = t + at + 3 + nps_strlen(name), *e = t + at + len;
  while (e > s && (e[-1] == '\n' || e[-1] == '\r')) e--;
  int32_t size = -1;
  *packed = t[at + 1] == '=';
  if (*packed) {
    uint32_t v = 0;
    while (s < e && *s >= '0' && *s <= '9' && v < 0x10000) v = v * 10 + (uint32_t)(*s++ - '0');
    if (s == e || *s++ != ':' || !v || v >= 0x10000 || nps_b64_size(s, (uint32_t)(e - s)) < 0) return -1;
    size = (int32_t)v;
  } else {
    size = nps_b64_size(s, (uint32_t)(e - s));
  }
  *r = (nps_reader){s, (uint32_t)(e - s), 0, 0};
  return size;
}

int32_t np_save_load(const char *script, const char *name, void *out, uint32_t cap, np_save_ok *ok) {
  uint32_t n;
  const uint8_t *f = nps_get(name, &n);
  if (f) {
    nps_move((uint8_t *)out, f, n < cap ? n : cap);
    if (!ok || (n <= cap && ok(out, n))) {
      if (n <= cap) np_save_write(script, name, out, n);
      return (int32_t)n;
    }
  }
  nps_reader r;
  bool packed;
  uint32_t room;
  int32_t size = nps_find(script, name, &r, &packed, &room);
  if (size < 0) return -1;
  uint8_t *o = (uint8_t *)out;
  if (packed) {
    if (!nps_unpack(&r, o, (uint32_t)size, cap)) return -1;
  } else {
    for (int32_t i = 0; i < size && (uint32_t)i < cap; i++) o[i] = (uint8_t)nps_next(&r);
  }
  return !ok || ((uint32_t)size <= cap && ok(out, (uint32_t)size)) ? size : -1;
}
int32_t np_save_read(const char *script, const char *name, void *out, uint32_t cap) {
  return np_save_load(script, name, out, cap, 0);
}

uint8_t *np_save_place(const char *script, const char *name, uint32_t len) {
  uint32_t nl = nps_strlen(name), b = nps_b64_len(len);
  if (!nl || nl > 31 || !len || len > 0xC000) return NULL;
  uint8_t *o = nps_place(script, name, 2 + nl + 1 + b + 1);
  if (!o) return NULL;
  o[0] = '#', o[1] = '>';
  nps_move(o + 2, (const uint8_t *)name, nl);
  o[2 + nl] = ':', o[3 + nl + b] = '\n';
  return o + 3 + nl + b - len;
}
bool np_save_placed(const char *script, const char *name, uint8_t *at, uint32_t len) {
  nps_b64_encode(at, len, at + len - nps_b64_len(len));
  return nps_done(script) && nps_del(name);
}
bool np_save_open(const char *script, const char *name, np_save_reader *r, uint32_t *size) {
  bool packed;
  uint32_t room;
  int32_t n = nps_find(script, name, r, &packed, &room);
  if (n < 0 || packed) return false;
  *size = (uint32_t)n;
  return true;
}
uint32_t np_save_next(np_save_reader *r, void *out, uint32_t n) {
  uint32_t i = 0;
  for (int x; i < n && (x = nps_next(r)) >= 0; i++) ((uint8_t *)out)[i] = (uint8_t)x;
  return i;
}
bool np_save_take(const char *script, const char *name) {
  uint32_t n, m;
  const uint8_t *f = nps_get(name, &n);
  uint8_t *at = f ? np_save_place(script, name, n) : NULL;
  if (!at || !(f = nps_get(name, &m)) || m != n) return false;
  nps_move(at, f, n);
  return np_save_placed(script, name, at, n);
}


static bool nps_tidy(const char *script) {
  uint32_t n;
  const uint8_t *t = nps_get(script, &n);
  if (!t) return true;
  uint32_t z = nps_text_end(t, n), p = 1;
  while (p < z && !(p + 1 < z && t[p] == '#' && (t[p + 1] == '>' || t[p + 1] == '='))) {
    while (p < z && t[p] != '\n') p++;
    p++;
  }
  return p < z || nps_del(script);
}

bool np_save_remove(const char *script, const char *name) {
  uint32_t n, len;
  const uint8_t *t;
  while ((t = nps_get(script, &n)) && nps_line(t, n, name, true, &len) >= 0)
    if (!nps_place(script, name, 0) || !nps_done(script)) return false;
  bool gone = nps_del(name);
  return nps_tidy(script) && gone;
}


typedef bool nps_pick(const uint8_t *line, uint32_t len, const char *arg);
static bool nps_cut(const char *script, nps_pick *drop, const char *arg) {
  uint32_t n, z, w = 1;
  const uint8_t *t = nps_get(script, &n);
  bool any = false;
  if (!t) return true;
  z = nps_text_end(t, n);
  for (uint32_t p = 1, e; p < z; p = e + 1) {
    for (e = p; e < z && t[e] != '\n'; e++) {}
    any |= drop(t + p, e - p, arg);
  }
  uint8_t *s = any ? nps_size(script, n) : NULL;
  bool done = !any;
  if (s) {
    for (uint32_t p = 1, e; p < z; p = e) {
      for (e = p; e < z && s[e] != '\n'; e++) {}
      bool cut = drop(s + p, e - p, arg);
      e += e < z;
      if (cut) continue;
      nps_move(s + w, s + p, e - p);
      w += e - p;
    }
    s[w] = 0;
    nps_size(script, w + 1);
    done = nps_done(script);
  }
  return done && nps_tidy(script);
}
static bool nps_struck(const uint8_t *l, uint32_t len, const char *arg) {
  (void)arg;
  return len > 1 && l[0] == '#' && l[1] == '-';
}
static bool nps_starts(const uint8_t *l, uint32_t len, const char *prefix) {
  uint32_t pl = nps_strlen(prefix);
  return len > pl + 2 && l[0] == '#' && (l[1] == '>' || l[1] == '=' || l[1] == '-') && nps_same(l + 2, prefix, pl);
}
bool np_save_drop_lines(const char *script, const char *prefix) { return nps_cut(script, nps_starts, prefix); }
bool np_save_drop_struck(const char *script) { return nps_cut(script, nps_struck, NULL); }

uint32_t np_save_room(const char *script, const char *name) {
  uint32_t n;
  if (nps_get(name, &n)) return n;
  nps_reader r;
  bool packed;
  uint32_t room = 0;
  return nps_find(script, name, &r, &packed, &room) >= 0 ? room : 0;
}
#ifdef NP_SAVES_PLAT

__attribute__((unused)) static bool np_save_damage(const char *script, const char *name) {
  uint32_t n, len;
  uint8_t *t = (uint8_t *)nps_get(script, &n);
  int32_t at = t ? nps_line(t, n, name, false, &len) : -1;
  if (at < 0 || len < 4) return false;
  t[(uint32_t)at + len - 1 - (t[(uint32_t)at + len - 1] == '\n')] = '!';
  return true;
}
#endif
#endif
