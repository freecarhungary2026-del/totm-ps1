



#ifndef TM_GAME_H
#define TM_GAME_H
#include <stdbool.h>
#include <stdint.h>

#define TT 4096
#define TM_W 64
#define TM_H 64
#define TM_CELLS 4096
#define TM_ACTORS 64
#define TM_ROTORS 8
#define TM_ROTOR_PARTS 40
#define TM_PLATFORMS 8
#define TM_PLAT_BRICKS 12
#define TM_SNAKES 3
#define TM_SNAKE_LINES 3
#define TM_SNAKE_LEN 24
#define TM_BALLS 6
#define TM_BALL_PATH 20
#define TM_TIMER_WALLS 12
#define TM_FX 16
#define TM_LANE 13
#define TM_GAP 19
#define TM_INTRO_DELAY 24
#define TM_INTRO_BG_END 84
#define TM_INTRO_GATE_END 114
#define TM_INTRO_GATE_START 72
#define TM_INTRO_GATE_STEPS 42
#define TM_INTRO_STEPS 138


enum {
  T_EMPTY = 0, T_ENTER = 1, T_EXIT = 2, T_WALL = 3, T_STAR = 4, T_INNER = 5, T_DOOR = 6, T_ICE = 7, T_SPIKES = 8,
  T_CLOSE = 12, T_MONKEYS = 13, T_COIN = 19, T_BALL_TRIGGER = 23, T_BALL = 24, T_DOT = 31, T_ZONE_EXIT = 43,
  T_PORTAL_H = 49, T_TRAMP_DR = 56, T_TRAMP_DL = 57, T_PORTAL_V = 61, T_TRAMP_UR = 68, T_TRAMP_UL = 69,
  T_CANNON_L = 73, T_CANNON_R = 74, T_BAT_R = 76, T_BAT_L = 77, T_PLAT_R = 78, T_PLAT_L = 79, T_SNAKE_ENTER = 80,
  T_CANNON_U = 85, T_BAT_U = 88, T_BAT_D = 89, T_PLAT_U = 90, T_PLAT_D = 91, T_CANNON_D = 97, T_MSPIKES = 98,
  T_FISH = 102, T_ROTOR_CW = 109, T_ROTOR_CCW = 110, T_TEETH_R = 113, T_BONUS_WALL = 114, T_TEETH_L = 115,
  T_TIMER_WALL = 121, T_ADDICT = 145, T_FREEZE = 146, T_MAGNET = 147, T_BOOST = 148,
  T_BRICK = 200,
  T_TRIGGER = 201
};

enum { PW_SHIELD, PW_ADDICT, PW_FREEZE, PW_MAGNET, PW_BOOST, PW_COUNT, PW_NONE = 6 };
enum { MODE_ARCADE, MODE_STAGE };
enum { ST_ARRIVE = 1, ST_IDLE, ST_JUMP, ST_LONG, ST_RUN };
enum {
  EV_SFX_JUMP = 1u << 0, EV_SFX_LAND = 1u << 1, EV_SFX_SPIKE_OPEN = 1u << 2, EV_SFX_SPIKE_CLOSE = 1u << 3,
  EV_SFX_POWER_OFF = 1u << 4, EV_SFX_BAT = 1u << 5, EV_SFX_CANNON = 1u << 6, EV_SFX_FISH_ATTACK = 1u << 7,
  EV_SFX_FISH_OFF = 1u << 8, EV_SFX_MONKEY_IN = 1u << 9, EV_SFX_MONKEY_OUT = 1u << 10,
  EV_SFX_MONKEY_ROCK = 1u << 11, EV_SFX_SNAKE_MOVE = 1u << 12, EV_SFX_SNAKE_PRESTART = 1u << 13,
  EV_SFX_SNAKE_START = 1u << 14, EV_SFX_PLATFORM = 1u << 15, EV_SFX_TRAMPOLIN = 1u << 16
};
enum { EV_ZONE_CHANGE = 1, EV_ZONE_LAND = 2 };
enum { BONUS_NONE, BONUS_RUN, BONUS_PIPES };
enum { A_NONE, A_BAT, A_BULLET, A_ROCK, A_MONKEY, A_SPIKESM, A_MTRIGGER, A_STRIGGER, A_PULL };

enum { FX_LANDING = 1, FX_DOT, FX_COIN, FX_POWER, FX_ICE, FX_PORTAL, FX_BANG, FX_DEATH, FX_JUMP, FX_BRICK };

#define TM_MASKS 24
#define TM_LEVELS 200
#define TM_STAGES 200
#define TM_CUSTOM_BASE 200
#define TM_CUSTOM_MAX 8
#define TM_CUSTOM_W 20
#define TM_CUSTOM_H 14
#define TM_CUSTOM_CELLS (TM_CUSTOM_W * TM_CUSTOM_H)

typedef struct { uint8_t cells[TM_CUSTOM_CELLS]; } tm_custom_stage;


typedef struct {
  uint32_t coins, best, xp;
  uint32_t chest_wait;
  uint8_t stars[TM_LEVELS];
  uint8_t dots_paid[TM_LEVELS / 8];
  uint16_t reached;
  uint8_t mask, shields, upgrades[4];
  uint32_t masks;
  uint8_t mission_type[3], mission_index[3];
  uint32_t mission_progress[3];
  uint8_t missions_done[8];
  uint16_t wheel_plays;
  uint8_t chest_free;
  uint8_t max_zone;
  uint8_t guide;
  uint8_t vol_master, vol_music, vol_sfx;
  uint8_t custom_count;
  tm_custom_stage custom[TM_CUSTOM_MAX];
} tm_progress;

typedef struct { int32_t x, y; } tm_pt;

typedef struct {
  uint8_t type, frozen, state, frame;
  int8_t dx, dy;
  int16_t timer, wait;
  int32_t x, y;
  int32_t v;

  int32_t aux;
} tm_actor;

typedef struct {
  uint8_t active, ccw, count, turning;
  int16_t timer;
  int32_t x, y;
  int8_t px[TM_ROTOR_PARTS], py[TM_ROTOR_PARTS];
  uint8_t tile[TM_ROTOR_PARTS], look[TM_ROTOR_PARTS];
} tm_rotor;

typedef struct {
  uint8_t active, count, frame, frame_timer;
  int8_t dx, dy;
  int16_t wait;
  int32_t x, y;
  int8_t bx[TM_PLAT_BRICKS], by[TM_PLAT_BRICKS];
} tm_platform;

typedef struct {
  int32_t x, y;
  int8_t dx, dy;
  uint8_t n;
  uint8_t open[TM_SNAKE_LEN];
} tm_snake_line;

typedef struct {
  uint8_t active, frozen, line, lines, frame, frame_timer;
  int16_t delay;
  int32_t q;
  int32_t end;
  int16_t snd;
  tm_snake_line l[TM_SNAKE_LINES];
} tm_snake;

typedef struct {
  uint8_t active, awake, n, next;
  int16_t wait;
  int32_t speed;
  int32_t x, y, home_x, home_y, trig_x, trig_y;
  tm_pt path[TM_BALL_PATH];
} tm_ball;

typedef struct { int32_t x, y; int16_t left; } tm_timer_wall;

typedef struct {

  uint8_t mode, lane, bonus;
  int16_t stage;
  int16_t w, h;
  int32_t ring_top;
  int32_t lane_base[2];
  uint8_t tile[TM_CELLS];
  uint8_t look[TM_CELLS];


  int32_t x, y;
  int8_t dx, dy;
  uint8_t face;
  uint8_t pstate, anim;
  int16_t anim_timer;
  int8_t buf_dx, buf_dy, buf_timer;
  uint8_t skip, running, run_go, alive;
  int8_t ride;
  uint32_t step_acc;
  int32_t prev_x, prev_y;
  uint8_t prev_face, bounce;
  int32_t trail;
  int16_t blink;
  int16_t in_x[4], in_y[4];
  uint8_t in_n;
  uint8_t rest_on;
  int16_t rest_x, rest_y;
  int32_t tramp_cell, portal_cell;

  tm_actor a[TM_ACTORS];
  tm_rotor rotor[TM_ROTORS];
  tm_platform plat[TM_PLATFORMS];
  tm_snake snake[TM_SNAKES];
  tm_ball ball[TM_BALLS];
  tm_timer_wall tw[TM_TIMER_WALLS];
  tm_snake_line sline[6];

  uint32_t tick;
  int16_t t_cannon, t_fish, t_rotor;
  int16_t fish_puff, fish_frame, fish_frame_timer;

  uint8_t lava_on, lava_back, reviving;
  int32_t lava_y;
  int32_t lava_sub;
  int32_t lava_speed, lava_max;

  int32_t pw_time[PW_COUNT], pw_full[PW_COUNT];
  uint8_t pw_next;
  int32_t pw_cooldown;
  int16_t addict_left;
  uint8_t pw_spot;
  int32_t pw_spot_y;
  uint8_t mult;

  uint32_t score;
  uint16_t coins, dots, dots_all, stars, stars_all;
  uint8_t revives, used_revive, played;

  uint8_t zone, zone_len, in_zone, zone_changed;
  int16_t zone_snd_timer;
  uint8_t style, styles[4];
  uint8_t colors, color_order[13];
  uint8_t slot_type[6], chances[6];
  uint8_t bonus_count, bonus_len, bonus_active, bonus_left;
  uint8_t want_platforms, want_tramplins, want_portals, want_bonus, snake_mode, snakes_left;
  uint8_t zone_monkeys, zone_platforms, zone_snakes;
  int32_t cd_platforms, cd_tramplins, cd_portals, cd_bonus, cd_monkeys, cd_snakes;
  int32_t snake_y;
  int32_t build_y;
  int16_t lane_x;
  uint16_t order[517];

  int32_t coin_chance, bonus_coin_chance;
  int32_t pw_cool, pw_cool_var, bonus_cool, bonus_cool_var;
  int16_t pw_weight[5];
  uint8_t no_snakes, no_monkeys;

  int32_t cam_x, cam_y;
  int32_t cam_slide_speed, cam_target_x, cam_lead;
  uint8_t cam_slide;
  int32_t cam_ease;
  int16_t shake;
  int16_t gate_frame;
  int32_t start_x, start_y;
  int16_t color_wait;
  int16_t cannon_flash;

  tm_actor fx[TM_FX];

  uint8_t ev_dead, ev_won, ev_zone, ev_power, ev_reward;
  uint8_t revive_grace;
  uint32_t ev_sfx;
  uint32_t rng;
  tm_progress p;
} tm_game;


extern const uint32_t tm_level_xp[20];
extern const uint16_t tm_upgrade_cost[9];
extern const uint8_t tm_powerup_secs[4][10];
extern const uint16_t tm_mask_cost[TM_MASKS];
extern const uint8_t tm_mask_level[TM_MASKS];
extern const char *const tm_mask_name[TM_MASKS];
extern const uint8_t tm_mask_feature[TM_MASKS][3][2];
extern const uint16_t tm_mission_goal[8][7];
extern const uint8_t tm_mission_levels[8];
extern const uint8_t tm_mission_reward[7];
extern const uint16_t tm_colors[2][13];

void tm_new_progress(tm_progress *p);
bool tm_progress_ok(const tm_progress *p);
unsigned tm_level(uint32_t xp);
uint32_t tm_rand(tm_game *g);
int tm_range(tm_game *g, int lo, int hi);

void tm_start(tm_game *g, int stage, uint32_t seed);
void tm_step(tm_game *g, int dir, bool shield);
void tm_end_run(tm_game *g);
bool tm_revive(tm_game *g);
int tm_revives_left(const tm_game *g);
uint8_t tm_tile(const tm_game *g, int x, int y);
uint8_t tm_look(const tm_game *g, int x, int y);
bool tm_wallish(uint8_t t);
bool tm_solid(const tm_game *g, int x, int y);
bool tm_timer_wall_on(const tm_game *g, int x, int y);
int tm_cell(int32_t u);
bool tm_standing(const tm_game *g);
int32_t tm_lava_shown(const tm_game *g);


bool tm_buy_shield(tm_progress *p);
bool tm_buy_upgrade(tm_progress *p, int which);
bool tm_mask_open(const tm_progress *p, int m);
bool tm_buy_mask(tm_progress *p, int m);
bool tm_mission_ready(const tm_progress *p, int slot);
uint32_t tm_mission_goal_of(const tm_progress *p, int slot);
uint32_t tm_mission_shown(const tm_progress *p, int slot);
bool tm_claim_mission(tm_progress *p, int slot, uint32_t *rng);
void tm_mission_add(tm_progress *p, int type, uint32_t amount);
void tm_mission_new_run(tm_progress *p);
bool tm_chest_free(const tm_progress *p);
int tm_mission_kind(int type);
typedef struct {
  int32_t angle;
  int32_t speed;
  int delay;
  int peg, peg_angle;
  int sector, kind, amount;
  bool spinning, done;
} tm_wheel;
#define TM_CHEST_COST 200
#define TM_CHEST_WAIT 1200
#define TM_LEGACY_CHEST_WAIT 14400
bool tm_wheel_start(tm_progress *p, tm_wheel *w, uint32_t *rng);
void tm_wheel_step(tm_progress *p, tm_wheel *w, uint32_t *rng);
#endif
