#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <psxspu.h>
#include <hwregs_c.h>
#include "audio.h"

#define AUDIO_START 0x1010
#define SFX_RATE 22050
#define SFX_CHANNELS 7

typedef struct { const uint8_t *data; uint32_t len; } AudioClip;
extern const uint8_t audio_music[];
extern const uint32_t audio_music_len;
extern const uint32_t audio_music_rate;
extern const AudioClip audio_sfx_table[];
extern const uint32_t audio_sfx_count;

static uint32_t music_addr;
static uint32_t sfx_addr[SFX_COUNT];
static uint32_t silent_addr;
static uint32_t next_addr;
static bool audio_ok;
static bool music_on;
static int next_ch;
static uint8_t vol_master = 3, vol_music = 3, vol_sfx = 3;

static uint16_t linear_vol(uint8_t v) {
  static const uint16_t tab[5] = {0, 0x1000, 0x2000, 0x3000, 0x3FFF};
  return tab[v > 4 ? 4 : v];
}
static uint16_t mix_vol(uint8_t a, uint8_t b) {
  return (uint16_t)(((uint32_t)linear_vol(a) * linear_vol(b)) / 0x3FFF);
}
static uint16_t music_vol(void) { return mix_vol(vol_master, vol_music); }
static uint16_t sfx_vol(void) { return mix_vol(vol_master, vol_sfx); }

static void key_on(uint32_t mask) {
  SPU_KEY_ON1 = (uint16_t)mask;
  SPU_KEY_ON2 = (uint16_t)(mask >> 16);
}
static void key_off(uint32_t mask) {
  SPU_KEY_OFF1 = (uint16_t)mask;
  SPU_KEY_OFF2 = (uint16_t)(mask >> 16);
}

static uint32_t upload_clip(const uint8_t *data, uint32_t len) {
  uint32_t addr = next_addr;
  uint32_t size = (len + 63u) & ~63u;
  if (size < 64u) size = 64u;
  SpuSetTransferStartAddr(addr);
  SpuWrite((const uint32_t *)data, size);
  SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
  while (DMA_CHCR(4) & 0x01000000u) {
  }
  SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
  next_addr = addr + size;
  return addr;
}

void audio_init(void) {
  SpuInit();
  key_off(0x00ffffffu);
  SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
  next_addr = AUDIO_START;
  music_addr = upload_clip(audio_music, audio_music_len);
  for (uint32_t i = 0; i < audio_sfx_count && i < SFX_COUNT; i++)
    sfx_addr[i] = upload_clip(audio_sfx_table[i].data, audio_sfx_table[i].len);
  {
    static const uint8_t silent[64] __attribute__((aligned(4))) = {0};
    silent_addr = upload_clip(silent, sizeof silent);
  }
  audio_ok = true;
  music_on = false;
  next_ch = 1;
}

void audio_menu(bool on) {
  if (!audio_ok || on == music_on) return;
  if (on) {
    key_off(1u);
    SPU_CH_LOOP_ADDR(0) = getSPUAddr(music_addr);
    SPU_CH_ADDR(0) = getSPUAddr(music_addr);
    SPU_CH_FREQ(0) = getSPUSampleRate(audio_music_rate);
    SPU_CH_VOL_L(0) = music_vol();
    SPU_CH_VOL_R(0) = music_vol();
    SPU_CH_ADSR1(0) = 0x00ff;
    SPU_CH_ADSR2(0) = 0x0000;
    key_on(1u);
    music_on = true;
  } else {
    key_off(1u);
    music_on = false;
  }
}

void audio_set_volumes(int master, int music, int sfx) {
  if (master < 0) master = 0;
  if (master > 4) master = 4;
  if (music < 0) music = 0;
  if (music > 4) music = 4;
  if (sfx < 0) sfx = 0;
  if (sfx > 4) sfx = 4;
  vol_master = (uint8_t)master;
  vol_music = (uint8_t)music;
  vol_sfx = (uint8_t)sfx;
  if (!audio_ok) return;
  SPU_CH_VOL_L(0) = music_vol();
  SPU_CH_VOL_R(0) = music_vol();
  for (int ch = 1; ch <= SFX_CHANNELS; ch++) {
    SPU_CH_VOL_L(ch) = sfx_vol();
    SPU_CH_VOL_R(ch) = sfx_vol();
  }
}

void sfx_play(int id) {
  if (!audio_ok || id < 0 || id >= SFX_COUNT || id >= (int)audio_sfx_count) return;
  if (!vol_master || !vol_sfx) return;
  int ch = next_ch;
  next_ch = 1 + (next_ch % SFX_CHANNELS);
  uint32_t mask = 1u << ch;
  key_off(mask);
  SPU_CH_LOOP_ADDR(ch) = getSPUAddr(silent_addr);
  SPU_CH_ADDR(ch) = getSPUAddr(sfx_addr[id]);
  SPU_CH_FREQ(ch) = getSPUSampleRate(SFX_RATE);
  SPU_CH_VOL_L(ch) = sfx_vol();
  SPU_CH_VOL_R(ch) = sfx_vol();
  SPU_CH_ADSR1(ch) = 0x00ff;
  SPU_CH_ADSR2(ch) = 0x0000;
  key_on(mask);
}
