#ifndef TM_AUDIO_H
#define TM_AUDIO_H
#include <stdbool.h>
#include <stdint.h>

enum {
  SFX_MOVE, SFX_OK, SFX_POPUP, SFX_JUMP, SFX_DOT, SFX_COIN, SFX_SHIELD,
  SFX_FREEZE, SFX_MAGNET, SFX_ADDICT, SFX_POWER_OFF, SFX_DEATH, SFX_REVIVE,
  SFX_TICK, SFX_LAND, SFX_SPIKE_ATTACK, SFX_SPIKE_OFF,
  SFX_UPGRADE, SFX_UNLOCK, SFX_WHEEL_START, SFX_WHEEL_STOP,
  SFX_ZONE, SFX_ZONE_LAND,
  SFX_START, SFX_BAT, SFX_CANNON, SFX_FISH_ATTACK, SFX_FISH_OFF,
  SFX_MONKEY_IN, SFX_MONKEY_OUT, SFX_MONKEY_ROCK, SFX_SNAKE_MOVE,
  SFX_SNAKE_PRESTART, SFX_SNAKE_START, SFX_PLATFORM, SFX_TRAMPOLIN,
  SFX_COUNT
};

typedef struct { const uint8_t *data; uint32_t len; uint32_t rate; } AudioClip;

void audio_init(void);
void audio_menu(bool on);
void audio_set_volumes(int master, int music, int sfx);
void sfx_play(int id);
#endif
