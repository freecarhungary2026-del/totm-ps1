







#include <string.h>
#include "audio.h"
#include "draw.h"
#include "game.h"
#include "plat.h"
#include "save.h"

static tm_game g;
static tm_ui ui;
static int stage_now = -1;
static uint32_t rng;
static uint32_t ended_at;
static tm_game demo;
#ifndef PLATFORM_PSX
static tm_game demo_try;
#endif
static uint32_t demo_rng, demo_dead_at, demo_next_think;

static const uint16_t cheat_seq[] = {K_OK, K_BACK, K_OK, K_OK, K_START, K_SELECT, K_START, K_BACK, K_BACK, K_OK};

static bool cheat_allowed(uint8_t screen) {
  return screen != V_PLAY && screen != V_PAUSE && screen != V_QUIT && screen != V_HELP && screen != V_REVIVE;
}

#ifndef HOST
__attribute__((used, externally_visible))
#endif
uint32_t perf_frames, perf_max, perf_slow;

static uint32_t next_rand(void) {
  rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
  return rng ? rng : (rng = 0x6C8E9CF5u);
}

static uint32_t demo_random(void) {
  if (!demo_rng) demo_rng = rng ? rng : 0x6C8E9CF5u;
  demo_rng ^= demo_rng << 13, demo_rng ^= demo_rng >> 17, demo_rng ^= demo_rng << 5;
  return demo_rng ? demo_rng : (demo_rng = 0x6C8E9CF5u);
}

static void demo_reset(void) {
  demo.p = g.p;
  tm_start(&demo, -1, demo_random());
  demo.tick = TM_INTRO_STEPS;
  demo.pstate = ST_IDLE;
  demo.anim = 0;
  demo.anim_timer = 0;
  demo.gate_frame = 13;
  demo.colors = 0;
  demo.color_wait = 0;
  demo_next_think = demo.tick;
  demo_dead_at = 0;
}

#ifdef PLATFORM_PSX
static int demo_choose_fast(void) {
  static const int8_t dirs[4][2] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}};
  int gx = tm_cell(demo.x), gy = tm_cell(demo.y);
  int32_t lava = demo.lava_max ? tm_lava_shown(&demo) : 0;
  int best = 0;
  int32_t best_score = -2147483647;
  for (int d = 0; d < 4; d++) {
    int dx = dirs[d][0], dy = dirs[d][1];
    int x = gx, y = gy, n = 0, dots = 0, coins = 0, stars = 0, gained = 0;
    bool dead = false;
    for (int k = 0; k < 20; k++) {
      int nx = x + dx, ny = y + dy;
      uint8_t t = tm_tile(&demo, nx, ny);
      if (t == T_SPIKES || t == T_MSPIKES || t == T_TEETH_R || t == T_TEETH_L) { dead = true; break; }
      if (t == T_DOT) { dots++; gained += demo.mult; x = nx; y = ny; n++; continue; }
      if (t == T_COIN) { dots++; coins++; gained += demo.mult; x = nx; y = ny; n++; continue; }
      if (t == T_STAR) { stars++; x = nx; y = ny; n++; continue; }
      if (t == T_ICE) { gained += demo.mult + 1; x = nx; y = ny; n++; continue; }
      if (t >= T_ADDICT && t <= T_BOOST) { gained += demo.mult * 4; x = nx; y = ny; n++; continue; }
      if (tm_solid(&demo, nx, ny)) break;
      x = nx; y = ny; n++;
    }
    int32_t sc;
    if (dead) sc = -1000000000 + n * 100;
    else {
      int32_t dyu = (int32_t)((y - gy) * (TT >> 6));
      sc = dyu * 100 + gained * 20 + dots * 30 + coins * 50 + stars * 80 - n * 3;
      if (demo.lava_max) {
        int32_t margin = y * TT - lava;
        if (margin < 8 * TT) sc -= (8 * TT - margin) * 2;
      }
    }
    if (x == gx && y == gy) sc -= 50000000;
    sc += (int32_t)(demo_random() & 31);
    if (sc > best_score) best_score = sc, best = d;
  }
  return best;
}
#else
static int demo_choose(void) {
  int best = 0;
  int32_t best_score = -2147483647;
  for (int d = 0; d < 4; d++) {
    tm_game *t = &demo_try;
    *t = demo;
    int32_t ox = t->x, oy = t->y;
    uint32_t oscore = t->score, odots = t->dots, ocoins = t->coins, ostars = t->stars;
    int n = 0;
    tm_step(t, d, false);
    while (t->alive && !t->ev_won && !tm_standing(t) && n < 90) {
      tm_step(t, -1, false);
      n++;
    }
    for (int k = 0; k < 8 && t->alive && !t->ev_won; k++) {
      tm_step(t, -1, false);
      n++;
    }
    int32_t sc;
    if (!t->alive) sc = -1000000000 + (int32_t)((t->y - oy) >> 6) * 100 - n;
    else {
      int32_t dy = (t->y - oy) >> 6;
      int32_t gain = (int32_t)(t->score - oscore);
      int32_t dots = (int32_t)(t->dots - odots);
      int32_t coins = (int32_t)(t->coins - ocoins);
      int32_t stars = (int32_t)(t->stars - ostars);
      sc = dy * 100 + gain * 20 + dots * 30 + coins * 50 + stars * 80 - n * 3;
      if (t->ev_won) sc += 10000000;
      if (t->lava_max) {
        int32_t margin = t->y - tm_lava_shown(t);
        if (margin < 8 * TT) sc -= (8 * TT - margin) * 2;
      }
    }
    if (t->x == ox && t->y == oy) sc -= 50000000;
    sc += (int32_t)(demo_random() & 31);
    if (sc > best_score) best_score = sc, best = d;
  }
  return best;
}
#endif

static void demo_update(void) {
  if (!demo.alive) {
    if (demo.tick - demo_dead_at >= 36) demo_reset();
    else tm_step(&demo, -1, false);
    demo.colors = 0;
    demo.color_wait = 0;
    return;
  }
  if (demo.tick >= 3600) {
    demo_reset();
    return;
  }
  if (tm_standing(&demo) && demo.tick >= demo_next_think) {
#ifdef PLATFORM_PSX
    int d = demo_choose_fast();
#else
    int d = demo_choose();
#endif
    demo_next_think = demo.tick + 2;
    tm_step(&demo, d, false);
  } else tm_step(&demo, -1, false);
  if (!demo.alive) demo_dead_at = demo.tick;
  demo.colors = 0;
  demo.color_wait = 0;
}

static void save(void) {
  if (ui.cheat_active) return;
  uint32_t start = plat_millis();
  bool done = false, ok = true;
  ui.waiting = 1;
  do {
    uint32_t now = plat_millis();
    ui.clock = now;
    tm_draw(&g, &demo, &ui, plat_push);
    if (!done && now - start >= 180) {
      ok = save_write(&g.p);
      done = true;
    }
  } while (!done || plat_millis() - start < 620);
  ui.save_failed = !ok;
  ui.waiting = 0;
}

static void loading(void) {
  uint32_t start = plat_millis();
  bool loaded = false;
  ui.waiting = 2;
  do {
    uint32_t now = plat_millis();
    ui.clock = now;
    tm_draw(&g, &demo, &ui, plat_push);
    if (!loaded && now - start >= 120) {
      save_load(&g.p);
      loaded = true;
    }
  } while (!loaded || plat_millis() - start < 760);
  ui.waiting = 0;
}

static const uint8_t ed_tiles[ED_BRUSH_COUNT] = {T_EMPTY, T_WALL, T_DOT, T_COIN, T_STAR, T_EXIT, T_ENTER, T_SPIKES,
                                                 T_ICE, T_PORTAL_H, T_TRAMP_DR, T_CANNON_R, T_BAT_R};

static void editor_new(int slot) {
  ui.ed_slot = (uint8_t)slot;
  ui.ed_cx = 2, ui.ed_cy = 1;
  memset(ui.draft.cells, T_EMPTY, sizeof ui.draft.cells);
  for (int x = 0; x < TM_CUSTOM_W; x++) {
    ui.draft.cells[x] = T_WALL;
    ui.draft.cells[(TM_CUSTOM_H - 1) * TM_CUSTOM_W + x] = T_WALL;
  }
  for (int y = 0; y < TM_CUSTOM_H; y++) {
    ui.draft.cells[y * TM_CUSTOM_W] = T_WALL;
    ui.draft.cells[y * TM_CUSTOM_W + TM_CUSTOM_W - 1] = T_WALL;
  }
  ui.draft.cells[1 * TM_CUSTOM_W + 2] = T_ENTER;
  ui.draft.cells[2 * TM_CUSTOM_W + 4] = T_DOT;
  ui.draft.cells[(TM_CUSTOM_H - 2) * TM_CUSTOM_W + TM_CUSTOM_W - 3] = T_EXIT;
  ui.ed_brush = ED_WALL, ui.ed_menu = 0, ui.ed_sel = 0, ui.ed_dirty = 0, ui.ed_status = 0;
  ui.ed_confirm = 0, ui.ed_dir = 0, ui.ed_repeat = 0;
}

static void editor_load(int slot) {
  ui.ed_slot = (uint8_t)slot;
  ui.ed_cx = TM_CUSTOM_W / 2, ui.ed_cy = TM_CUSTOM_H / 2;
  memcpy(ui.draft.cells, g.p.custom[slot].cells, TM_CUSTOM_CELLS);
  ui.ed_brush = ED_WALL, ui.ed_menu = 0, ui.ed_sel = 0, ui.ed_dirty = 0, ui.ed_status = 0;
  ui.ed_confirm = 0, ui.ed_dir = 0, ui.ed_repeat = 0;
}

static void editor_move(int d) {
  int cx = ui.ed_cx, cy = ui.ed_cy;
  if (d == 0 && cx > 0) cx--;
  else if (d == 1 && cx < TM_CUSTOM_W - 1) cx++;
  else if (d == 2 && cy < TM_CUSTOM_H - 1) cy++;
  else if (d == 3 && cy > 0) cy--;
  ui.ed_cx = (uint8_t)cx, ui.ed_cy = (uint8_t)cy;
}

static void editor_delete(void) {
  if (ui.ed_slot < g.p.custom_count) {
    for (int i = ui.ed_slot; i + 1 < g.p.custom_count; i++)
      g.p.custom[i] = g.p.custom[i + 1];
    memset(&g.p.custom[g.p.custom_count - 1], 0, sizeof(tm_custom_stage));
    g.p.custom_count--;
    save();
  }
  ui.ed_confirm = 0, ui.ed_menu = 0, ui.ed_dirty = 0, ui.ed_status = 0, ui.ed_dir = 0;
  ui.screen = V_STAGES;
  int k = ui.ed_slot < g.p.custom_count ? ui.ed_slot : (g.p.custom_count ? g.p.custom_count - 1 : 0);
  ui.stage_sel = (uint16_t)(TM_CUSTOM_BASE + k);
}

static bool editor_valid(void) {
  int en = 0, ex = 0;
  for (int i = 0; i < TM_CUSTOM_CELLS; i++) {
    if (ui.draft.cells[i] == T_ENTER) en++;
    else if (ui.draft.cells[i] == T_EXIT) ex++;
  }
  return en > 0 && ex > 0;
}

static bool editor_commit(void) {
  if (!editor_valid()) {
    ui.ed_status = 2;
    return false;
  }
  memcpy(g.p.custom[ui.ed_slot].cells, ui.draft.cells, TM_CUSTOM_CELLS);
  if (ui.ed_slot >= g.p.custom_count && ui.ed_slot < TM_CUSTOM_MAX)
    g.p.custom_count = (uint8_t)(ui.ed_slot + 1);
  ui.ed_dirty = 0;
  ui.ed_status = 1;
  return true;
}

static void apply_volumes(void) {
  audio_set_volumes(g.p.vol_master, g.p.vol_music, g.p.vol_sfx);
}

static bool in_run(void) {
  return ui.screen == V_PLAY || ui.screen == V_PAUSE || ui.screen == V_QUIT || ui.screen == V_REVIVE ||
         (ui.screen == V_HELP && ui.under == V_PAUSE);
}

static void begin(int stage) {
  stage_now = stage;
  ui.run_coins = g.p.coins;
  tm_start(&g, stage, next_rand());
  ended_at = 0;
  ui.screen = V_PLAY;
  sfx_play(SFX_START);
}


static void play(int stage) {
  if (stage >= TM_CUSTOM_BASE) {
    begin(stage);
    return;
  }
  uint8_t bit = stage < 0 ? 1 : 2;
  if (!(g.p.guide & bit)) {
    g.p.guide |= bit;
    stage_now = stage;
    ui.first_run = 1, ui.page = stage < 0 ? 0 : 2, ui.under = V_TITLE, ui.screen = V_HELP;
    return;
  }
  begin(stage);
}

static void finish(void) {
  tm_end_run(&g);
  save();
  sfx_play(SFX_POPUP);
  ui.screen = V_RESULTS;
}

static void open_pause(void) { ui.screen = V_PAUSE, ui.sel = PAUSE_RESUME; }

int main(void) {
  plat_begin();
  rng = plat_random() | 1;
  ui.screen = V_START;
  loading();
  apply_volumes();
  demo_reset();
  tm_start(&g, 31, next_rand());
  uint32_t stale = plat_keys(), prev = stale, last = plat_millis(), acc = 0, played_ms = 0;
  uint8_t shown = 0xFF;
  int want_dir = -1;
  bool want_shield = false;
  int cheat_idx = 0;
  uint32_t cheat_last = 0;
  for (;;) {
    uint32_t now = plat_millis(), keys = plat_keys();
    stale &= keys;
    uint32_t live = keys & ~stale, hit = live & ~prev;
    prev = live;
    bool cheat_fired = false;
    if (cheat_idx && now - cheat_last > 3000) cheat_idx = 0;
    if (cheat_idx) {
      if (hit) {
        if (hit == cheat_seq[cheat_idx]) {
          cheat_idx++;
          cheat_last = now;
          if (cheat_idx == (int)(sizeof cheat_seq / sizeof cheat_seq[0])) {
            cheat_fired = true;
            cheat_idx = 0;
          }
        } else {
          cheat_idx = 0;
          if (cheat_allowed(ui.screen) && hit == K_OK) {
            cheat_idx = 1;
            cheat_last = now;
          }
        }
      }
    } else if (cheat_allowed(ui.screen) && hit == K_OK) {
      cheat_idx = 1;
      cheat_last = now;
    }
    if (cheat_fired) hit = 0;
    if (ui.screen != V_START && ui.screen != V_PLAY && ui.screen != V_REVIVE &&
        (hit & (K_UP | K_DOWN | K_LEFT | K_RIGHT)))
      sfx_play(SFX_MOVE);
    if ((hit & K_BACK) && ui.screen != V_START && ui.screen != V_TITLE && ui.screen != V_PLAY && ui.screen != V_REVIVE &&
        !(ui.screen == V_CHEST && ui.wheel.spinning))
      sfx_play(SFX_POPUP);
    uint32_t dt = now - last;
    last = now;
    if (dt > 100) dt = 100;
    acc += dt * 60;
    int ticks = 0;
    while (acc >= 1000 && ticks < 4) acc -= 1000, ticks++;
    if (acc >= 1000) acc = 0;
    bool quit = false;
    int steps = 0;
    if (ui.screen == V_PLAY) {

      uint32_t sfx_events = 0;
      uint8_t zone_events = 0;
      uint8_t dead0 = g.ev_dead, pow = 0;
      uint16_t dots0 = g.dots, stars0 = g.stars;
      uint32_t coins0 = g.p.coins;
      if (g.tick < TM_INTRO_STEPS) {
        want_dir = -1, want_shield = false;
      } else {
        if (hit & (K_LEFT | K_RIGHT | K_UP | K_DOWN))
          want_dir = hit & K_LEFT ? 0 : hit & K_RIGHT ? 1 : hit & K_UP ? 2 : 3;
        if (hit & K_OK) want_shield = true;
      }
      for (; steps < ticks; steps++) {
        tm_step(&g, want_dir, want_shield);
        sfx_events |= g.ev_sfx;
        zone_events |= g.ev_zone;
        if (g.ev_power) pow = g.ev_power;
        want_dir = -1, want_shield = false;
        if (!ended_at && (g.ev_dead || g.ev_won)) ended_at = g.tick;
      }
      if (sfx_events & EV_SFX_JUMP) sfx_play(SFX_JUMP);
      if (sfx_events & EV_SFX_LAND) sfx_play(SFX_LAND);
      if (sfx_events & EV_SFX_SPIKE_OPEN) sfx_play(SFX_SPIKE_ATTACK);
      if (sfx_events & EV_SFX_SPIKE_CLOSE) sfx_play(SFX_SPIKE_OFF);
      if (sfx_events & EV_SFX_POWER_OFF) sfx_play(SFX_POWER_OFF);
      if (sfx_events & EV_SFX_BAT) sfx_play(SFX_BAT);
      if (sfx_events & EV_SFX_CANNON) sfx_play(SFX_CANNON);
      if (sfx_events & EV_SFX_FISH_ATTACK) sfx_play(SFX_FISH_ATTACK);
      if (sfx_events & EV_SFX_FISH_OFF) sfx_play(SFX_FISH_OFF);
      if (sfx_events & EV_SFX_MONKEY_IN) sfx_play(SFX_MONKEY_IN);
      if (sfx_events & EV_SFX_MONKEY_OUT) sfx_play(SFX_MONKEY_OUT);
      if (sfx_events & EV_SFX_MONKEY_ROCK) sfx_play(SFX_MONKEY_ROCK);
      if (sfx_events & EV_SFX_SNAKE_MOVE) sfx_play(SFX_SNAKE_MOVE);
      if (sfx_events & EV_SFX_SNAKE_PRESTART) sfx_play(SFX_SNAKE_PRESTART);
      if (sfx_events & EV_SFX_SNAKE_START) sfx_play(SFX_SNAKE_START);
      if (sfx_events & EV_SFX_PLATFORM) sfx_play(SFX_PLATFORM);
      if (sfx_events & EV_SFX_TRAMPOLIN) sfx_play(SFX_TRAMPOLIN);
      if (zone_events & EV_ZONE_CHANGE) sfx_play(SFX_ZONE);
      if (zone_events & EV_ZONE_LAND) sfx_play(SFX_ZONE_LAND);
      if (pow) {
        if (pow == PW_SHIELD + 1) sfx_play(SFX_SHIELD);
        else if (pow == PW_ADDICT + 1) sfx_play(SFX_ADDICT);
        else if (pow == PW_FREEZE + 1) sfx_play(SFX_FREEZE);
        else if (pow == PW_MAGNET + 1) sfx_play(SFX_MAGNET);
      }
      if (g.ev_dead && !dead0) sfx_play(SFX_DEATH);
      if (g.stars > stars0) sfx_play(SFX_COIN);
      if (g.p.coins > coins0) sfx_play(SFX_COIN);
      else if (g.dots > dots0) sfx_play(SFX_DOT);
      played_ms += dt;
      while (played_ms >= 1000) {
        played_ms -= 1000;
        if (g.p.chest_wait) g.p.chest_wait--;
      }
    } else if (ui.screen == V_START) {
      if (ui.trans == 1) {
        if (ui.trans_t < TM_TRANS_ZOOM) ui.trans_t = (uint16_t)(ui.trans_t + ticks);
        if (ui.trans_t >= TM_TRANS_ZOOM) {
          ui.screen = V_TITLE, ui.sel = M_ARCADE, ui.trans = 2, ui.trans_t = 0;
        }
      } else for (; steps < ticks; steps++) demo_update();
    } else if (ui.screen == V_TITLE) {
      if (ui.trans == 2) {
        if (ui.trans_t < TM_TRANS_OPEN) ui.trans_t = (uint16_t)(ui.trans_t + ticks);
        if (ui.trans_t >= TM_TRANS_OPEN) ui.trans = 0, ui.trans_t = 0;
      }
      if (!ui.trans) for (; steps < ticks; steps++) demo_update();
    } else if (ui.screen == V_CHEST && ui.wheel.spinning) {
      for (; steps < ticks; steps++) {
        int peg0 = ui.wheel.peg;
        tm_wheel_step(&g.p, &ui.wheel, &rng);
        if (!peg0 && ui.wheel.peg) sfx_play(SFX_TICK);
      }
      if (ui.wheel.done) { sfx_play(SFX_WHEEL_STOP); save(); }
    }
    switch (ui.screen) {
      case V_START:
        if (!ui.trans && (hit & (K_OK | K_START))) {
          sfx_play(SFX_OK);
          ui.trans = 1, ui.trans_t = 0;
        }
        break;
      case V_TITLE:
        if (ui.trans) break;
        if (hit & K_UP) ui.sel = (uint8_t)((ui.sel + M_COUNT - 1) % M_COUNT);
        if (hit & K_DOWN) ui.sel = (uint8_t)((ui.sel + 1) % M_COUNT);
        if (hit & (K_OK | K_START)) switch (ui.sel) {
          case M_ARCADE: sfx_play(SFX_OK), play(-1); break;
          case M_STAGES: sfx_play(SFX_OK), ui.screen = V_STAGES, ui.stage_sel = g.p.reached; break;
          case M_SHOP: sfx_play(SFX_OK), ui.screen = V_SHOP, ui.shop_sel = 0; break;
          case M_MASKS: sfx_play(SFX_OK), ui.screen = V_MASKS, ui.mask_sel = g.p.mask; break;
          case M_MISSIONS: sfx_play(SFX_OK), ui.screen = V_MISSIONS, ui.mission_sel = 0; break;
          case M_CHEST: sfx_play(SFX_OK), ui.screen = V_CHEST, memset(&ui.wheel, 0, sizeof ui.wheel); break;
          case M_EDITOR:
            sfx_play(SFX_OK);
            ui.screen = V_STAGES, ui.stage_sel = TM_CUSTOM_BASE;
            break;
          case M_CREATORS: sfx_play(SFX_OK), ui.screen = V_CREATORS; break;
          default: sfx_play(SFX_OK), ui.screen = V_SETTINGS, ui.settings_sel = 0, ui.settings_dirty = 0; break;
        }
        break;
      case V_STAGES: {
        int s = ui.stage_sel;
        if (s >= TM_CUSTOM_BASE) {
          int k = s - TM_CUSTOM_BASE;
          int maxk = g.p.custom_count < TM_CUSTOM_MAX ? g.p.custom_count : TM_CUSTOM_MAX - 1;
          if (k > maxk) k = maxk;
          if (hit & K_LEFT) {
            if (k % 4 > 0) k--;
            else if (k == 0) s = TM_CUSTOM_BASE - 1;
          }
          if ((hit & K_RIGHT) && k % 4 < 3 && k < maxk) k++;
          if ((hit & K_UP) && k >= 4) k -= 4;
          if ((hit & K_DOWN) && k + 4 <= maxk) k += 4;
          if (s >= TM_CUSTOM_BASE) s = TM_CUSTOM_BASE + k;
        } else {
          if ((hit & K_LEFT) && s > 0) s--;
          if ((hit & K_RIGHT) && s + 1 < TM_CUSTOM_BASE) s++;
          if ((hit & K_UP) && s >= 8) s -= 8;
          if ((hit & K_DOWN) && s + 8 < TM_CUSTOM_BASE) s += 8;
        }
        ui.stage_sel = (uint16_t)s;
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_STAGES;
        else if (s < TM_CUSTOM_BASE) {
          if (hit & (K_OK | K_START)) {
            if (s <= g.p.reached) sfx_play(SFX_OK), play(s);
          }
        } else {
          int k = s - TM_CUSTOM_BASE;
          if ((hit & K_START) && k < g.p.custom_count) {
            sfx_play(SFX_OK);
            editor_load(k);
            ui.screen = V_EDITOR;
          } else if (hit & (K_OK | K_START)) {
            if (k < g.p.custom_count) {
              sfx_play(SFX_OK), play(TM_CUSTOM_BASE + k);
            } else if (k == g.p.custom_count && g.p.custom_count < TM_CUSTOM_MAX) {
              sfx_play(SFX_OK);
              editor_new(k);
              ui.screen = V_EDITOR;
            }
          }
        }
        break;
      }
      case V_PLAY:
        if (ended_at) {

          uint32_t wait = g.ev_won ? 60u : 120u;
          if (g.tick - ended_at >= wait || (hit & (K_OK | K_START))) {
            if (g.ev_dead && tm_revives_left(&g) > 0) ui.screen = V_REVIVE, ui.revive_left = 5000;
            else finish();
          }
        } else if (hit & (K_BACK | K_START)) {
          sfx_play(SFX_POPUP);
          open_pause();
        }
        break;
      case V_REVIVE:
        ui.revive_left = ui.revive_left > dt ? ui.revive_left - dt : 0;
        if (hit & (K_OK | K_START)) {
          if (tm_revive(&g)) {
            sfx_play(SFX_REVIVE);
            ended_at = 0;
            ui.screen = V_PLAY;
            save();
          }
        } else if ((hit & K_BACK) || !ui.revive_left) {
          finish();
        }
        break;
      case V_RESULTS:
        if (hit & (K_OK | K_START)) {
          sfx_play(SFX_OK);
          if (stage_now >= 0 && stage_now < TM_CUSTOM_BASE - 1 && g.ev_won) begin(stage_now + 1);
          else begin(stage_now);
        } else if (hit & K_BACK) {
          if (stage_now >= TM_CUSTOM_BASE) ui.screen = V_STAGES, ui.stage_sel = (uint16_t)stage_now;
          else if (stage_now >= 0) ui.screen = V_STAGES, ui.stage_sel = (uint16_t)(g.p.reached < TM_CUSTOM_BASE - 1 ? g.p.reached : TM_CUSTOM_BASE - 1);
          else ui.screen = V_TITLE, ui.sel = M_ARCADE;
        }
        break;
      case V_PAUSE:
        if (hit & K_UP) ui.sel = (uint8_t)((ui.sel + PAUSE_COUNT - 1) % PAUSE_COUNT);
        if (hit & K_DOWN) ui.sel = (uint8_t)((ui.sel + 1) % PAUSE_COUNT);
        if (hit & K_BACK) ui.screen = V_PLAY, acc = 0;
        else if (hit & (K_OK | K_START)) switch (ui.sel) {
          case PAUSE_RESUME: sfx_play(SFX_OK), ui.screen = V_PLAY, acc = 0; break;
          case PAUSE_RESTART: sfx_play(SFX_OK); begin(stage_now); break;
          case PAUSE_HELP: sfx_play(SFX_OK), ui.first_run = 0, ui.under = V_PAUSE, ui.screen = V_HELP, ui.page = 0; break;
          default: sfx_play(SFX_OK), ui.screen = V_QUIT, ui.sel = 0; break;
        }
        break;
      case V_QUIT:
        if (hit & (K_LEFT | K_RIGHT | K_UP | K_DOWN)) ui.sel ^= 1;
        if (hit & K_BACK) open_pause(), ui.sel = PAUSE_QUIT;
        else if (hit & (K_OK | K_START)) {
          sfx_play(SFX_OK);
          if (ui.sel) quit = true;
          else open_pause(), ui.sel = PAUSE_QUIT;
        }
        break;
      case V_HELP:
        if (ui.first_run && (hit & (K_OK | K_START | K_BACK))) {

          ui.first_run = 0;
          if (hit & (K_OK | K_START)) sfx_play(SFX_OK), begin(stage_now);
          else ui.screen = stage_now >= 0 ? V_STAGES : V_TITLE;
        } else if ((hit & (K_RIGHT | K_OK | K_START)) && ui.page + 1 < TM_HELP_PAGES) {
          ui.page++;
        } else if ((hit & K_LEFT) && ui.page) {
          ui.page--;
        } else if (hit & (K_BACK | K_OK | K_START)) {
          if (!(hit & K_BACK)) sfx_play(SFX_POPUP);
          open_pause(), ui.sel = PAUSE_HELP;
        }
        break;
      case V_SHOP:
        if (hit & K_UP) ui.shop_sel = (uint8_t)((ui.shop_sel + 4) % 5);
        if (hit & K_DOWN) ui.shop_sel = (uint8_t)((ui.shop_sel + 1) % 5);
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_SHOP;
        else if (hit & (K_OK | K_START)) {
          bool ok = ui.shop_sel ? tm_buy_upgrade(&g.p, ui.shop_sel - 1) : tm_buy_shield(&g.p);
          if (ok) sfx_play(SFX_UPGRADE), save();
        }
        break;
      case V_MASKS: {
        int m = ui.mask_sel;
        if ((hit & K_LEFT) && m % 8) m--;
        if ((hit & K_RIGHT) && m % 8 < 7) m++;
        if (hit & K_UP) m = (m + TM_MASKS - 8) % TM_MASKS;
        if (hit & K_DOWN) m = (m + 8) % TM_MASKS;
        ui.mask_sel = (uint8_t)m;
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_MASKS;
        else if (hit & (K_OK | K_START)) {
          bool ok = tm_buy_mask(&g.p, m);
          if (ok) sfx_play(SFX_UNLOCK), save();
        }
        break;
      }
      case V_MISSIONS:
        if (hit & K_UP) ui.mission_sel = (uint8_t)((ui.mission_sel + 2) % 3);
        if (hit & K_DOWN) ui.mission_sel = (uint8_t)((ui.mission_sel + 1) % 3);
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_MISSIONS;
        else if (hit & (K_OK | K_START)) {
          bool ok = tm_claim_mission(&g.p, ui.mission_sel, &rng);
          if (ok) sfx_play(SFX_COIN), save();
        }
        break;
      case V_CHEST:
        if (ui.wheel.spinning) break;
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_CHEST;
        else if (hit & (K_OK | K_START)) {
          bool ok = tm_wheel_start(&g.p, &ui.wheel, &rng);
          if (ok) sfx_play(SFX_WHEEL_START), save();
        }
        break;
      case V_CREATORS:
        if (hit & (K_BACK | K_OK | K_START)) {
          sfx_play(SFX_POPUP);
          ui.screen = V_TITLE, ui.sel = M_CREATORS;
        }
        break;
      case V_SETTINGS:
        if (hit & K_UP) ui.settings_sel = (uint8_t)((ui.settings_sel + 2) % 3);
        if (hit & K_DOWN) ui.settings_sel = (uint8_t)((ui.settings_sel + 1) % 3);
        if (hit & (K_LEFT | K_RIGHT)) {
          uint8_t *vp = ui.settings_sel == 0 ? &g.p.vol_master : ui.settings_sel == 1 ? &g.p.vol_music : &g.p.vol_sfx;
          int nv = (int)*vp + ((hit & K_RIGHT) ? 1 : -1);
          if (nv < 0) nv = 0;
          if (nv > 4) nv = 4;
          if (nv != *vp) {
            *vp = (uint8_t)nv;
            apply_volumes();
            ui.settings_dirty = 1;
            sfx_play(SFX_DOT);
          }
        }
        if (hit & K_BACK) {
          if (ui.settings_dirty) save();
          ui.settings_dirty = 0;
          ui.screen = V_TITLE, ui.sel = M_SETTINGS;
        }
        break;
      case V_EDITOR:
        if (ui.ed_confirm) {
          if (hit & K_BACK) ui.ed_confirm = 0;
          else if (hit & (K_OK | K_START)) {
            sfx_play(SFX_OK);
            editor_delete();
          }
        } else if (ui.ed_menu) {
          ui.ed_dir = 0;
          if (hit & K_UP) ui.ed_sel = (uint8_t)((ui.ed_sel + ED_MENU_COUNT - 1) % ED_MENU_COUNT);
          if (hit & K_DOWN) ui.ed_sel = (uint8_t)((ui.ed_sel + 1) % ED_MENU_COUNT);
          if (hit & K_BACK) ui.ed_menu = 0;
          else if (hit & (K_OK | K_START)) {
            if (ui.ed_sel == ED_SAVE) {
              if (editor_commit()) {
                sfx_play(SFX_OK);
                ui.ed_menu = 0;
                save();
              }
            } else if (ui.ed_sel == ED_TEST) {
              if (editor_commit()) {
                sfx_play(SFX_OK);
                ui.ed_menu = 0;
                int slot = ui.ed_slot;
                save();
                begin(TM_CUSTOM_BASE + slot);
              }
            } else if (ui.ed_sel == ED_NEW) {
              sfx_play(SFX_OK);
              int slot = ui.ed_slot;
              if (g.p.custom_count < TM_CUSTOM_MAX && ui.ed_slot < g.p.custom_count) slot = g.p.custom_count;
              editor_new(slot);
            } else if (ui.ed_sel == ED_DELETE) {
              sfx_play(SFX_OK);
              ui.ed_confirm = 1;
            } else {
              sfx_play(SFX_OK);
              ui.ed_menu = 0;
              ui.screen = V_STAGES;
              ui.stage_sel = (uint16_t)(TM_CUSTOM_BASE + ui.ed_slot);
            }
          }
        } else {
          uint32_t dbit = hit & (K_LEFT | K_RIGHT | K_UP | K_DOWN);
          if (dbit) {
            int d = (dbit & K_LEFT) ? 0 : (dbit & K_RIGHT) ? 1 : (dbit & K_UP) ? 2 : 3;
            editor_move(d);
            ui.ed_dir = (uint8_t)(d + 1);
            ui.ed_repeat = now + 210;
          } else if (ui.ed_dir) {
            int d = (int)ui.ed_dir - 1;
            uint32_t mask = d == 0 ? K_LEFT : d == 1 ? K_RIGHT : d == 2 ? K_UP : K_DOWN;
            if (live & mask) {
              if ((int32_t)(now - ui.ed_repeat) >= 0) {
                editor_move(d);
                ui.ed_repeat = now + 72;
              }
            } else {
              ui.ed_dir = 0;
            }
          }
          if (hit & K_OK) {
            int i = ui.ed_cy * TM_CUSTOM_W + ui.ed_cx;
            uint8_t t = ed_tiles[ui.ed_brush < ED_BRUSH_COUNT ? ui.ed_brush : 0];
            if (ui.draft.cells[i] != t) {
              ui.draft.cells[i] = t;
              ui.ed_dirty = 1;
              ui.ed_status = 0;
            }
            sfx_play(SFX_DOT);
          }
          if (hit & K_START) {
            ui.ed_brush = (uint8_t)((ui.ed_brush + 1) % ED_BRUSH_COUNT);
            sfx_play(SFX_MOVE);
          }
          if (hit & K_BACK) ui.ed_menu = 1, ui.ed_sel = 0, ui.ed_confirm = 0, ui.ed_dir = 0;
        }
        break;
    }
    if (quit) {
      if (in_run()) tm_end_run(&g);
      save();
      ui.screen = V_TITLE, ui.sel = M_ARCADE, ui.first_run = 0;
      continue;
    }
    audio_menu(ui.screen != V_PLAY && ui.screen != V_PAUSE && ui.screen != V_QUIT &&
               ui.screen != V_RESULTS && ui.screen != V_REVIVE &&
               !(ui.screen == V_HELP && ui.under == V_PAUSE));
    if (ui.screen != shown) {
      stale = keys, prev = 0;
      want_dir = -1, want_shield = false;
      shown = ui.screen;
    }

    if (cheat_fired) {
      g.p.reached = TM_LEVELS - 1;
      g.p.masks = (1u << TM_MASKS) - 1u;
      g.p.coins += 100000;
      ui.screen = V_TITLE;
      ui.sel = M_ARCADE;
      ui.trans = 0;
      ui.trans_t = 0;
      ui.under = V_TITLE;
      ui.first_run = 0;
      ended_at = 0;
      want_dir = -1;
      want_shield = false;
      ui.cheat_active = 1;
      sfx_play(SFX_UNLOCK);
      ui.cheat_msg = plat_millis() + 2500;
    }
    ui.clock = now;
    uint32_t t0 = plat_millis();
    tm_draw(&g, &demo, &ui, plat_push);
    uint32_t spent = plat_millis() - t0;
    if (ui.screen == V_PLAY) {
      perf_frames++;
      if (spent > perf_max) perf_max = spent;
      if (spent > 33) perf_slow++;
    }
  }
  if (in_run()) tm_end_run(&g);
  save();
  return plat_end();
}
