// NEON HOP: an endless neon Frogger. Hop across traffic, ride hover pads over
// data streams, dodge maglev trains, and stay ahead of the glitch creeping up
// from below. Simulation only; hop_render.h draws it.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

namespace hop {

using gfx::rgb;
using nr::clampf;
using nr::lerpf;

constexpr int COLS = 9, TILE = 14, X0 = 1, RING = 48;
constexpr float HOP_TIME = 0.12f;
constexpr float TRAIN_LEN = 14, TRAIN_SPEED = 30;
constexpr float HALF_W = 0.3f;   // player half width in tiles

enum LaneType : uint8_t { PLAZA, ROAD, STREAM, RAIL };
enum Vehicle : uint8_t { BIKE, CAR, TRUCK };
enum Death : uint8_t { D_NONE, D_CAR, D_WATER, D_TRAIN, D_CHASE, D_SWEPT };
enum State : uint8_t { TITLE, PLAY, PAUSED, DYING, RESULTS };
enum Dir : uint8_t { NONE = 0, UP = 1, DOWN = 2, LEFT = 3, RIGHT = 4 };
enum Event : uint32_t { EV_HOP = 1, EV_COIN = 2, EV_DIE = 4, EV_BUMP = 8, EV_LAND = 16, EV_START = 32, EV_MILESTONE = 64 };

constexpr uint16_t CAR_COLORS[5] = {rgb(0, 240, 255), rgb(255, 43, 214), rgb(255, 214, 64), rgb(120, 255, 120), rgb(255, 120, 40)};

struct Lane {
  int row = -99999;
  LaneType type = PLAZA;
  int8_t dir = 1;
  uint8_t count = 0, kind = 0;      // vehicle type for roads
  bool sinking = false;
  float speed = 0, phase = 0, len = 1, period = COLS + 4, clock = 0;
  uint16_t blocked = 0, coins = 0, color = 0;
  float trainWait = 0, trainX = -100; bool trainOn = false;

  // Left edge, in tiles, of moving object i.
  float objX(int i, float ahead = 0) const {
    float sp = period / count;
    float v = fmodf(phase + dir * speed * ahead + i * sp, period);
    if (v < 0) v += period;
    return v - (len + 2);
  }
  // Hover pads in sinking lanes dip under for a while, staggered per pad.
  float sinkCycle(int i) const { return fmodf(clock + i * 1.7f, 4.6f); }
  bool sunk(int i) const { return sinking && sinkCycle(i) > 3.5f; }
  bool sinkWarn(int i) const { float t = sinkCycle(i); return sinking && t > 2.6f && t <= 3.5f; }
  bool trainWarn() const { return type == RAIL && !trainOn && trainWait < 1.1f; }

  void update(float dt) {
    clock += dt;
    if (type == ROAD || type == STREAM) {
      phase = fmodf(phase + dir * speed * dt, period);
      if (phase < 0) phase += period;
    } else if (type == RAIL) {
      if (trainOn) {
        trainX += dir * TRAIN_SPEED * dt;
        if ((dir > 0 && trainX > COLS + 2) || (dir < 0 && trainX + TRAIN_LEN < -2)) {
          trainOn = false;
          trainWait = 2.6f + fmodf(clock * 7.31f, 3.0f);
        }
      } else {
        trainWait -= dt;
        if (trainWait <= 0) { trainOn = true; trainX = dir > 0 ? -TRAIN_LEN - 2 : COLS + 2; }
      }
    }
  }
};

struct Particle { float x, y, vx, vy, life, max, grav; uint16_t color; };
struct Popup { float x, y, life; char text[16]; uint16_t color; uint8_t scale; };

struct Game {
  uint32_t best = 0;
  bool newBest = false;
  State state = TITLE;
  float stateT = 0, clock = 0;
  uint32_t rng = 0x1234567u, events = 0;

  Lane lanes[RING];
  int genRow = -8;
  LaneType segType = PLAZA; int segLeft = 3; int8_t lastDir = 1;

  // player
  float px = 4, py = 0;            // position in tiles (x = left edge of tile)
  int row = 0, fromRow = 0, toRow = 0;
  bool hopping = false; float hopT = 0, fx = 0, tx = 0;
  Dir queued = NONE; Dir facing = UP;
  float squash = 0, squashV = 0, bumpT = 0; Dir bumpDir = UP;
  int maxRow = 0, coins = 0;
  Death death = D_NONE; float deathX = 0, deathY = 0;

  // world pressure + camera
  float camY = -2.2f, chaseRow = -5; bool chaseOn = false;
  float shake = 0, shakeX = 0, shakeY = 0, flash = 0; uint16_t flashColor = 0xFFFF;

  // attract-mode pilot
  float aiWait = 0.5f, aiStuck = 0;

  Particle part[90]; int partHead = 0;
  Popup pop[4]; int popHead = 0;

  Game() { reset(); }

  uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
  float frand() { return (rnd() & 0xFFFFFF) / 16777216.0f; }
  float frange(float a, float b) { return a + (b - a) * frand(); }
  int irange(int a, int b) { return a + int(rnd() % uint32_t(b - a + 1)); }
  float difficulty(int r) const { return clampf(r / 160.0f, 0, 1); }

  int score() const { return maxRow + coins * 5; }

  // ---------------------------------------------------------------- world gen
  Lane &slot(int r) { return lanes[((r % RING) + RING) % RING]; }
  Lane &lane(int r) { ensure(r); return slot(r); }
  const Lane &laneC(int r) const { return lanes[((r % RING) + RING) % RING]; }

  void ensure(int upTo) { while (genRow <= upTo) gen(genRow++); }

  void nextSegment(float d) {
    if (segType != PLAZA && frand() < 0.8f - 0.4f * d) { segType = PLAZA; segLeft = frand() < 0.3f ? 2 : 1; return; }
    float r = frand();
    if (r < 0.46f) { segType = ROAD; segLeft = irange(1, 2 + int(3 * d)); }
    else if (r < 0.78f) { segType = STREAM; segLeft = irange(1, 2 + int(2.5f * d)); }
    else if (r < 0.93f) { segType = RAIL; segLeft = irange(1, 1 + int(1.5f * d)); }
    else { segType = PLAZA; segLeft = irange(1, 3); }
  }

  void gen(int r) {
    Lane &L = slot(r);
    L = Lane();
    L.row = r;
    float d = difficulty(r);
    if (r <= 2) {                               // start area: safe plaza with scenery at the edges
      L.type = PLAZA;
      if (r < 0) L.blocked = (1 << 0) | (1 << (COLS - 1)) | (frand() < 0.5f ? (1 << 1) : 0) | (frand() < 0.5f ? (1 << (COLS - 2)) : 0);
      return;
    }
    if (segLeft <= 0) nextSegment(d);
    segLeft--;
    L.type = segType;
    switch (L.type) {
      case PLAZA: {
        int n = irange(0, 2 + int(2 * d));
        for (int i = 0; i < n; ++i) L.blocked |= 1 << irange(0, COLS - 1);
        if (frand() < 0.35f) {
          int c = irange(0, COLS - 1);
          if (!((L.blocked >> c) & 1)) L.coins |= 1 << c;
        }
      } break;
      case ROAD: {
        L.dir = frand() < 0.7f ? -lastDir : lastDir; lastDir = L.dir;
        L.speed = frange(1.3f, 2.3f + 3.0f * d);
        if (L.speed > 3.4f) { L.kind = BIKE; L.len = 0.9f; }
        else if (frand() < 0.3f) { L.kind = TRUCK; L.len = 2.6f; L.speed *= 0.75f; }
        else { L.kind = CAR; L.len = 1.4f; }
        float gap = frange(lerpf(4.2f, 2.3f, d), lerpf(6.0f, 3.4f, d));
        L.period = COLS + L.len + 4;
        L.count = uint8_t(fmaxf(1, floorf(L.period / (L.len + gap))));
        L.color = CAR_COLORS[irange(0, 4)];
        L.phase = frange(0, L.period);
      } break;
      case STREAM: {
        L.dir = frand() < 0.75f ? -lastDir : lastDir; lastDir = L.dir;
        L.speed = frange(0.9f, 1.4f + 1.4f * d);
        L.len = frange(lerpf(3.0f, 1.9f, d), lerpf(4.0f, 2.7f, d));
        float gap = frange(1.3f, 1.9f + 1.0f * d);
        L.period = COLS + L.len + 4;
        L.count = uint8_t(fmaxf(1, floorf(L.period / (L.len + gap))));
        L.sinking = r > 12 && frand() < 0.12f + 0.35f * d;
        L.phase = frange(0, L.period);
      } break;
      case RAIL:
        L.dir = frand() < 0.5f ? 1 : -1;
        L.trainWait = frange(1.5f, 4.5f);
        break;
    }
  }

  // ---------------------------------------------------------------- fx
  void spawn(float x, float y, float vx, float vy, float life, uint16_t c, float grav = 0) {
    Particle &p = part[partHead]; partHead = (partHead + 1) % 90;
    p.x = x; p.y = y; p.vx = vx; p.vy = vy; p.life = p.max = life; p.color = c; p.grav = grav;
  }
  void burst(float x, float y, int n, uint16_t c, float spd, float life, float grav = 0) {
    for (int i = 0; i < n; ++i) {
      float a = frand() * 6.2831853f, s = spd * (0.3f + 0.7f * frand());
      spawn(x, y, cosf(a) * s, sinf(a) * s, life * (0.6f + 0.4f * frand()), c, grav);
    }
  }
  void popup(const char *t, uint16_t c, uint8_t scale, float x, float y) {
    Popup &p = pop[popHead]; popHead = (popHead + 1) % 4;
    strncpy(p.text, t, sizeof(p.text) - 1); p.text[sizeof(p.text) - 1] = 0;
    p.x = x; p.y = y; p.life = 1; p.color = c; p.scale = scale;
  }
  // Screen position of the player's tile centre (world units are tiles; particles use pixels).
  float screenX(float x) const { return X0 + (x + 0.5f) * TILE; }
  float screenY(float y) const { return 128 - (y - camY + 0.5f) * TILE; }

  // ---------------------------------------------------------------- flow
  void reset() {
    for (auto &L : lanes) L.row = -99999;
    genRow = -8; segType = PLAZA; segLeft = 2; lastDir = 1;
    px = 4; py = 0; row = fromRow = toRow = 0; hopping = false; hopT = 0; queued = NONE; facing = UP;
    squash = squashV = bumpT = 0;
    maxRow = 0; coins = 0; death = D_NONE;
    camY = -2.2f; chaseRow = -5; chaseOn = false;
    shake = flash = 0; newBest = false;
    for (auto &p : part) p.life = 0;
    for (auto &p : pop) p.life = 0;
    ensure(14);
  }
  void start() {
    rng ^= 0x5bd1e995u * (uint32_t)(clock * 1000 + 1);
    reset();
    state = PLAY; stateT = 0;
    popup("GO!", rgb(120, 255, 160), 2, 64, 50);
    events |= EV_START;
  }

  void die(Death why) {
    if (death != D_NONE) return;
    death = why;
    deathX = screenX(px); deathY = screenY(py);
    float sx = deathX, sy = deathY;
    switch (why) {
      case D_CAR:
        burst(sx, sy, 26, rgb(60, 255, 170), 70, 0.7f, 120);
        burst(sx, sy, 10, rgb(255, 255, 255), 50, 0.3f);
        shake = 6; flash = 0.7f; flashColor = rgb(255, 40, 60);
        break;
      case D_TRAIN: {
        Lane &L = lane(row);
        for (int i = 0; i < 30; ++i) spawn(sx, sy, L.dir * frange(80, 200), frange(-80, 30), frange(0.4f, 0.9f), (i & 1) ? rgb(60, 255, 170) : rgb(255, 255, 255), 160);
        shake = 10; flash = 1; flashColor = 0xFFFF;
      } break;
      case D_WATER: case D_SWEPT:
        for (int i = 0; i < 22; ++i) { float a = i * 0.2856f; spawn(sx, sy, cosf(a) * 40, sinf(a) * 18 - 20, 0.6f, rgb(80, 200, 255), 90); }
        shake = 3; flash = 0.5f; flashColor = rgb(40, 120, 255);
        break;
      case D_CHASE:
        for (int i = 0; i < 40; ++i) spawn(sx + frange(-6, 6), sy + frange(-6, 6), frange(-30, 30), frange(-60, -10), frange(0.4f, 1.0f), (i & 1) ? rgb(255, 40, 160) : rgb(0, 240, 255));
        shake = 5; flash = 0.8f; flashColor = rgb(255, 40, 160);
        break;
      default: break;
    }
    hopping = false;
    events |= EV_DIE;
    if (state == PLAY) {
      state = DYING; stateT = 0;
      newBest = uint32_t(score()) > best;
      if (newBest) best = score();
    }
  }

  void requestHop(Dir d) {
    if (d == NONE || death != D_NONE) return;
    if (hopping) { if (hopT > 0.35f) queued = d; return; }
    int dx = d == LEFT ? -1 : (d == RIGHT ? 1 : 0);
    int dy = d == UP ? 1 : (d == DOWN ? -1 : 0);
    facing = d;
    int nrow = row + dy;
    float ntx = px + dx;
    Lane &T = lane(nrow);
    if (T.type != STREAM) ntx = roundf(ntx);
    bool bump = ntx < -0.01f || ntx > COLS - 0.99f || nrow < int(ceilf(chaseRow)) - 1;
    if (!bump && T.type == PLAZA) { int c = int(roundf(ntx)); bump = (T.blocked >> c) & 1; }
    if (bump) { bumpT = 1; bumpDir = d; events |= EV_BUMP; return; }
    hopping = true; hopT = 0; fx = px; tx = ntx; fromRow = row; toRow = nrow;
    squashV = 6;
    if (dy > 0 && state == PLAY) chaseOn = true;
    events |= EV_HOP;
  }

  void land() {
    hopping = false; px = tx; row = toRow; py = row;
    squashV = -7;
    events |= EV_LAND;
    float sx = screenX(px), sy = screenY(py) + 5;
    Lane &L = lane(row);
    uint16_t dust = L.type == STREAM ? rgb(80, 220, 255) : rgb(170, 120, 255);
    for (int i = 0; i < 6; ++i) spawn(sx + frange(-5, 5), sy, frange(-30, 30), frange(-25, -5), 0.3f, dust, 60);
    if (L.type == PLAZA) {
      int c = int(roundf(px));
      if ((L.coins >> c) & 1) {
        L.coins &= ~(1 << c); coins++;
        burst(sx, sy - 6, 12, rgb(255, 220, 60), 60, 0.45f);
        popup("+5", rgb(255, 220, 60), 1, sx, sy - 18);
        events |= EV_COIN;
      }
    }
    if (row > maxRow) {
      maxRow = row;
      if (maxRow % 25 == 0 && state == PLAY) {
        char b[16]; snprintf(b, sizeof b, "%d!", maxRow);
        popup(b, rgb(255, 43, 214), 2, 64, 46);
        flash = 0.35f; flashColor = rgb(255, 43, 214);
        events |= EV_MILESTONE;
      }
    }
  }

  // Is there a pad under tile-x at this lane (optionally looking ahead in time)?
  bool padUnder(const Lane &L, float x, float ahead = 0, float margin = 0) const {
    float c = x + 0.5f;
    for (int i = 0; i < L.count; ++i) {
      if (L.sunk(i)) continue;
      float l = L.objX(i, ahead);
      if (c >= l + margin && c <= l + L.len - margin) return true;
    }
    return false;
  }
  bool vehicleHits(const Lane &L, float x, float ahead = 0, float pad = 0) const {
    float c = x + 0.5f;
    if (L.type == ROAD) {
      for (int i = 0; i < L.count; ++i) {
        float l = L.objX(i, ahead);
        if (c > l + 0.12f - HALF_W - pad && c < l + L.len - 0.12f + HALF_W + pad) return true;
      }
    } else if (L.type == RAIL && L.trainOn) {
      float l = L.trainX + L.dir * TRAIN_SPEED * ahead;
      if (c > l - HALF_W - pad && c < l + TRAIN_LEN + HALF_W + pad) return true;
    }
    return false;
  }

  void playerStep(float dt) {
    if (death != D_NONE) return;
    if (hopping) {
      hopT += dt / HOP_TIME;
      if (hopT >= 1) land();
      else { float t = hopT; px = fx + (tx - fx) * t; py = fromRow + (toRow - fromRow) * t; }
      if (!hopping && queued != NONE) { Dir q = queued; queued = NONE; requestHop(q); }
    } else {
      Lane &L = lane(row);
      if (L.type == STREAM) px += L.dir * L.speed * dt;
    }
    // hazards
    int r = hopping ? (hopT < 0.5f ? fromRow : toRow) : row;
    Lane &L = lane(r);
    if (vehicleHits(L, px)) { die(L.type == RAIL ? D_TRAIN : D_CAR); return; }
    if (!hopping && L.type == STREAM) {
      if (px < -0.45f || px > COLS - 0.55f) { die(D_SWEPT); return; }
      if (!padUnder(L, px)) { die(D_WATER); return; }
    }
    if (chaseOn && py < chaseRow - 0.2f) die(D_CHASE);
  }

  // Simple look-ahead pilot for the attract mode on the menu.
  void autopilot(float dt) {
    if (hopping || death != D_NONE) return;
    aiWait -= dt;
    if (aiWait > 0) return;
    aiWait = 0.06f;
    auto safeAt = [&](int r, float x) {
      Lane &L = lane(r);
      if (L.type == PLAZA) return !((L.blocked >> int(roundf(x))) & 1);
      if (L.type == STREAM) return padUnder(L, x, HOP_TIME, 0.3f) && padUnder(L, x + L.dir * L.speed * 0.6f, HOP_TIME + 0.6f, 0.2f);
      if (L.type == RAIL) return !L.trainOn && L.trainWait > 1.4f;
      for (float t = 0; t <= 0.7f; t += 0.1f) if (vehicleHits(L, x, t, 0.35f)) return false;
      return true;
    };
    Lane &next = lane(row + 1);
    float nx = next.type == STREAM ? px : roundf(px);
    if (safeAt(row + 1, nx)) { requestHop(UP); aiStuck = 0; return; }
    Lane &cur = lane(row);
    aiStuck += 0.06f;
    // drifting toward an edge on a pad, or stuck too long: try a sideways hop
    if ((cur.type == STREAM && (px < 1.2f || px > COLS - 2.2f)) || aiStuck > 1.5f) {
      Dir d = px < COLS / 2.0f ? RIGHT : LEFT;
      float sx = px + (d == RIGHT ? 1 : -1);
      if (cur.type == STREAM ? padUnder(cur, sx, HOP_TIME, 0.25f) : safeAt(row, sx)) { requestHop(d); aiStuck = 0; }
    }
    // standing on a road or rail is dangerous: retreat
    if ((cur.type == ROAD || cur.type == RAIL) && !safeAt(row, px) && safeAt(row - 1, roundf(px))) requestHop(DOWN);
  }

  // ---------------------------------------------------------------- main tick
  void update(float dt, Dir input, bool pausePressed, bool okPressed, bool quit, bool menuTap) {
    events = 0;
    clock += dt; stateT += dt;
    if (state == PAUSED) {
      if (okPressed && stateT > 0.2f) { state = PLAY; stateT = 0; }
      if (quit) { state = TITLE; stateT = 0; reset(); }
      return;
    }
    if (state == RESULTS) {
      if (stateT > 0.7f && okPressed) start();
      else if (stateT > 0.7f && menuTap) { state = TITLE; stateT = 0; reset(); }
    }
    ensure(int(camY) + 14);
    for (int r = int(floorf(camY)) - 3; r <= int(camY) + 12; ++r) lane(r).update(dt);

    if (state == TITLE) {
      autopilot(dt);
      playerStep(dt);
      if (death != D_NONE && shake < 0.5f) { reset(); }
    } else if (state == PLAY) {
      if (pausePressed && !hopping) { state = PAUSED; stateT = 0; return; }
      requestHop(input);
      playerStep(dt);
      if (chaseOn) {
        float speed = fminf(1.15f, 0.32f + maxRow * 0.0045f);
        chaseRow += speed * dt;
        if (chaseRow < maxRow - 5.0f) chaseRow = maxRow - 5.0f;
      }
    } else if (state == DYING) {
      if (stateT > 1.4f) { state = RESULTS; stateT = 0; }
    }

    // camera keeps the player in the lower third and eases there
    float target = py - 2.4f;
    if (target < -2.2f) target = -2.2f;
    camY += (target - camY) * clampf(dt * 6, 0, 1);

    // springs, shake, particles
    squashV += (-squash * 260 - squashV * 16) * dt;
    squash = clampf(squash + squashV * dt, -0.5f, 0.5f);
    bumpT = bumpT > 0 ? bumpT - dt * 7 : 0;
    shake *= expf(-dt * 7); if (shake < 0.1f) shake = 0;
    shakeX = (frand() * 2 - 1) * shake; shakeY = (frand() * 2 - 1) * shake;
    flash = flash > 0 ? flash - dt * 3 : 0;
    for (auto &p : part) if (p.life > 0) { p.life -= dt; p.vy += p.grav * dt; p.x += p.vx * dt; p.y += p.vy * dt; }
    for (auto &p : pop) if (p.life > 0) { p.life -= dt * 0.9f; p.y -= dt * 18; }
  }
};

}  // namespace hop
