// NEON RUN game simulation. No hardware calls: the firmware feeds it an Input
// each tick, and a desktop harness can run it headless.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"

namespace nr {

using gfx::rgb;

// ---- world scale (OutRun-style segment projection) ----
constexpr float SEG_LEN = 200;     // world units per road segment
constexpr float ROAD_W = 1000;     // half road width
constexpr float CAM_H = 1000;      // camera height above the road
constexpr float CAM_DEPTH = 0.84f; // 1/tan(fov/2), ~100 degree FOV
constexpr float PLAYER_DZ = CAM_H * CAM_DEPTH;  // ship sits this far ahead of the camera
constexpr int DRAW = 72;           // segments drawn
constexpr int HORIZON = 50;        // screen row of the horizon on flat ground
constexpr float GRAVITY = 5200;
constexpr float FLIP_TIME = 0.42f;
constexpr float BOOST_ADD = 2600;
constexpr float RAMP_LEN = 5;      // segments
constexpr float RAMP_H = 380;
constexpr float SHIP_HALF = 0.17f;
constexpr float WALL_HALF = 0.30f;
constexpr float TIME_START = 40;   // seconds on the clock at the start
constexpr float HIT_PENALTY = 3;
constexpr int CHECKPOINT_SEGS = 300;
constexpr int MAX_ENT = 80, MAX_PART = 110, MAX_POP = 6, MAX_RAMP = 4;
constexpr float LANES[3] = {-0.66f, 0.0f, 0.66f};

inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float approach(float v, float target, float step) {
  return v < target ? (v + step > target ? target : v + step) : (v - step < target ? target : v - step);
}
inline float easeOutBack(float t) { float c = 1.70158f, u = t - 1; return 1 + (c + 1) * u * u * u + c * u * u; }

// Endless procedural track. Curves have dead zones so real straights exist.
inline float trackCurve(float n) {
  float s = 0.62f * sinf(n * 0.0127f) + 0.38f * sinf(n * 0.0311f + 1.3f);
  float a = fabsf(s);
  a = a < 0.22f ? 0 : (a - 0.22f) / 0.78f;
  a = a * a * (3 - 2 * a);
  return (s < 0 ? -a : a) * 4.2f;
}
inline float trackHill(float n) {
  return 1500 * sinf(n * 0.0165f) + 600 * sinf(n * 0.041f + 0.7f);
}

enum EntType : uint8_t { E_NONE, E_ORB, E_AIRORB, E_WALL, E_LOW, E_PAD, E_GEM, E_MAGNET };
struct Entity { uint8_t type; int seg; float x; float phase; };
struct Particle { float x, y, vx, vy, life, max, grav; uint16_t color; uint8_t size; bool add; };
struct Popup { float x, y, life; char text[16]; uint16_t color; uint8_t scale; };

enum State : uint8_t { TITLE, COUNTDOWN, PLAY, PAUSED, CRASH, RESULTS };

// One tick of player intent, already debounced and shaped by the firmware.
struct Input {
  float steer = 0;     // -1..1 (buttons + tilt)
  bool boost = false;  // L+R chord held
  bool ok = false;     // OK pressed this tick
  bool okLong = false; // OK held past the long-press threshold (fires once)
  bool left = false, right = false;  // L / R pressed this tick (menu use)
  bool quit = false;   // L+R long hold (from pause)
  int dash = 0;        // -1 / +1 when a double tap happened this tick
};

enum Event : uint32_t {
  EV_ORB = 1, EV_HIT = 2, EV_TRICK = 4, EV_LAND = 8, EV_PAD = 16, EV_NEAR = 32,
  EV_DEAD = 64, EV_WIPEOUT = 128, EV_DASH = 256, EV_GO = 512, EV_TICK = 1024, EV_GEM = 2048, EV_MAGNET = 4096, EV_CHECK = 8192
};

struct Camera { float x, y, z; };

struct Game {
  // ---- persistent-ish ----
  uint32_t best = 0;
  bool tiltOn = false, imuOK = false, newBest = false;
  // Motion calibration overlay, driven by the firmware.
  const char *calibText = nullptr, *calibSub = nullptr; float calibMeter = 0; int calibStep = 0;

  // ---- run state ----
  State state = TITLE;
  float stateT = 0, runT = 0, clock = 0;
  float z = 0, speed = 0, x = 0, vx = 0, steerSm = 0;
  float h = 0, vy = 0; bool air = false, fromRamp = false;
  bool trick = false, flipQueued = false; float spin = 0, spinDir = 1, lastFlipEnd = -9, airT = 0;
  int flips = 0;
  float energy = 60;
  float timeLeft = TIME_START, timeGainT = 0, timeLossT = 0, magnetT = 0;
  int nextCheckpoint = CHECKPOINT_SEGS;
  float score = 0; int mult = 1, orbChain = 0; float multT = 0, multPulse = 0;
  float invuln = 0, dashT = 0; int dashDir = 0;
  float padBoost = 0; bool boosting = false;
  float hitstop = 0, timeScale = 1, shake = 0, shakeX = 0, shakeY = 0;
  float flash = 0; uint16_t flashColor = 0xFFFF;
  float squash = 0, squashV = 0, bank = 0;
  float bg = 0;                  // background parallax accumulator
  float countdown = 0; int lastCount = 4;
  float displayScore = 0;
  int statFlips = 0, statOrbs = 0, statNear = 0, statBestCombo = 1, statGems = 0, statBestChain = 0;
  uint32_t events = 0;
  Camera cam{0, CAM_H, 0};

  Entity ent[MAX_ENT];
  int rampSeg[MAX_RAMP];
  int nextSpawn = 0;
  uint32_t rng = 0x9E3779B9u;
  Particle part[MAX_PART]; int partHead = 0;
  Popup pop[MAX_POP]; int popHead = 0;

  Game() { resetWorld(); }

  // ---------------------------------------------------------------- utils
  uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
  float frand() { return (rnd() & 0xFFFFFF) / 16777216.0f; }
  float frange(float a, float b) { return a + (b - a) * frand(); }
  int irange(int a, int b) { return a + int(rnd() % uint32_t(b - a + 1)); }

  float difficulty() const { return clampf(runT / 210.0f, 0, 1); }
  float cruise() const { return 3800 + 2200 * difficulty(); }
  float maxSpeed() const { return cruise() + BOOST_ADD; }

  float rampY(float n) const {
    for (int i = 0; i < MAX_RAMP; ++i) {
      if (rampSeg[i] < 0) continue;
      float d = n - rampSeg[i];
      if (d >= 0 && d < RAMP_LEN) return RAMP_H * d / RAMP_LEN;
    }
    return 0;
  }
  bool isRamp(int seg) const {
    for (int i = 0; i < MAX_RAMP; ++i)
      if (rampSeg[i] >= 0 && seg >= rampSeg[i] && seg < rampSeg[i] + RAMP_LEN) return true;
    return false;
  }
  float groundY(float n) const { return trackHill(n) + rampY(n); }

  // ---------------------------------------------------------------- fx
  void spawnParticle(float px, float py, float pvx, float pvy, float life, uint16_t c, uint8_t size = 1, float grav = 0, bool additive = true) {
    Particle &p = part[partHead]; partHead = (partHead + 1) % MAX_PART;
    p.x = px; p.y = py; p.vx = pvx; p.vy = pvy; p.life = p.max = life; p.color = c; p.size = size; p.grav = grav; p.add = additive;
  }
  void burst(float px, float py, int n, uint16_t c, float spd, float life, float grav = 0, uint8_t size = 1) {
    for (int i = 0; i < n; ++i) {
      float a = frand() * 6.2831853f, s = spd * (0.3f + 0.7f * frand());
      spawnParticle(px, py, cosf(a) * s, sinf(a) * s, life * (0.6f + 0.4f * frand()), c, size, grav);
    }
  }
  void popup(const char *t, uint16_t c, uint8_t scale = 1, float px = -1, float py = -1) {
    Popup &p = pop[popHead]; popHead = (popHead + 1) % MAX_POP;
    strncpy(p.text, t, sizeof(p.text) - 1); p.text[sizeof(p.text) - 1] = 0;
    float sx, sy; shipScreen(sx, sy);
    p.x = px < 0 ? sx : px; p.y = py < 0 ? sy - 18 : py; p.life = 1.0f; p.color = c; p.scale = scale;
    for (int pass = 0; pass < 3; ++pass)
      for (const auto &o : pop)
        if (&o != &p && o.life > 0.45f && fabsf(o.y - p.y) < 9 * o.scale) p.y = o.y - 9 * scale - 1;
    if (p.y < 22) p.y = 22;
  }
  void addShake(float s) { if (s > shake) shake = s; }
  void doFlash(uint16_t c, float s) { flashColor = c; if (s > flash) flash = s; }

  // Screen-space position of the ship (centre of the hull).
  void shipScreen(float &sx, float &sy) const {
    float scale = CAM_DEPTH / PLAYER_DZ;
    float wy = groundY(z / SEG_LEN) + h + 70;
    sx = 64 + scale * (x * ROAD_W - cam.x) * 64;
    sy = HORIZON - scale * (wy - cam.y) * 64;
  }
  void groundScreen(float &sx, float &sy) const {
    float scale = CAM_DEPTH / PLAYER_DZ;
    sx = 64 + scale * (x * ROAD_W - cam.x) * 64;
    sy = HORIZON - scale * (groundY(z / SEG_LEN) - cam.y) * 64;
  }

  // ---------------------------------------------------------------- world gen
  void clearWorld() {
    for (auto &e : ent) e.type = E_NONE;
    for (auto &r : rampSeg) r = -1000;
    for (auto &p : part) p.life = 0;
    for (auto &p : pop) p.life = 0;
  }
  void resetWorld() {
    clearWorld();
    z = 0; speed = 0; x = 0; vx = 0; steerSm = 0; h = 0; vy = 0; air = false; trick = false; flipQueued = false;
    spin = 0; flips = 0; energy = 60; timeLeft = TIME_START; timeGainT = timeLossT = magnetT = 0;
    nextCheckpoint = CHECKPOINT_SEGS; score = 0; displayScore = 0; mult = 1; orbChain = 0; multT = 0;
    invuln = 0; dashT = 0; padBoost = 0; hitstop = 0; timeScale = 1; shake = 0; flash = 0; squash = 0; squashV = 0;
    runT = 0; nextSpawn = 30; statFlips = statOrbs = statNear = statGems = statBestChain = 0; statBestCombo = 1; newBest = false; bank = 0;
    cam = {0, groundY(0) + CAM_H, -PLAYER_DZ};
  }
  Entity *addEnt(EntType t, int seg, float ex) {
    for (auto &e : ent) if (e.type == E_NONE) { e.type = t; e.seg = seg; e.x = ex; e.phase = frand() * 6.28f; return &e; }
    return nullptr;
  }
  void addRamp(int seg) {
    for (auto &r : rampSeg) if (r < int(z / SEG_LEN) - 10) { r = seg; return; }
  }
  // Lay down one pattern starting at seg; returns its length in segments.
  // Most patterns are things to gather; hazards are seasoning, not the meal.
  int spawnPattern(int s) {
    float d = difficulty();
    int lane = irange(0, 2), other = (lane + irange(1, 2)) % 3, third = 3 - lane - other;
    int roll = irange(0, 99);
    bool hazards = d > 0.08f || state == TITLE;
    if (irange(0, 99) < 8) {                 // power-up
      addEnt(magnetT <= 0 && irange(0, 1) ? E_MAGNET : E_GEM, s + 2, LANES[lane]);
      if (hazards && d > 0.4f) addEnt(E_WALL, s + 2, LANES[other]);
      return 6;
    }
    if (roll < 18) {                         // straight line
      for (int i = 0; i < 8; ++i) addEnt(E_ORB, s + i * 2, LANES[lane]);
      return 16;
    } else if (roll < 30) {                  // sweeping slalom: tilt-steering heaven
      for (int i = 0; i < 11; ++i) addEnt(E_ORB, s + i * 2, 0.7f * sinf(i * 0.6f + lane * 2.1f));
      return 22;
    } else if (roll < 40) {                  // staircase across the lanes
      static const int8_t steps[9] = {0, 0, 1, 1, 2, 2, 1, 1, 0};
      bool flip = lane & 1;
      for (int i = 0; i < 9; ++i) addEnt(E_ORB, s + i * 2, LANES[flip ? 2 - steps[i] : steps[i]]);
      return 18;
    } else if (roll < 48) {                  // twin lines, gem waiting in the third lane
      for (int i = 0; i < 6; ++i) { addEnt(E_ORB, s + i * 2, LANES[lane]); addEnt(E_ORB, s + i * 2, LANES[other]); }
      addEnt(E_GEM, s + 13, LANES[third]);
      return 14;
    } else if (roll < 56) {                  // diamond: lines split apart and rejoin
      for (int i = 0; i < 8; ++i) {
        float w = 0.66f * sinf(i * 3.14159f / 7);
        addEnt(E_ORB, s + i * 2, -w);
        if (w > 0.05f) addEnt(E_ORB, s + i * 2, w);
      }
      return 16;
    } else if (roll < 68) {                  // ramp with an air arc and a gem at the top
      addRamp(s);
      int land = int(3 + speed / 2000);
      for (int i = 0; i < 5; ++i) addEnt(i == 2 ? E_GEM : E_AIRORB, s + int(RAMP_LEN) + 2 + i * land / 2, LANES[lane]);
      for (int i = 0; i < 3; ++i) addEnt(E_ORB, s - 6 + i * 2, LANES[lane]);
      return int(RAMP_LEN) + 20;
    } else if (roll < 76) {                  // boost pad into a long line
      addEnt(E_PAD, s, LANES[lane]); addEnt(E_PAD, s + 1, LANES[lane]);
      for (int i = 0; i < 7; ++i) addEnt(E_ORB, s + 5 + i * 2, LANES[lane]);
      return 19;
    } else if (roll < 84 && hazards) {       // hop barrier with air orbs over it
      for (int i = 0; i < 3; ++i) addEnt(E_LOW, s, LANES[i]);
      for (int i = -1; i <= 1; ++i) addEnt(E_AIRORB, s + i * 2, LANES[lane]);
      return 8;
    } else if (roll < 94 && hazards) {       // gem tucked just behind a wall
      addEnt(E_WALL, s, LANES[lane]);
      addEnt(E_GEM, s + 4, LANES[lane]);
      for (int i = 0; i < 4; ++i) addEnt(E_ORB, s - 3 + i * 2, LANES[other]);
      return 10;
    } else if (hazards && d > 0.35f) {        // wall slalom, orbs on the safe side
      for (int i = 0; i < 3; ++i) addEnt(E_WALL, s + i * 6, LANES[(lane + i) % 2 == 0 ? 0 : 2]);
      for (int i = 0; i < 9; ++i) addEnt(E_ORB, s + i * 2, LANES[(lane + i / 3) % 2 == 0 ? 2 : 0]);
      return 18;
    } else {
      for (int i = 0; i < 6; ++i) addEnt(E_ORB, s + i * 2, LANES[lane]);
      return 12;
    }
  }
  void spawnAhead() {
    int cur = int(z / SEG_LEN);
    for (auto &e : ent) if (e.type != E_NONE && e.seg < cur - 2) e.type = E_NONE;
    while (nextSpawn < cur + DRAW + 4) {
      int len = spawnPattern(nextSpawn);
      float d = difficulty();
      nextSpawn += len + int(lerpf(9, 5, d)) + irange(0, 3);
    }
  }

  // ---------------------------------------------------------------- flow
  void startRun() {
    uint32_t keepRng = rng;
    resetWorld();
    rng = keepRng ^ 0xA5A5A5A5u;
    state = COUNTDOWN; stateT = 0; countdown = 3.0f; lastCount = 4;
  }

  void hit() {
    if (invuln > 0 || dashT > 0) return;
    timeLeft -= HIT_PENALTY; timeLossT = 1;
    speed *= 0.5f; mult = 1; orbChain = 0; multT = 0;
    invuln = 1.2f; hitstop = 0.08f;
    addShake(6); doFlash(rgb(255, 30, 60), 0.6f);
    float sx, sy; shipScreen(sx, sy);
    burst(sx, sy, 22, rgb(255, 120, 40), 90, 0.6f, 120, 1);
    burst(sx, sy, 8, rgb(255, 255, 255), 60, 0.3f);
    popup("-3 SEC", rgb(255, 80, 90));
    events |= EV_HIT;
  }
  void addTime(float t) { timeLeft += t; timeGainT = 1; }
  void timeUp() {
    timeLeft = 0; state = CRASH; stateT = 0; timeScale = 0.6f;
    addShake(4); doFlash(0xFFFF, 0.8f);
    events |= EV_DEAD;
    newBest = uint32_t(score) > best;
    if (newBest) best = uint32_t(score);
  }

  // Returns true if the multiplier actually went up.
  bool comboUp(int n) {
    int before = mult;
    mult = mult + n > 8 ? 8 : mult + n; multT = 0;
    if (mult > before) multPulse = 1;
    if (mult > statBestCombo) statBestCombo = mult;
    return mult > before;
  }

  void land() {
    char buf[16];
    air = false; h = 0;
    float impact = clampf(-vy / 3200, 0.15f, 1);
    squashV = -impact * 9; addShake(1 + impact * 2.5f);
    float gx, gy; groundScreen(gx, gy);
    for (int i = 0; i < 14; ++i)
      spawnParticle(gx + frange(-12, 12), gy - 1, frange(-60, 60), frange(-40, -5), 0.45f, rgb(180, 120, 255), 1, 90);
    events |= EV_LAND;
    if (trick && spin > 0.2f && spin < 0.82f) {        // botched rotation
      speed *= 0.55f; mult = 1; orbChain = 0; trick = false;
      addShake(6); doFlash(rgb(255, 140, 0), 0.5f);
      popup("WIPEOUT", rgb(255, 150, 40), 1);
      events |= EV_WIPEOUT;
    } else {
      if (trick) { flips++; trick = false; lastFlipEnd = airT; }
      if (flips > 0) {
        bool late = airT - lastFlipEnd < 0.14f;
        int pts = 150 * flips * flips * mult * (late ? 3 : 2) / 2;
        score += pts; energy = clampf(energy + 18 * flips, 0, 100);
        comboUp(flips);
        statFlips += flips;
        snprintf(buf, sizeof buf, flips > 1 ? "%dX FLIP" : "FLIP!", flips);
        popup(buf, rgb(255, 60, 220), flips > 1 ? 2 : 1);
        snprintf(buf, sizeof buf, late ? "LATE! +%d" : "+%d", pts);
        popup(buf, rgb(255, 230, 90), 1, -1, gy - 46);
        doFlash(0xFFFF, late ? 0.6f : 0.35f);
        events |= EV_TRICK;
      } else if (fromRamp) {
        score += 25 * mult; popup("+25", rgb(200, 200, 255));
      }
    }
    flips = 0; spin = 0; fromRamp = false; flipQueued = false;
  }

  void collide(float oldZ) {
    char buf[16];
    for (auto &e : ent) {
      if (e.type == E_NONE) continue;
      float ez = e.seg * SEG_LEN;
      if (!(oldZ < ez && z >= ez)) continue;
      float dx = fabsf(x - e.x);
      switch (e.type) {
        case E_ORB: case E_AIRORB: {
          bool high = e.type == E_AIRORB;
          bool magnet = magnetT > 0;
          float reach = magnet ? 0.95f : (boosting ? 0.42f : 0.32f);
          if (dx < reach && (magnet || (high ? h > 300 : h < 380))) {
            e.type = E_NONE; orbChain++; statOrbs++;
            if (orbChain > statBestChain) statBestChain = orbChain;
            score += (high ? 30 : 10) * mult; energy = clampf(energy + (high ? 10 : 6), 0, 100);
            if (state == PLAY) addTime(high ? 0.25f : lerpf(0.12f, 0.08f, difficulty()));
            float sx, sy; shipScreen(sx, sy);
            burst(sx, sy - 6, 9, high ? rgb(255, 120, 230) : rgb(255, 220, 60), 70, 0.4f);
            if (orbChain % 20 == 0) {          // long unbroken chains buy time
              comboUp(1);
              if (state == PLAY) addTime(2);
              snprintf(buf, sizeof buf, "CHAIN %d +2S", orbChain);
              popup(buf, rgb(0, 240, 255), 1, sx, sy - 40);
            } else if (orbChain % 5 == 0 && comboUp(1)) {
              snprintf(buf, sizeof buf, "x%d", mult);
              popup(buf, rgb(0, 240, 255), 2, sx, sy - 40);
            }
            events |= EV_ORB;
          } else if (state == PLAY) {
            if (orbChain >= 10) popup("CHAIN BROKEN", rgb(150, 140, 200));
            orbChain = 0;
          }
        } break;
        case E_GEM:
          if (dx < (magnetT > 0 ? 0.95f : 0.4f) && (magnetT > 0 || h < 900)) {
            e.type = E_NONE; statGems++;
            score += 250 * mult; if (state == PLAY) addTime(2);
            float sx, sy; shipScreen(sx, sy);
            burst(sx, sy - 6, 18, rgb(80, 255, 255), 90, 0.6f);
            popup("GEM +2 SEC", rgb(80, 255, 255), 1);
            doFlash(rgb(60, 220, 255), 0.4f); events |= EV_GEM;
          }
          break;
        case E_MAGNET:
          if (dx < 0.45f && h < 900) {
            e.type = E_NONE; magnetT = 10;
            popup("MAGNET!", rgb(255, 80, 255), 2);
            doFlash(rgb(255, 60, 255), 0.4f); events |= EV_MAGNET;
          }
          break;
        case E_PAD:
          if (dx < 0.4f && !air) {
            if (padBoost <= 0) popup("BOOST!", rgb(0, 240, 255));
            padBoost = 1.4f; speed += 1000; addShake(2); events |= EV_PAD;
          }
          break;
        case E_WALL: case E_LOW: {
          float overlap = WALL_HALF + SHIP_HALF;
          if (dx < overlap) {
            if (e.type == E_LOW && h > 130) { score += 20 * mult; popup("HOP +20", rgb(255, 200, 80)); break; }
            if (dashT > 0) { score += 60 * mult; popup("PHASE!", rgb(255, 80, 255)); comboUp(1); break; }
            if (invuln > 0) break;
            hit();
          } else if (e.type == E_WALL && dx < overlap + 0.16f && invuln <= 0 && state == PLAY) {
            statNear++; score += 50 * mult; energy = clampf(energy + 5, 0, 100);
            comboUp(1); popup("CLOSE!", rgb(0, 255, 200)); events |= EV_NEAR;
          }
        } break;
        default: break;
      }
    }
  }

  // Autopilot for the attract mode on the title screen.
  Input autopilot() {
    Input in;
    int cur = int(z / SEG_LEN), look = 10 + int(speed / 450);
    float best = 1e9; int bestLane = 1;
    for (int l = 0; l < 3; ++l) {
      float cost = fabsf(LANES[l] - x) * 2;
      for (auto &e : ent) {
        if (e.type == E_NONE || e.seg < cur || e.seg > cur + look) continue;
        if (fabsf(e.x - LANES[l]) > 0.3f) continue;
        if (e.type == E_WALL) cost += 100 - (e.seg - cur);
        if (e.type == E_ORB || e.type == E_AIRORB) cost -= 3;
        if (e.type == E_GEM || e.type == E_MAGNET) cost -= 12;
      }
      if (cost < best) { best = cost; bestLane = l; }
    }
    float target = LANES[bestLane];
    in.steer = clampf((target - x) * 4, -1, 1);
    for (auto &e : ent)
      if (e.type == E_LOW && e.seg > cur && e.seg <= cur + 3 && !air) in.ok = true;
    if (air && !trick && flips == 0 && vy > 0) in.ok = true;
    in.boost = energy > 70;
    return in;
  }

  void physics(float dt, const Input &in) {
    char cpBuf[16];
    float d = difficulty();
    (void)d;
    // --- speed ---
    bool manual = in.boost && energy > 0;
    boosting = manual || padBoost > 0;
    if (manual && padBoost <= 0) energy = clampf(energy - 28 * dt, 0, 100);
    padBoost = padBoost > 0 ? padBoost - dt : 0;
    bool offroad = fabsf(x) > 1.0f;
    float target = cruise() * (offroad ? 0.6f : 1.0f) + (boosting ? BOOST_ADD : 0);
    if (state == COUNTDOWN) target = 0;
    float rate = speed < target ? (boosting ? 2.6f : 1.1f) : 1.6f;
    speed += (target - speed) * clampf(rate * dt, 0, 1);

    // --- steering with eased lateral velocity ---
    float st = in.steer;
    float stRate = (st * steerSm < 0 || fabsf(st) < fabsf(steerSm)) ? 12.0f : 7.0f;
    steerSm = approach(steerSm, st, stRate * dt);
    float sp = clampf(speed / 9000, 0, 1.3f);
    float vxT = steerSm * (air ? 1.6f : 2.5f) * (0.45f + 0.55f * fminf(sp, 1));
    vx += (vxT - vx) * clampf(dt * (air ? 6 : 14), 0, 1);
    if (dashT > 0) { dashT -= dt; vx = dashDir * 5.2f; }
    float curve = trackCurve(z / SEG_LEN);
    if (!air) x -= curve * sp * sp * 0.2f * dt;
    x += vx * dt;
    bank += (clampf(-vx * 0.16f, -0.5f, 0.5f) - bank) * clampf(dt * 10, 0, 1);
    if (fabsf(x) > 1.24f) {                      // grind the barrier
      x = x > 0 ? 1.24f : -1.24f; vx = 0;
      speed *= 1 - 1.2f * dt; addShake(1.2f);
      float sx, sy; groundScreen(sx, sy);
      for (int i = 0; i < 2; ++i)
        spawnParticle(sx + (x > 0 ? 12 : -12), sy - 4, frange(-30, 30) - (x > 0 ? 40 : -40), frange(-90, -30), 0.35f, rgb(255, 200, 80), 1, 260);
    }
    if (offroad && !air && int(clock * 30) % 2 == 0) {
      float sx, sy; groundScreen(sx, sy);
      spawnParticle(sx + frange(-8, 8), sy - 1, frange(-20, 20), frange(-50, -10), 0.3f, rgb(150, 60, 220), 1, 120);
    }

    // --- forward motion, ramps, airtime ---
    float oldZ = z;
    z += speed * dt;
    int seg = int(z / SEG_LEN);
    for (auto &r : rampSeg) {
      float end = (r + RAMP_LEN) * SEG_LEN;
      if (!air && oldZ < end && z >= end) {
        air = true; fromRamp = true; h = RAMP_H; vy = 1700 + speed * 0.16f; airT = 0; flips = 0; trick = false;
        addShake(2); popup("AIR!", rgb(255, 230, 90));
      }
    }
    if (in.ok && state == PLAY) {
      if (!air) { air = true; vy = 1650; h = 1; airT = 0; flips = 0; trick = false; fromRamp = false; squashV = 4; }
      else if (!trick) { trick = true; spin = 0; spinDir = steerSm < -0.2f ? -1.f : 1.f; }
      else flipQueued = true;
    }
    if (air) {
      airT += dt;
      vy -= GRAVITY * dt; h += vy * dt;
      if (trick) {
        spin += dt / FLIP_TIME;
        if (spin >= 1) {
          flips++; lastFlipEnd = airT; spin = 0;
          trick = flipQueued; flipQueued = false;
          float sx, sy; shipScreen(sx, sy);
          burst(sx, sy, 8, rgb(255, 80, 230), 50, 0.3f);
        }
      }
      if (h <= 0 && vy < 0) land();
    }
    (void)seg;

    collide(oldZ);

    // --- scoring + combo decay ---
    if (magnetT > 0) magnetT -= dt;
    if (state == PLAY) {
      timeLeft -= dt * lerpf(1.0f, 1.5f, difficulty());   // the clock runs faster as you go
      if (z >= nextCheckpoint * SEG_LEN) {
        float bonus = roundf(lerpf(6, 3, difficulty()));
        addTime(bonus);
        snprintf(cpBuf, sizeof cpBuf, "+%d SEC", int(bonus));
        popup("CHECKPOINT", rgb(255, 230, 90), 1, 64, 30);
        popup(cpBuf, rgb(120, 255, 160), 2, 64, 42);
        doFlash(rgb(255, 230, 90), 0.35f); events |= EV_CHECK;
        nextCheckpoint += CHECKPOINT_SEGS;
      }
      if (timeLeft <= 0) timeUp();
      score += speed * dt * 0.01f * mult;
      runT += dt;
      multT += dt;
      if (multT > 7 && mult > 1) { mult--; multT = 0; }
    }
    if (invuln > 0) invuln -= dt;
  }

  // Camera, springs, particles: everything visual that should keep moving
  // during hit-stop and slow motion.
  void updateFx(float dt) {
    multPulse = multPulse > 0 ? multPulse - dt * 3 : 0;
    timeGainT = timeGainT > 0 ? timeGainT - dt * 4 : 0;
    timeLossT = timeLossT > 0 ? timeLossT - dt * 1.5f : 0;
    // landing squash spring
    squashV += (-squash * 180 - squashV * 14) * dt;
    squash += squashV * dt;
    squash = clampf(squash, -0.6f, 0.6f);
    shake = shake * expf(-dt * 7);
    if (shake < 0.05f) shake = 0;
    shakeX = (frand() * 2 - 1) * shake; shakeY = (frand() * 2 - 1) * shake;
    flash = flash > 0 ? flash - dt * 3.5f : 0;
    for (auto &p : part) {
      if (p.life <= 0) continue;
      p.life -= dt; p.vy += p.grav * dt; p.x += p.vx * dt; p.y += p.vy * dt;
    }
    for (auto &p : pop) if (p.life > 0) { p.life -= dt * 0.9f; p.y -= dt * 22; }
  }

  void updateCamera(float dt) {
    // The camera lags slightly behind the ship laterally and only partly
    // follows it into the air, so motion reads as weight and lift.
    cam.x += (x * ROAD_W - cam.x) * clampf(dt * 9, 0, 1);
    float gy = groundY(z / SEG_LEN);
    float targetY = gy + CAM_H + h * 0.55f;
    cam.y += (targetY - cam.y) * clampf(dt * 12, 0, 1);
    cam.z = z - PLAYER_DZ;
    float curve = trackCurve(z / SEG_LEN);
    bg += curve * speed * dt * 0.0011f;
  }

  void exhaust(float dt) {
    float sx, sy; shipScreen(sx, sy);
    float sp = speed / 9000;
    int n = boosting ? 3 : (sp > 0.2f ? 1 : 0);
    for (int i = 0; i < n; ++i) {
      float side = (rnd() & 1) ? 4.5f : -4.5f;
      uint16_t c = boosting ? ((rnd() & 1) ? rgb(0, 240, 255) : rgb(255, 255, 255)) : rgb(255, 60, 200);
      spawnParticle(sx + side + frange(-1, 1), sy + 6, frange(-12, 12) - vx * 10, frange(25, 60) * (0.5f + sp), boosting ? 0.32f : 0.22f, c);
    }
    (void)dt;
  }

  // ---------------------------------------------------------------- main tick
  void update(float dt, Input in) {
    events = 0;
    clock += dt;
    stateT += dt;
    if (hitstop > 0) { hitstop -= dt; updateFx(dt * 0.3f); return; }

    switch (state) {
      case TITLE: {
        Input ai = autopilot();
        bool startPressed = in.ok;
        if (startPressed) { startRun(); events |= EV_TICK; break; }
        if (speed < 1) speed = cruise();
        invuln = 1;                 // attract mode never crashes
        state = PLAY;               // reuse the play physics for attract
        physics(dt, ai);
        state = TITLE;
        timeLeft = TIME_START; runT = 40;  // mid-difficulty scenery
        score = 0; mult = 1;
        for (auto &p : pop) p.life = 0;
        exhaust(dt);
      } break;
      case COUNTDOWN: {
        countdown -= dt;
        int c = int(ceilf(countdown));
        if (c != lastCount && c > 0) { lastCount = c; events |= EV_TICK; }
        physics(dt, Input{});
        if (countdown <= 0) { state = PLAY; stateT = 0; speed = 2500; events |= EV_GO; popup("GO!", rgb(0, 255, 160), 3, 64, 40); addShake(2); }
      } break;
      case PLAY: {
        if (in.okLong && !air) { state = PAUSED; stateT = 0; break; }
        if (in.dash && dashT <= 0 && energy >= 10) {
          dashT = 0.16f; dashDir = in.dash; energy -= 10; invuln = invuln > 0.3f ? invuln : 0.3f;
          events |= EV_DASH; addShake(1.5f);
        }
        physics(dt, in);
        exhaust(dt);
      } break;
      case PAUSED:
        if (in.ok && stateT > 0.2f) { state = PLAY; stateT = 0; }
        if (in.quit) { state = TITLE; stateT = 0; resetWorld(); }
        updateFx(dt);
        return;
      case CRASH: {
        timeScale = lerpf(0.7f, 0.0f, clampf(stateT / 1.6f, 0, 1));
        Input none; physics(dt * timeScale, none);
        if (stateT > 1.8f) { state = RESULTS; stateT = 0; displayScore = 0; }
      } break;
      case RESULTS:
        displayScore = fminf(score, displayScore + (score / 1.2f + 50) * dt);
        if (stateT > 0.8f && in.ok) { startRun(); events |= EV_TICK; }
        else if (stateT > 0.8f && (in.left || in.right)) { state = TITLE; stateT = 0; resetWorld(); }
        updateFx(dt);
        return;
    }
    spawnAhead();
    updateCamera(dt * (state == CRASH ? timeScale + 0.15f : 1));
    updateFx(dt);
  }
};

}  // namespace nr
