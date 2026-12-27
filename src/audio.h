#ifndef TM_AUDIO_H
#define TM_AUDIO_H
#include <stdbool.h>

enum {
  SFX_MOVE, SFX_OK, SFX_JUMP, SFX_DOT, SFX_COIN, SFX_SHIELD, SFX_POWER,
  SFX_FREEZE, SFX_BUY, SFX_FAIL, SFX_DEATH, SFX_WIN, SFX_REVIVE, SFX_TICK,
  SFX_LAND, SFX_SPIKE_ATTACK, SFX_SPIKE_OFF, SFX_COUNT
};

void audio_init(void);
void audio_menu(bool on);
void audio_set_volumes(int master, int music, int sfx);
void sfx_play(int id);
#endif
