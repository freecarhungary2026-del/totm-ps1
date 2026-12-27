/* The save (save.h): a bytes file with a magic, a version, its size and a checksum; anything else (damaged, cut
 * short, from elsewhere) is not read: a fresh start. */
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

static tm_file file;     /* (static: the stack stays small) */

/* Version 1 progress (before volumes and custom stages): same prefix, spare[3] where the volumes are now. */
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

static bool legacy_load(const uint8_t *data, uint32_t len, tm_progress *p) {
  if (len != sizeof(tm_file_v1)) return false;
  tm_file_v1 old;
  memcpy(&old, data, sizeof old);
  if (old.magic != TM_MAGIC || old.version != 1 || old.size != sizeof old) return false;
  if (old.sum != tm_sum(&old, offsetof(tm_file_v1, sum))) return false;
  tm_new_progress(p);
  memcpy(p, &old.p, offsetof(tm_progress, vol_master));
  return tm_progress_ok(p);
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
