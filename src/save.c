

#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "save.h"

uint32_t tm_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool tm_file_ok(const tm_file *f) {
  if (f->magic != TM_MAGIC || f->version != TM_VERSION || f->size != sizeof *f) return false;
  if (f->sum != tm_sum(f, offsetof(tm_file, sum))) return false;
  return tm_progress_ok(&f->p);
}

static tm_file file;


typedef struct {
  uint32_t coins, best, xp;
  uint32_t chest_wait;
  uint8_t stars[200];
  uint8_t dots_paid[25];
  uint8_t reached;
  uint8_t mask, shields, upgrades[4];
  uint16_t masks;
  uint8_t mission_type[3], mission_index[3];
  uint32_t mission_progress[3];
  uint8_t missions_done[8];
  uint16_t wheel_plays;
  uint8_t chest_free, max_zone, guide, spare[3];
} tm_progress_v1;
typedef struct {
  uint32_t magic;
  uint16_t version, size;
  tm_progress_v1 p;
  uint32_t sum;
} tm_file_v1;


typedef struct {
  uint32_t coins, best, xp;
  uint32_t chest_wait;
  uint8_t stars[200];
  uint8_t dots_paid[25];
  uint8_t reached;
  uint8_t mask, shields, upgrades[4];
  uint16_t masks;
  uint8_t mission_type[3], mission_index[3];
  uint32_t mission_progress[3];
  uint8_t missions_done[8];
  uint16_t wheel_plays;
  uint8_t chest_free, max_zone, guide;
  uint8_t vol_master, vol_music, vol_sfx, custom_count;
  tm_custom_stage custom[TM_CUSTOM_MAX];
} tm_progress_v2;
typedef struct {
  uint32_t magic;
  uint16_t version, size;
  tm_progress_v2 p;
  uint32_t sum;
} tm_file_v2;

typedef struct {
  uint32_t coins, best, xp;
  uint32_t chest_wait;
  uint8_t stars[200];
  uint8_t dots_paid[25];
  uint8_t reached;
  uint8_t mask, shields, upgrades[4];
  uint32_t masks;
  uint8_t mission_type[3], mission_index[3];
  uint32_t mission_progress[3];
  uint8_t missions_done[8];
  uint16_t wheel_plays;
  uint8_t chest_free, max_zone, guide;
  uint8_t vol_master, vol_music, vol_sfx, custom_count;
  tm_custom_stage custom[TM_CUSTOM_MAX];
} tm_progress_v3;
typedef struct {
  uint32_t magic;
  uint16_t version, size;
  tm_progress_v3 p;
  uint32_t sum;
} tm_file_v3;

typedef struct {
  uint32_t coins, best, xp;
  uint32_t chest_wait;
  uint8_t stars[1000];
  uint8_t dots_paid[125];
  uint16_t reached;
  uint8_t mask, shields, upgrades[4];
  uint32_t masks;
  uint8_t mission_type[3], mission_index[3];
  uint32_t mission_progress[3];
  uint8_t missions_done[8];
  uint16_t wheel_plays;
  uint8_t chest_free, max_zone, guide;
  uint8_t vol_master, vol_music, vol_sfx, custom_count;
  tm_custom_stage custom[TM_CUSTOM_MAX];
} tm_progress_v4;
typedef struct {
  uint32_t magic;
  uint16_t version, size;
  tm_progress_v4 p;
  uint32_t sum;
} tm_file_v4;

static bool old_chest_wait(tm_progress *p) {
  if (p->chest_wait > TM_LEGACY_CHEST_WAIT) return false;
  if (p->chest_wait > TM_CHEST_WAIT) p->chest_wait = TM_CHEST_WAIT;
  return true;
}

static void convert_v1(tm_progress *p, const tm_progress_v1 *o) {
  tm_new_progress(p);
  p->coins = o->coins, p->best = o->best, p->xp = o->xp, p->chest_wait = o->chest_wait;
  memcpy(p->stars, o->stars, sizeof o->stars);
  memcpy(p->dots_paid, o->dots_paid, sizeof o->dots_paid);
  p->reached = o->reached, p->mask = o->mask, p->shields = o->shields;
  memcpy(p->upgrades, o->upgrades, sizeof p->upgrades);
  p->masks = o->masks;
  memcpy(p->mission_type, o->mission_type, sizeof p->mission_type);
  memcpy(p->mission_index, o->mission_index, sizeof p->mission_index);
  memcpy(p->mission_progress, o->mission_progress, sizeof p->mission_progress);
  memcpy(p->missions_done, o->missions_done, sizeof p->missions_done);
  p->wheel_plays = o->wheel_plays;
  p->chest_free = o->chest_free, p->max_zone = o->max_zone, p->guide = o->guide;
}

static void convert_v2(tm_progress *p, const tm_progress_v2 *o) {
  tm_new_progress(p);
  p->coins = o->coins, p->best = o->best, p->xp = o->xp, p->chest_wait = o->chest_wait;
  memcpy(p->stars, o->stars, sizeof o->stars);
  memcpy(p->dots_paid, o->dots_paid, sizeof o->dots_paid);
  p->reached = o->reached, p->mask = o->mask, p->shields = o->shields;
  memcpy(p->upgrades, o->upgrades, sizeof p->upgrades);
  p->masks = o->masks;
  memcpy(p->mission_type, o->mission_type, sizeof p->mission_type);
  memcpy(p->mission_index, o->mission_index, sizeof p->mission_index);
  memcpy(p->mission_progress, o->mission_progress, sizeof p->mission_progress);
  memcpy(p->missions_done, o->missions_done, sizeof p->missions_done);
  p->wheel_plays = o->wheel_plays;
  p->chest_free = o->chest_free, p->max_zone = o->max_zone, p->guide = o->guide;
  p->vol_master = o->vol_master, p->vol_music = o->vol_music, p->vol_sfx = o->vol_sfx;
  p->custom_count = o->custom_count;
  memcpy(p->custom, o->custom, sizeof p->custom);
}

static void convert_v3(tm_progress *p, const tm_progress_v3 *o) {
  tm_new_progress(p);
  p->coins = o->coins, p->best = o->best, p->xp = o->xp, p->chest_wait = o->chest_wait;
  memcpy(p->stars, o->stars, sizeof o->stars);
  memcpy(p->dots_paid, o->dots_paid, sizeof o->dots_paid);
  p->reached = o->reached, p->mask = o->mask, p->shields = o->shields;
  memcpy(p->upgrades, o->upgrades, sizeof p->upgrades);
  p->masks = o->masks;
  memcpy(p->mission_type, o->mission_type, sizeof p->mission_type);
  memcpy(p->mission_index, o->mission_index, sizeof p->mission_index);
  memcpy(p->mission_progress, o->mission_progress, sizeof p->mission_progress);
  memcpy(p->missions_done, o->missions_done, sizeof p->missions_done);
  p->wheel_plays = o->wheel_plays;
  p->chest_free = o->chest_free, p->max_zone = o->max_zone, p->guide = o->guide;
  p->vol_master = o->vol_master, p->vol_music = o->vol_music, p->vol_sfx = o->vol_sfx;
  p->custom_count = o->custom_count;
  memcpy(p->custom, o->custom, sizeof p->custom);
}

static void convert_v4(tm_progress *p, const tm_progress_v4 *o) {
  tm_new_progress(p);
  p->coins = o->coins, p->best = o->best, p->xp = o->xp, p->chest_wait = o->chest_wait;
  memcpy(p->stars, o->stars, sizeof p->stars);
  memcpy(p->dots_paid, o->dots_paid, sizeof p->dots_paid);
  p->reached = o->reached >= TM_LEVELS ? (uint16_t)(TM_LEVELS - 1) : o->reached;
  p->mask = o->mask, p->shields = o->shields;
  memcpy(p->upgrades, o->upgrades, sizeof p->upgrades);
  p->masks = o->masks;
  memcpy(p->mission_type, o->mission_type, sizeof p->mission_type);
  memcpy(p->mission_index, o->mission_index, sizeof p->mission_index);
  memcpy(p->mission_progress, o->mission_progress, sizeof p->mission_progress);
  memcpy(p->missions_done, o->missions_done, sizeof p->missions_done);
  p->wheel_plays = o->wheel_plays;
  p->chest_free = o->chest_free, p->max_zone = o->max_zone, p->guide = o->guide;
  p->vol_master = o->vol_master, p->vol_music = o->vol_music, p->vol_sfx = o->vol_sfx;
  p->custom_count = o->custom_count;
  memcpy(p->custom, o->custom, sizeof p->custom);
}

static bool legacy_load(const uint8_t *data, uint32_t len, tm_progress *p) {
  uint32_t magic = 0;
  uint16_t version = 0;
  if (len < 8) return false;
  memcpy(&magic, data, 4);
  memcpy(&version, data + 4, 2);
  if (magic != TM_MAGIC) return false;
  if (version == 1 && len == sizeof(tm_file_v1)) {
    tm_file_v1 old;
    memcpy(&old, data, sizeof old);
    if (old.size != sizeof old || old.sum != tm_sum(&old, offsetof(tm_file_v1, sum))) return false;
    convert_v1(p, &old.p);
    return old_chest_wait(p) && tm_progress_ok(p);
  }
  if (version == 2 && len == sizeof(tm_file_v2)) {
    tm_file_v2 old;
    memcpy(&old, data, sizeof old);
    if (old.size != sizeof old || old.sum != tm_sum(&old, offsetof(tm_file_v2, sum))) return false;
    convert_v2(p, &old.p);
    return old_chest_wait(p) && tm_progress_ok(p);
  }
  if (version == 3 && len == sizeof(tm_file_v3)) {
    tm_file_v3 old;
    memcpy(&old, data, sizeof old);
    if (old.size != sizeof old || old.sum != tm_sum(&old, offsetof(tm_file_v3, sum))) return false;
    convert_v3(p, &old.p);
    return old_chest_wait(p) && tm_progress_ok(p);
  }
  if (version == 4 && len == sizeof(tm_file_v4)) {
    tm_file_v4 old;
    memcpy(&old, data, sizeof old);
    if (old.size != sizeof old || old.sum != tm_sum(&old, offsetof(tm_file_v4, sum))) return false;
    convert_v4(p, &old.p);
    return old_chest_wait(p) && tm_progress_ok(p);
  }
  return false;
}

bool save_load(tm_progress *p) {
  uint32_t len = 0;
  const uint8_t *data = plat_load(TM_SAVE_NAME, &len);
  if (!data) {
    tm_new_progress(p);
    return false;
  }
  if (len != sizeof file) {
    if (legacy_load(data, len, p)) return true;
    tm_new_progress(p);
    return false;
  }
  memcpy(&file, data, sizeof file);
  if (!tm_file_ok(&file)) {
    if (legacy_load(data, len, p)) return true;
    tm_new_progress(p);
    return false;
  }
  *p = file.p;
  return true;
}

bool save_write(const tm_progress *p) {
  memset(&file, 0, sizeof file);
  file.magic = TM_MAGIC, file.version = TM_VERSION, file.size = sizeof file;
  file.p = *p;
  file.sum = tm_sum(&file, offsetof(tm_file, sum));
  return plat_save(TM_SAVE_NAME, &file, sizeof file);
}
