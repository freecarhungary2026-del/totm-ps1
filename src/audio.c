#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <psxspu.h>
#include <hwregs_c.h>
#include "audio.h"

#define AUDIO_START 0x1010
#define SFX_CHANNELS 7

extern const uint8_t audio_music[];
extern const uint32_t audio_music_len;
extern const uint32_t audio_music_rate;
extern const AudioClip audio_sfx_table[];
extern const uint32_t audio_sfx_count;

static uint32_t music_addr;
static uint32_t run_capacity;
static uint32_t sfx_addr[SFX_COUNT];
static uint32_t silent_addr;
static uint32_t next_addr;
static bool audio_ok;
static bool music_on;
static bool run_loaded;
static int next_ch;
static int channel_clip[SFX_CHANNELS + 1];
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

static uint32_t clip_size(uint32_t len) {
  uint32_t size = (len + 63u) & ~63u;
  return size < 64u ? 64u : size;
}

static void upload_at(uint32_t addr, const uint8_t *data, uint32_t len) {
  SpuSetTransferStartAddr(addr);
  SpuWrite((const uint32_t *)data, clip_size(len));
  SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
  while (DMA_CHCR(4) & 0x01000000u) {
  }
  SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
}

static uint32_t upload_clip(const uint8_t *data, uint32_t len) {
  uint32_t addr = next_addr;
  upload_at(addr, data, len);
  next_addr = addr + clip_size(len);
  return addr;
}

static bool run_sfx(int id) { return id >= SFX_ZONE; }

static void stop_run_channels(void) {
  for (int ch = 1; ch <= SFX_CHANNELS; ch++) {
    if (channel_clip[ch] < SFX_ZONE) continue;
    key_off(1u << ch);
    channel_clip[ch] = -1;
  }
}

static void prepare_run(void) {
  if (run_loaded) return;
  key_off(1u);
  music_on = false;
  for (int ch = 1; ch <= SFX_CHANNELS; ch++) key_off(1u << ch), channel_clip[ch] = -1;
  for (uint32_t i = 0; i < audio_sfx_count && i < SFX_COUNT; i++)
    if (run_sfx((int)i))
      upload_at(sfx_addr[i], audio_sfx_table[i].data, audio_sfx_table[i].len);
  run_loaded = true;
}

void audio_init(void) {
  SpuInit();
  key_off(0x00ffffffu);
  SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
  next_addr = AUDIO_START;
  music_addr = upload_clip(audio_music, audio_music_len);
  run_capacity = clip_size(audio_music_len);
  uint32_t run_next = AUDIO_START;
  for (uint32_t i = 0; i < audio_sfx_count && i < SFX_COUNT; i++) {
    if (run_sfx((int)i)) {
      sfx_addr[i] = run_next;
      run_next += clip_size(audio_sfx_table[i].len);
      continue;
    }
    uint32_t j = 0;
    while (j < i && (run_sfx((int)j) || audio_sfx_table[j].data != audio_sfx_table[i].data)) j++;
    sfx_addr[i] = j < i ? sfx_addr[j] : upload_clip(audio_sfx_table[i].data, audio_sfx_table[i].len);
  }
  if (run_next - AUDIO_START > run_capacity) run_capacity = 0;
  {
    static const uint8_t silent[64] __attribute__((aligned(4))) = {0};
    silent_addr = upload_clip(silent, sizeof silent);
  }
  audio_ok = true;
  music_on = false;
  run_loaded = false;
  next_ch = 1;
  for (int ch = 0; ch <= SFX_CHANNELS; ch++) channel_clip[ch] = -1;
}

void audio_menu(bool on) {
  if (!audio_ok) return;
  if (on) {
    if (run_loaded) {
      stop_run_channels();
      upload_at(music_addr, audio_music, audio_music_len);
      run_loaded = false;
    }
    if (music_on) return;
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
    if (!run_loaded) prepare_run();
    else if (music_on) key_off(1u), music_on = false;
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
  if (run_sfx(id) && !run_loaded) prepare_run();
  int ch = next_ch;
  next_ch = 1 + (next_ch % SFX_CHANNELS);
  uint32_t mask = 1u << ch;
  key_off(mask);
  channel_clip[ch] = id;
  SPU_CH_LOOP_ADDR(ch) = getSPUAddr(silent_addr);
  SPU_CH_ADDR(ch) = getSPUAddr(sfx_addr[id]);
  SPU_CH_FREQ(ch) = getSPUSampleRate(audio_sfx_table[id].rate);
  SPU_CH_VOL_L(ch) = sfx_vol();
  SPU_CH_VOL_R(ch) = sfx_vol();
  SPU_CH_ADSR1(ch) = 0x00ff;
  SPU_CH_ADSR2(ch) = 0x0000;
  key_on(mask);
}
