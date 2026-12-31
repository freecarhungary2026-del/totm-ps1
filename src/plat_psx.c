#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <psxgpu.h>
#include <psxpad.h>
#include <psxapi.h>
#include "gfx.h"
#include "audio.h"
#include "plat.h"

#define PAD_MAX 34
static uint8_t pad_buf[2][PAD_MAX] __attribute__((aligned(4)));

#define CARD_SIZE 8192
#define CARD_DATA_OFF 0x108
#define CARD_DATA_MAX (CARD_SIZE - CARD_DATA_OFF)
#define CARD_CREATE_MODE (0x0003u | 0x0200u | (1u << 16))
#define CARD_OPEN_MODE 0x0003u
#define CARD_READ_MODE 0x0001u

static const char *const card_paths[2] = {"bu00:TOMBOMASK.SAV", "bu10:TOMBOMASK.SAV"};
static uint8_t card_buf[CARD_SIZE] __attribute__((aligned(4)));
static uint8_t card_new[CARD_SIZE] __attribute__((aligned(4)));
static uint8_t save_buf[4096] __attribute__((aligned(4)));
static uint8_t ram_card[CARD_SIZE] __attribute__((aligned(4)));
static uint32_t save_len;
static bool card_valid;
static bool card_ready;
static bool ram_valid;

static const uint8_t card_icon[128] = {
  0x00, 0x00, 0x33, 0x33, 0x33, 0x33, 0x30, 0x00,
  0x00, 0x03, 0x11, 0x11, 0x11, 0x11, 0x33, 0x00,
  0x00, 0x31, 0x11, 0x22, 0x22, 0x11, 0x13, 0x00,
  0x03, 0x11, 0x11, 0x22, 0x22, 0x21, 0x11, 0x30,
  0x03, 0x11, 0x11, 0x22, 0x22, 0x21, 0x11, 0x30,
  0x31, 0x11, 0x11, 0x22, 0x22, 0x21, 0x11, 0x13,
  0x31, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x13,
  0x31, 0x14, 0x22, 0x11, 0x11, 0x12, 0x24, 0x13,
  0x31, 0x14, 0x22, 0x11, 0x11, 0x12, 0x24, 0x13,
  0x31, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x13,
  0x03, 0x11, 0x11, 0x22, 0x22, 0x21, 0x11, 0x30,
  0x03, 0x11, 0x12, 0x22, 0x22, 0x22, 0x11, 0x30,
  0x00, 0x31, 0x11, 0x22, 0x22, 0x21, 0x13, 0x00,
  0x00, 0x03, 0x11, 0x11, 0x11, 0x11, 0x30, 0x00,
  0x00, 0x00, 0x33, 0x33, 0x33, 0x33, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static void card_build_header(uint8_t *b) {
  static const uint16_t palette[16] = {
    0x0000, 0x92FF, 0x8A1F, 0x8442, 0xFFFF, 0x909F, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000
  };
  static const char title[] = "Tomb of the Mask";
  b[0] = 'S', b[1] = 'C', b[2] = 0x11, b[3] = 0x01;
  memcpy(b + 4, title, sizeof title - 1);
  memcpy(b + 0x60, palette, sizeof palette);
  memcpy(b + 0x80, card_icon, sizeof card_icon);
}

static bool card_read_all(uint8_t *dst) {
  for (int i = 0; i < 2; i++) {
    int fd = open(card_paths[i], CARD_READ_MODE);
    if (fd < 0) continue;
    bool ok = read(fd, dst, CARD_SIZE) == CARD_SIZE;
    close(fd);
    if (ok) return true;
  }
  return false;
}

static bool card_write_all(const uint8_t *src) {
  for (int i = 0; i < 2; i++) {
    int fd = open(card_paths[i], CARD_OPEN_MODE);
    if (fd < 0) fd = open(card_paths[i], CARD_CREATE_MODE);
    if (fd < 0) continue;
    bool ok = write(fd, src, CARD_SIZE) == CARD_SIZE;
    close(fd);
    if (ok) return true;
  }
  return false;
}

static uint32_t rng = 0x9E3779B9u;

static uint32_t millis_from_vbl(uint32_t v) {
  static const uint8_t rest[3] = {0, 17, 34};
  return (v / 3u) * 50u + rest[v % 3u];
}

void plat_begin(void) {
  ResetGraph(0);
  SetVideoMode(MODE_NTSC);
  gfx_init();
  audio_init();
  InitCARD(1);
  StartCARD();
  _bu_init();
  card_ready = true;
  InitPAD(pad_buf[0], PAD_MAX, pad_buf[1], PAD_MAX);
  StartPAD();
  ChangeClearPAD(0);
  rng ^= (uint32_t)VSync(-1) * 2654435761u;
  if (!rng) rng = 0x6C8E9CF5u;
}

uint32_t plat_millis(void) {
  return millis_from_vbl((uint32_t)VSync(-1));
}

void plat_sleep(uint32_t ms) {
  if (ms == 0) return;
  VSync(0);
}

uint32_t plat_keys(void) {
  const PADTYPE *pad = (const PADTYPE *)&pad_buf[0][0];
  uint32_t k = 0;
  if (pad->stat == 0 && (pad->type == 0x4 || pad->type == 0x5 || pad->type == 0x7)) {
    uint16_t b = pad->btn;
    if (!(b & PAD_UP)) k |= K_UP;
    if (!(b & PAD_DOWN)) k |= K_DOWN;
    if (!(b & PAD_LEFT)) k |= K_LEFT;
    if (!(b & PAD_RIGHT)) k |= K_RIGHT;
    if (!(b & PAD_CROSS)) k |= K_OK;
    if (!(b & PAD_CIRCLE)) k |= K_BACK;
    if (!(b & PAD_START)) k |= K_START;
    if (!(b & PAD_SELECT)) k |= K_SELECT;
  }
  return k;
}

void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  (void)x; (void)y; (void)w; (void)h; (void)px;
  gfx_present();
}

static bool card_payload(const uint8_t *src, uint32_t *n) {
  if (src[0] != 'S' || src[1] != 'C' || memcmp(src + 0x100, "TMSV", 4) != 0) return false;
  uint32_t len = (uint32_t)src[CARD_DATA_OFF - 4] | ((uint32_t)src[CARD_DATA_OFF - 3] << 8) |
                 ((uint32_t)src[CARD_DATA_OFF - 2] << 16) | ((uint32_t)src[CARD_DATA_OFF - 1] << 24);
  if (!len || len > CARD_DATA_MAX || len > sizeof save_buf) return false;
  *n = len;
  return true;
}

static const uint8_t *load_from(const uint8_t *src, uint32_t *len) {
  uint32_t n;
  if (!card_payload(src, &n)) return 0;
  memcpy(save_buf, src + CARD_DATA_OFF, n);
  save_len = n;
  if (len) *len = n;
  return save_buf;
}

bool plat_save(const char *name, const void *data, uint32_t len) {
  (void)name;
  if (len > sizeof save_buf || len > CARD_DATA_MAX) return false;
  memcpy(save_buf, data, len);
  save_len = len;
  memset(card_new, 0, sizeof card_new);
  card_build_header(card_new);
  card_new[0x100] = 'T', card_new[0x101] = 'M', card_new[0x102] = 'S', card_new[0x103] = 'V';
  card_new[CARD_DATA_OFF - 4] = (uint8_t)(len);
  card_new[CARD_DATA_OFF - 3] = (uint8_t)(len >> 8);
  card_new[CARD_DATA_OFF - 2] = (uint8_t)(len >> 16);
  card_new[CARD_DATA_OFF - 1] = (uint8_t)(len >> 24);
  memcpy(card_new + CARD_DATA_OFF, save_buf, len);
  memcpy(ram_card, card_new, sizeof ram_card);
  ram_valid = true;
  if (card_ready) {
    if (card_valid && memcmp(card_new, card_buf, sizeof card_buf) == 0) return true;
    if (card_write_all(card_new)) {
      memcpy(card_buf, card_new, sizeof card_buf);
      card_valid = true;
      return true;
    }
  }
  return true;
}

const uint8_t *plat_load(const char *name, uint32_t *len) {
  (void)name;
  if (card_ready && card_read_all(card_buf)) {
    card_valid = true;
    if (card_payload(card_buf, &save_len)) {
      memcpy(ram_card, card_buf, sizeof ram_card);
      ram_valid = true;
      const uint8_t *p = load_from(card_buf, len);
      if (p) return p;
    }
  }
  if (ram_valid) return load_from(ram_card, len);
  return 0;
}

uint32_t plat_random(void) {
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng ? rng : (rng = 0x6C8E9CF5u);
}

int plat_end(void) {
  return 0;
}
