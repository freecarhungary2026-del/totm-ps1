
#ifndef TM_DATA_H
#define TM_DATA_H
#include <stdint.h>



typedef struct { uint32_t at; uint16_t size; uint8_t w, h, extra; } tm_map;
#define TM_STAGES 200
#define TM_SECTIONS 517
#define TM_MAPS_BYTES 62909
extern const uint8_t tm_maps[TM_MAPS_BYTES];
extern const tm_map tm_stages[TM_STAGES];
extern const tm_map tm_sections[TM_SECTIONS];

extern const uint16_t tm_section_first[15];
extern const uint8_t tm_section_count[15];
#endif
