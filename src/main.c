/* Tomb of the Mask (Playgendary) on the NumWorks calculator, from its web version.
 *
 * Dash through the tomb: the player flies until a wall stops it. The arcade is an endless climb ahead of the
 * rising lava, built from the original's 517 sections; the 200 stages each have an exit and three stars. Dots
 * score, coins buy shields, powerup upgrades, masks and spins of the chest's wheel. The tomb steps 60 times a
 * second with the original's numbers (game.c and the rest); the screens are its own (draw.c).
 *
 * Keys: the arrows dash; OK uses a shield; Back pauses; Home saves and quits. */
#include <string.h>
#include "audio.h"
#include "draw.h"
#include "game.h"
#include "plat.h"
#include "save.h"

static tm_game g;
static tm_ui ui;
static int stage_now = -1;          /* the run's stage (-1: the arcade) */
static uint32_t rng;
static uint32_t ended_at;           /* the step the player died or reached the exit (0: neither) */
/* frames drawn, the slowest (ms) and those over 33 ms: read by tools/emu.py */
#ifndef HOST
__attribute__((used, externally_visible))
#endif
uint32_t perf_frames, perf_max, perf_slow;

static uint32_t next_rand(void) {
  rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
  return rng ? rng : (rng = 0x6C8E9CF5u);
}

static void save(void) {
  uint32_t start = plat_millis();
  bool done = false, ok = true;
  ui.waiting = 1;
  do {
    uint32_t now = plat_millis();
    ui.clock = now;
    tm_draw(&g, &ui, plat_push);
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
    tm_draw(&g, &ui, plat_push);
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
  ui.stage_sel = (uint8_t)(200 + k);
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
}

/* a run asked for: the guide first, the first time */
static void play(int stage) {
  if (stage >= 200) {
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
  sfx_play(SFX_OK);
  ui.screen = V_RESULTS;
}

static void open_pause(void) { ui.screen = V_PAUSE, ui.sel = PAUSE_RESUME; }

int main(void) {
  plat_begin();
  rng = plat_random() | 1;
  ui.screen = V_TITLE;
  loading();
  apply_volumes();
  uint32_t stale = plat_keys(), prev = stale, last = plat_millis(), acc = 0, played_ms = 0;
  uint8_t shown = 0xFF;
  int want_dir = -1;
  bool want_shield = false;
  for (;;) {
    uint32_t now = plat_millis(), keys = plat_keys();
    stale &= keys;                      /* keys still down from the screen before don't count */
    uint32_t live = keys & ~stale, hit = live & ~prev;
    prev = live;
    if (hit & K_HOME) {                 /* Home: end the run, save, back to the title */
      sfx_play(SFX_OK);
      if (in_run()) tm_end_run(&g);
      save();
      ui.screen = V_TITLE, ui.sel = M_ARCADE, ui.first_run = 0;
      continue;
    }
    if (ui.screen != V_PLAY && ui.screen != V_REVIVE &&
        (hit & (K_UP | K_DOWN | K_LEFT | K_RIGHT)))
      sfx_play(SFX_MOVE);
    if ((hit & K_BACK) && ui.screen != V_TITLE) sfx_play(SFX_OK);
    uint32_t dt = now - last;
    last = now;
    if (dt > 100) dt = 100;
    acc += dt * 60;                     /* 60ths of a second gone by: that many steps, 4 at most */
    int ticks = 0;
    while (acc >= 1000 && ticks < 4) acc -= 1000, ticks++;
    if (acc >= 1000) acc = 0;           /* too slow: the game slows down rather than skip */
    bool quit = false;
    int steps = 0;
    if (ui.screen == V_PLAY) {
      /* the arrival animation plays before control is accepted */
      uint8_t sfx_events = 0;
      uint8_t dead0 = g.ev_dead, blink0 = g.blink, pow = 0;
      uint16_t dots0 = g.dots, stars0 = g.stars;
      uint32_t coins0 = g.p.coins;
      if (g.pstate == ST_ARRIVE) {
        want_dir = -1, want_shield = false;
      } else {
        if (hit & (K_LEFT | K_RIGHT | K_UP | K_DOWN))
          want_dir = hit & K_LEFT ? 0 : hit & K_RIGHT ? 1 : hit & K_UP ? 2 : 3;
        if (hit & K_OK) want_shield = true;
      }
      for (; steps < ticks; steps++) {
        tm_step(&g, want_dir, want_shield);
        sfx_events |= g.ev_sfx;
        if (g.ev_power) pow = g.ev_power;
        want_dir = -1, want_shield = false;
        if (!ended_at && (g.ev_dead || g.ev_won)) ended_at = g.tick;
      }
      if (sfx_events & EV_SFX_JUMP) sfx_play(SFX_JUMP);
      if (sfx_events & EV_SFX_LAND) sfx_play(SFX_LAND);
      if (sfx_events & EV_SFX_SPIKE_OPEN) sfx_play(SFX_SPIKE_ATTACK);
      if (sfx_events & EV_SFX_SPIKE_CLOSE) sfx_play(SFX_SPIKE_OFF);
      if (pow) {
        if (pow == PW_SHIELD + 1) sfx_play(SFX_SHIELD);
        else if (pow == PW_FREEZE + 1) sfx_play(SFX_FREEZE);
        else sfx_play(SFX_POWER);
      }
      if (g.ev_dead && !dead0) sfx_play(SFX_DEATH);
      if (g.stars > stars0) sfx_play(SFX_COIN);
      if (g.p.coins > coins0) sfx_play(SFX_COIN);
      else if (g.dots > dots0) sfx_play(SFX_DOT);
      if (g.blink > blink0) sfx_play(SFX_FAIL);
      played_ms += dt;
      while (played_ms >= 1000) {
        played_ms -= 1000;
        if (g.p.chest_wait) g.p.chest_wait--;
      }
    } else if (ui.screen == V_CHEST && ui.wheel.spinning) {
      static uint32_t tick_at;
      for (; steps < ticks; steps++) tm_wheel_step(&g.p, &ui.wheel, &rng);
      if (now - tick_at >= 65) { tick_at = now; sfx_play(SFX_TICK); }
      if (ui.wheel.done) { sfx_play(SFX_WIN); save(); }
    }
    switch (ui.screen) {
      case V_TITLE:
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
            if (g.p.custom_count < TM_CUSTOM_MAX) editor_new(g.p.custom_count);
            else editor_load(TM_CUSTOM_MAX - 1);
            ui.screen = V_EDITOR;
            break;
          default: sfx_play(SFX_OK), ui.screen = V_SETTINGS, ui.settings_sel = 0, ui.settings_dirty = 0; break;
        }
        break;
      case V_STAGES: {
        int s = ui.stage_sel;
        if (s >= 200) {
          int k = s - 200;
          int maxk = g.p.custom_count < TM_CUSTOM_MAX ? g.p.custom_count : TM_CUSTOM_MAX - 1;
          if (k > maxk) k = maxk;
          if (hit & K_LEFT) {
            if (k % 4 > 0) k--;
            else if (k == 0) s = 199;
          }
          if ((hit & K_RIGHT) && k % 4 < 3 && k < maxk) k++;
          if ((hit & K_UP) && k >= 4) k -= 4;
          if ((hit & K_DOWN) && k + 4 <= maxk) k += 4;
          if (s >= 200) s = 200 + k;
        } else {
          if ((hit & K_LEFT) && s > 0) s--;
          if (hit & K_RIGHT) {
            if (s == 199) s = 200;
            else if (s % 8 < 7) s++;
          }
          if ((hit & K_UP) && s >= 8) s -= 8;
          if ((hit & K_DOWN) && s + 8 < 200) s += 8;
        }
        ui.stage_sel = (uint8_t)s;
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_STAGES;
        else if (s < 200) {
          if (hit & (K_OK | K_START)) {
            if (s <= g.p.reached) sfx_play(SFX_OK), play(s);
            else sfx_play(SFX_FAIL);
          }
        } else {
          int k = s - 200;
          if ((hit & K_START) && k < g.p.custom_count) {
            sfx_play(SFX_OK);
            editor_load(k);
            ui.screen = V_EDITOR;
          } else if (hit & (K_OK | K_START)) {
            if (k < g.p.custom_count) {
              sfx_play(SFX_OK), play(200 + k);
            } else if (k == g.p.custom_count && g.p.custom_count < TM_CUSTOM_MAX) {
              sfx_play(SFX_OK);
              editor_new(k);
              ui.screen = V_EDITOR;
            } else {
              sfx_play(SFX_FAIL);
            }
          }
        }
        break;
      }
      case V_PLAY:
        if (ended_at) {
          /* the original's 1 s after the exit, 2 s after a death; OK or START skips the wait */
          uint32_t wait = g.ev_won ? 60u : 120u;
          if (g.tick - ended_at >= wait || (hit & (K_OK | K_START))) {
            if (g.ev_dead && tm_revives_left(&g) > 0) ui.screen = V_REVIVE, ui.revive_left = 5000;
            else finish();
          }
        } else if (hit & (K_BACK | K_START)) {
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
          } else {
            sfx_play(SFX_FAIL);
          }
        } else if ((hit & K_BACK) || !ui.revive_left) {
          finish();
        }
        break;
      case V_RESULTS:
        if (hit & (K_OK | K_START)) {
          sfx_play(SFX_OK);
          if (stage_now >= 0 && stage_now < 199 && g.ev_won) begin(stage_now + 1);
          else begin(stage_now);
        } else if (hit & K_BACK) {
          if (stage_now >= 200) ui.screen = V_STAGES, ui.stage_sel = (uint8_t)stage_now;
          else if (stage_now >= 0) ui.screen = V_STAGES, ui.stage_sel = (uint8_t)(g.p.reached < 199 ? g.p.reached : 199);
          else ui.screen = V_TITLE, ui.sel = M_ARCADE;
        }
        break;
      case V_PAUSE:
        if (hit & K_UP) ui.sel = (uint8_t)((ui.sel + PAUSE_COUNT - 1) % PAUSE_COUNT);
        if (hit & K_DOWN) ui.sel = (uint8_t)((ui.sel + 1) % PAUSE_COUNT);
        if (hit & K_BACK) ui.screen = V_PLAY, acc = 0;
        else if (hit & (K_OK | K_START)) switch (ui.sel) {
          case PAUSE_RESUME: sfx_play(SFX_OK), ui.screen = V_PLAY, acc = 0; break;
          case PAUSE_RESTART: sfx_play(SFX_OK), begin(stage_now); break;
          case PAUSE_HELP: sfx_play(SFX_OK), ui.first_run = 0, ui.under = V_PAUSE, ui.screen = V_HELP, ui.page = 0; break;
          default: sfx_play(SFX_OK), ui.screen = V_QUIT, ui.sel = 0; break;
        }
        break;
      case V_QUIT:
        if (hit & (K_LEFT | K_RIGHT | K_UP | K_DOWN)) ui.sel ^= 1;
        if (hit & K_BACK) open_pause(), ui.sel = PAUSE_QUIT;
        else if (hit & (K_OK | K_START)) {
          sfx_play(SFX_OK);
          if (ui.sel) quit = true;      /* the run's results are kept (below) */
          else open_pause(), ui.sel = PAUSE_QUIT;
        }
        break;
      case V_HELP:
        if (ui.first_run && (hit & (K_OK | K_START | K_BACK))) {
          /* the guide before a first run: OK plays, Back goes back */
          ui.first_run = 0;
          if (hit & (K_OK | K_START)) sfx_play(SFX_OK), begin(stage_now);
          else ui.screen = stage_now >= 0 ? V_STAGES : V_TITLE;
        } else if ((hit & (K_RIGHT | K_OK | K_START)) && ui.page + 1 < TM_HELP_PAGES) {
          ui.page++;
        } else if ((hit & K_LEFT) && ui.page) {
          ui.page--;
        } else if (hit & (K_BACK | K_OK | K_START)) {
          sfx_play(SFX_OK);
          open_pause(), ui.sel = PAUSE_HELP;
        }
        break;
      case V_SHOP:
        if (hit & K_UP) ui.shop_sel = (uint8_t)((ui.shop_sel + 4) % 5);
        if (hit & K_DOWN) ui.shop_sel = (uint8_t)((ui.shop_sel + 1) % 5);
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_SHOP;
        else if (hit & (K_OK | K_START)) {
          bool ok = ui.shop_sel ? tm_buy_upgrade(&g.p, ui.shop_sel - 1) : tm_buy_shield(&g.p);
          sfx_play(ok ? SFX_BUY : SFX_FAIL);
          if (ok) save();
        }
        break;
      case V_MASKS: {
        int m = ui.mask_sel;
        if ((hit & K_LEFT) && m % 8) m--;
        if ((hit & K_RIGHT) && m % 8 < 7) m++;
        if (hit & (K_UP | K_DOWN)) m ^= 8;
        ui.mask_sel = (uint8_t)m;
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_MASKS;
        else if (hit & (K_OK | K_START)) {
          bool ok = tm_buy_mask(&g.p, m);
          sfx_play(ok ? SFX_BUY : SFX_FAIL);
          if (ok) save();
        }
        break;
      }
      case V_MISSIONS:
        if (hit & K_UP) ui.mission_sel = (uint8_t)((ui.mission_sel + 2) % 3);
        if (hit & K_DOWN) ui.mission_sel = (uint8_t)((ui.mission_sel + 1) % 3);
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_MISSIONS;
        else if (hit & (K_OK | K_START)) {
          bool ok = tm_claim_mission(&g.p, ui.mission_sel, &rng);
          sfx_play(ok ? SFX_BUY : SFX_FAIL);
          if (ok) save();
        }
        break;
      case V_CHEST:
        if (ui.wheel.spinning) break;
        if (hit & K_BACK) ui.screen = V_TITLE, ui.sel = M_CHEST;
        else if (hit & (K_OK | K_START)) {
          bool ok = tm_wheel_start(&g.p, &ui.wheel, &rng);
          sfx_play(ok ? SFX_OK : SFX_FAIL);
          if (ok) save();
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
          if (hit & K_BACK) ui.ed_confirm = 0, sfx_play(SFX_OK);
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
              } else {
                sfx_play(SFX_FAIL);
              }
            } else if (ui.ed_sel == ED_TEST) {
              if (editor_commit()) {
                sfx_play(SFX_OK);
                ui.ed_menu = 0;
                int slot = ui.ed_slot;
                save();
                begin(200 + slot);
              } else {
                sfx_play(SFX_FAIL);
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
              ui.stage_sel = (uint8_t)(200 + ui.ed_slot);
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
      stale = keys, prev = 0;            /* a new screen starts with all keys up */
      want_dir = -1, want_shield = false;
      shown = ui.screen;
    }
    /* Draw every loop: plat_push waits for VSync, so menus run at the same 60 Hz as gameplay. */
    ui.clock = now;
    uint32_t t0 = plat_millis();
    tm_draw(&g, &ui, plat_push);
    uint32_t spent = plat_millis() - t0;
    if (ui.screen == V_PLAY) {
      perf_frames++;
      if (spent > perf_max) perf_max = spent;
      if (spent > 33) perf_slow++;
    }
  }
  if (in_run()) tm_end_run(&g);          /* Home or quitting mid-run: the run counts as played */
  save();
  return plat_end();
}
