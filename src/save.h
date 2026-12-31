


#ifndef TM_SAVE_H
#define TM_SAVE_H
#include "game.h"

#define TM_SAVE_NAME "tombofthemask.sav"
#define TM_COPY_NAME "tombofthemask_saves.py"
#define TM_MAGIC 0x4D544F54u
#define TM_VERSION 5

typedef struct {
  uint32_t magic;
  uint16_t version, size;
  tm_progress p;
  uint32_t sum;
} tm_file;

uint32_t tm_sum(const void *data, uint32_t n);
bool tm_file_ok(const tm_file *f);
bool save_load(tm_progress *p);
bool save_write(const tm_progress *p);
#endif
