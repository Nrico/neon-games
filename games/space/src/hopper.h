// STAR HOPPER: a low-gravity platformer. L/R run, OK jumps (hold for higher),
// OK again in the air fires the jetpack while it has fuel. Stomp aliens, collect
// crystals, touch beacons, reach the rocket. Falling costs a heart, not the run.
#pragma once
#include "space.h"

namespace hopper {

using namespace space;

constexpr int TS = 8, ROWS = 16, CW = 16, MAXW = CW * 14;
constexpr float GRAV = 270, JUMP = 124, RUN = 60;

// Level pieces, 16x14 tiles. Every piece starts and ends on the ground (row 12).
// # rock  = one-way ledge  ^ spikes  ~ lava  * crystal  o crawler  f flyer  S spring
const char *const CHUNK[][14] = {
  { // 0 opening
    "................", "................", "................", "................", "................", "................", "................",
    "................", "................", "................", "......*.*.*.....", "................", "################", "################"},
  { // 1 steps with a crawler
    "................", "................", "................", "................", "................", "................", "........*.*.....",
    "................", ".......####.....", ".......####.....", "...##..####..##.", "...##..####o.##.", "################", "################"},
  { // 2 first gap
    "................", "................", "................", "................", "................", "................", "......***.......",
    "................", "................", "................", "................", "................", "#####.....######", "#####~~~~~######"},
  { // 3 ledges up high
    "................", "................", "................", ".......***......", "................", "......=====.....", "................",
    "................", "..====....====..", "................", "................", "......o....o....", "################", "################"},
  { // 4 spikes
    "................", "................", "................", "................", "................", "................", "................",
    ".....*....*.....", "................", "................", "................", "....^^...^^.....", "################", "################"},
  { // 5 ledge bridge over lava
    "................", "................", "................", "................", "................", "................", "......*...*.....",
    "................", ".....===.===....", "................", "................", "................", "###..........###", "###~~~~~~~~~~###"},
  { // 6 wall and spring
    "................", "................", ".........**.....", "................", "........####....", "........####....", "........####....",
    "........####....", "........####....", "........####....", "........####....", ".....S..####..o.", "################", "################"},
  { // 7 flyers
    "................", "................", "................", "................", ".....*....*.....", "................", "....f...........",
    "...........f....", "................", ".......==.......", "................", "................", "################", "################"},
  { // 8 long jet gap
    "................", "................", "................", "................", ".......**.......", "................", ".....*....*.....",
    "................", "................", ".......==.......", "................", "................", "####........####", "####~~~~~~~~####"},
  { // 9 cave
    "................", "................", "................", "...##########...", "...##########...", "...##########...", "................",
    "................", "................", ".......*........", "................", ".....o....^^....", "################", "################"},
  { // 10 pillars
    "................", "................", "................", "................", "................", "...*....*....*..", "................",
    "................", "........##......", "....##..##..##..", "....##..##..##..", "....##..##..##..", "##..##..##..##.#", "##~~##~~##~~##~#"},
  { // 11 crystal vault
    "................", "................", ".....*****......", "................", "....=======.....", "................", "................",
    "..===......===..", "................", "................", ".....#^^^^#.....", ".....######..o..", "################", "################"},
  { // 12 patrol steps
    "................", "................", "................", "................", "...........*....", "................", "..........###...",
    "......*...###...", ".....####.###...", ".....####.###...", ".....####.###...", "..o..####.###...", "################", "################"},
};
constexpr int CHUNKS = sizeof(CHUNK) / sizeof(CHUNK[0]);

struct World { const char *name; uint16_t top, low, rock, edge, back, orb; };
const World WORLDS[4] = {
  {"MOON BASE", rgb(6, 2, 24), rgb(60, 20, 110), rgb(44, 34, 84), CYAN, rgb(36, 18, 76), rgb(90, 170, 255)},
  {"EMBER", rgb(22, 2, 14), rgb(150, 40, 40), rgb(80, 24, 40), ORANGE, rgb(84, 16, 40), rgb(255, 200, 110)},
  {"CRYO", rgb(2, 8, 34), rgb(20, 100, 150), rgb(18, 58, 104), rgb(170, 255, 255), rgb(12, 60, 104), rgb(255, 150, 220)},
  {"VERDANT", rgb(2, 14, 20), rgb(20, 90, 70), rgb(16, 58, 56), LIME, rgb(10, 56, 54), rgb(230, 160, 255)},
};

struct Hopper : Base {
  uint8_t map[ROWS][MAXW]; int width = 0;
  struct Alien { float x, y, bx, by, vx, t; bool fly, on; } al[40];
  float x = 0, y = 0, vx = 0, vy = 0, camX = 0, fuel = 1, coyote = 0, buffer = 0, hurtT = 0, timeLeft = 0, run = 0, squash = 0, jetArm = 0;
  float cpX = 0, cpY = 0, winT = 0, bannerT = 0, rocketX = 0, deadT = 0;
  int hearts_ = 3, level = 0, crystals = 0, stomps = 0, chain = 0, dir = 1;
  bool ground = false, jet = false, won = false;
  float aiStuck = 0, aiLast = 0; bool aiPrev = false;

  const char *prefKey() const override { return "hopBest"; }
  Hopper() { accent = LIME; endTitle = "STRANDED"; reset(); }
  const World &wd() const { return WORLDS[level % 4]; }
  uint8_t at(int tx, int ty) const { return tx < 0 || tx >= width ? '#' : ty < 0 || ty >= ROWS ? '.' : map[ty][tx]; }
  bool solid(int tx, int ty) const { return at(tx, ty) == '#'; }

  void put(int k) {
    int x0 = width; width += CW;
    for (int r = 0; r < ROWS; ++r) for (int i = 0; i < CW; ++i) {
      char ch = r < 2 ? '.' : CHUNK[k][r - 2][i];
      if (ch == 'o' || ch == 'f') {
        for (auto &a : al) if (!a.on) { a = {(x0 + i) * 8 + 4.f, r * 8 + 8.f, (x0 + i) * 8 + 4.f, r * 8 + 8.f, -16.f - fminf(level, 6) * 2, fx.frand() * 6, ch == 'f', true}; break; }
        ch = '.';
      }
      map[r][x0 + i] = ch;
    }
  }
  void build() {
    width = 0; for (auto &a : al) a.on = false;
    put(0);
    int n = 4 + level > 11 ? 11 : 4 + level, last = 0, reach = level == 0 ? 4 : level == 1 ? 10 : CHUNKS - 1;
    for (int i = 0; i < n; ++i) {
      int k; do k = 1 + fx.rnd() % reach; while (k == last);
      last = k; put(k);
      if (i == n / 2) { map[13][width - 1] = 'C'; }
    }
    put(0);
    rocketX = width * 8 - 40;
    x = cpX = 20; y = cpY = 14 * 8; vx = vy = 0; camX = 0; fuel = 1; hurtT = 0; timeLeft = 30 + n * 6; won = false; winT = 0; bannerT = 2; deadT = 0; aiStuck = 0; chain = 0;
  }
  void reset() override { fx.clear(); level = 0; score = 0; hearts_ = 4; crystals = stomps = 0; build(); }

  int SX(float wx) const { return int(floorf(wx - camX + fx.sx)); }

  void hurt(bool fall) {
    if (hurtT > 0 && !fall) return;
    --hearts_; hurtT = 2.0f; chain = 0; led(255, 0, 0); fx.kick(4); fx.doFlash(RED, 0.4f);
    fx.burst(x - camX, y - 6 > 120 ? 120 : y - 6, 18, fall ? ORANGE : WHITE, 60, 0.6f, 60);
    if (hearts_ <= 0) { finish(true); return; }
    if (fall) { deadT = 0.7f; } else { vy = -80; vx = -dir * 60; }
  }
  bool box(float bx, float by) const {                      // does the astronaut overlap rock at (bx, by)?
    int x0 = int(floorf((bx - 3) / 8)), x1 = int(floorf((bx + 2.9f) / 8)), y0 = int(floorf((by - 10) / 8)), y1 = int(floorf((by - 0.05f) / 8));
    for (int r = y0; r <= y1; ++r) for (int q = x0; q <= x1; ++q) if (solid(q, r)) return true;
    return false;
  }

  void sim(float dt, const Pad &p) override {
    const World &w = wd();
    ar = 0; ag = 20; ab = 30;
    if (bannerT > 0) bannerT -= dt;
    if (hurtT > 0) hurtT -= dt;
    if (deadT > 0) { deadT -= dt; if (deadT <= 0) { x = cpX; y = cpY; vx = vy = 0; fuel = 1; hurtT = 1.6f; } camera(dt); return; }
    if (won) {
      winT += dt; camera(dt); ar = 160; ag = 90;
      if (winT > 0.7f) for (int k = 0; k < 2; ++k) fx.spawn(rocketX - camX + fx.frange(-3, 3), rocketY() + 1, fx.frange(-14, 14), 60, 0.5f, k ? ORANGE : GOLD, 0, 2);
      if (winT > 2.6f) { ++level; if (hearts_ < 5) ++hearts_; build(); }
      return;
    }
    if (!demo && timeLeft > 0) timeLeft -= dt;
    // run
    float s = p.steer();
    if (s > 0.1f) dir = 1; else if (s < -0.1f) dir = -1;
    vx += (s * RUN - vx) * fminf(1, dt * (ground ? 14 : 8));
    run += fabsf(vx) * dt;
    // jump, then jetpack
    coyote = ground ? 0.1f : coyote - dt;
    buffer = p.ok ? 0.13f : buffer - dt;
    if (buffer > 0 && coyote > 0) {
      vy = -JUMP; coyote = buffer = 0; ground = false; jetArm = 0; led(0, 160, 255);
      fx.burst(x - camX, y, 6, w.edge, 25, 0.3f);
    } else if (p.ok && !ground) jetArm = 1;
    if (!p.okDown) { if (vy < -50 && jetArm == 0) vy += 500 * dt; }
    jet = p.okDown && jetArm > 0 && fuel > 0 && !ground;
    if (jet) {
      vy += (-62 - vy) * fminf(1, dt * 7); fuel = fmaxf(0, fuel - dt / 0.95f); ar = 160; ag = 80;
      fx.spawn(x - dir * 4 - camX, y - 3, fx.frange(-8, 8) - dir * 10, 60, 0.3f, (int(clock * 40) & 1) ? ORANGE : CYAN, 0, 2);
    } else vy += GRAV * dt;
    if (vy > 170) vy = 170;
    // move, one axis at a time
    float nx = x + vx * dt;
    if (box(nx, y)) vx = 0; else x = nx;
    x = clampf(x, 6, width * 8 - 6);
    float ny = y + vy * dt; bool was = ground; ground = false;
    if (vy < 0) { if (box(x, ny)) vy = 0; else y = ny; if (y < 14) { y = 14; vy = fmaxf(vy, 0); } }
    else {
      int r0 = int(floorf((y - 0.05f) / 8)) + 1, r1 = int(floorf(ny / 8)); bool hit = false;
      for (int r = r0; r <= r1 && !hit; ++r) for (int k = -1; k <= 1; ++k) {
        int q = int(floorf((x + k * 2.9f) / 8)); uint8_t t = at(q, r);
        if (t == '#' || (t == '=' && y <= r * 8 + 0.1f)) { ny = r * 8; hit = true; break; }
      }
      y = ny;
      if (hit) {
        if (!was && vy > 60) { squash = 0.12f; fx.burst(x - camX, y, 5, w.edge, 20, 0.3f); }
        ground = true; vy = 0; chain = 0; fuel = fminf(1, fuel + dt * 4);
      }
    }
    if (squash > 0) squash -= dt;
    // tiles touched
    for (int k = 0; k < 2; ++k) {
      int tx = int(floorf(x / 8)), ty = int(floorf((y - 2 - k * 6) / 8));
      uint8_t t = at(tx, ty);
      if (t == '*') { map[ty][tx] = '.'; ++crystals; score += 25; led(0, 255, 200); fx.burst(tx * 8 + 4 - camX, ty * 8 + 4, 9, CYAN, 45, 0.5f); fx.popup("+25", CYAN, 1, tx * 8 + 4 - camX, ty * 8 - 4); }
      else if (t == '^') { hurt(false); if (st != PLAY && !demo) return; }
      else if (t == 'S' && vy >= 0) { vy = -205; ground = false; jetArm = 0; led(255, 0, 200); fx.burst(x - camX, y, 10, MAGENTA, 40, 0.4f); buffer = 0; jetArm = 1; }
      else if (t == 'C') { map[ty][tx] = 'c'; cpX = tx * 8 + 4; cpY = 14 * 8; score += 50; fx.popup("BEACON", LIME, 1, 64, 40); led(0, 255, 0); fx.burst(tx * 8 + 4 - camX, ty * 8, 16, LIME, 50, 0.7f); }
    }
    // aliens
    for (auto &a : al) if (a.on) {
      if (a.x < camX - 60 || a.x > camX + 200) continue;
      a.t += dt;
      if (a.fly) { a.x = a.bx + 18 * sinf(a.t * 1.1f); a.y = a.by + 7 * sinf(a.t * 2.3f); }
      else {
        float ax = a.x + a.vx * dt; int fx2 = int(floorf((ax + (a.vx > 0 ? 4 : -4)) / 8)), fr = int(a.y / 8);
        if (solid(fx2, fr - 1) || at(fx2, fr) != '#' || at(fx2, fr - 1) == '^' || at(fx2, fr - 1) == 'S') a.vx = -a.vx; else a.x = ax;
      }
      if (fabsf(a.x - x) < 7 && y > a.y - 9 && y - 10 < a.y) {
        if (vy > 15 && y < a.y - 1) {
          a.on = false; ++stomps; ++chain; long b = 50L * chain; score += b;
          char t[12]; snprintf(t, sizeof t, "+%ld", b); fx.popup(t, GOLD, 1, a.x - camX, a.y - 14);
          fx.burst(a.x - camX, a.y - 4, 16, a.fly ? MAGENTA : LIME, 50, 0.5f, 60); led(255, 200, 0); fx.kick(1.2f);
          vy = p.okDown ? -135 : -100; jetArm = 0; fuel = fminf(1, fuel + 0.4f);
        } else { hurt(false); if (st != PLAY && !demo) return; }
      }
    }
    if (y > 13.4f * 8 + 6 && at(int(x / 8), 15) == '~' && y > 119) { hurt(true); if (st != PLAY && !demo) return; }
    if (y > 150) { hurt(true); if (st != PLAY && !demo) return; }
    if (x > rocketX - 4 && y > 90) {
      won = true; winT = 0; long b = 300 + 10L * int(timeLeft); score += b;
      char t[20]; snprintf(t, sizeof t, "+%ld", b); fx.popup("LIFTOFF!", LIME, 2, 64, 36); fx.popup(t, GOLD, 1, 64, 58); led(0, 255, 120);
    }
    camera(dt);
  }
  void camera(float dt) {
    float t = clampf(x - 52 + dir * 12, 0, width * 8 - 128);
    camX += (t - camX) * fminf(1, dt * 5);
  }
  float rocketY() const { return 14 * 8 - (winT > 0.7f ? (winT - 0.7f) * (winT - 0.7f) * 45 : 0); }

  Pad ai() override {
    Pad p; if (won || deadT > 0) return p;
    p.rightDown = true;
    int tx = int(x / 8), fr = int((y - 1) / 8);
    auto danger = [&](int q) { uint8_t t = at(q, fr); if (t == '^' || solid(q, fr)) return true; for (int r = fr + 1; r < ROWS; ++r) { uint8_t g = at(q, r); if (g == '#' || g == '=') return false; if (g == '~') return true; } return true; };
    bool foe = false; for (auto &a : al) if (a.on && a.x > x - 2 && a.x < x + 24 && fabsf(a.y - y) < 14) foe = true;
    bool ahead = danger(tx + 1) || danger(tx + 2);
    if (x > aiLast + 1) { aiLast = x; aiStuck = 0; } else aiStuck += 1 / 60.f;
    if (x < aiLast - 30) aiLast = x;
    if (ground) { p.ok = (ahead || foe || aiStuck > 0.4f) && !aiPrev; p.okDown = p.ok; aiPrev = p.ok; }
    else {
      bool below = !danger(tx) && !danger(tx + 1);                       // safe to come down here
      if (vy < 0 && jetArm == 0) p.okDown = true;
      else if (!below && fuel > 0) { p.okDown = true; if (jetArm == 0) p.ok = true; }
      aiPrev = false;
      if (vy > 0 && below && !solid(tx + 1, fr)) { bool bad = danger(tx + 2) && !solid(tx + 2, fr); if (bad && y < 110) p.rightDown = fabsf(vx) < 20; }
    }
    return p;
  }

  // ---- drawing ----
  void hero(Canvas &c, int hx, int hy) {
    int d = dir, sq = squash > 0 ? 1 : 0;
    int leg = ground && fabsf(vx) > 8 ? int(run / 5) % 4 : 0;
    c.fillRect(hx - (d > 0 ? 5 : -3), hy - 8 + sq, 2, 5, ORANGE);                     // jetpack
    c.fillRect(hx - 3, hy - 6 + sq, 6, 4, rgb(210, 215, 240));                         // suit
    c.fillRect(hx - 3, hy - 12 + sq, 7, 6, WHITE); c.pixel(hx - 3, hy - 12 + sq, INK); c.pixel(hx + 3, hy - 12 + sq, INK);
    c.fillRect(hx - (d > 0 ? 1 : 3), hy - 10 + sq, 5, 3, rgb(20, 60, 160)); c.pixel(hx + (d > 0 ? 2 : -2), hy - 10 + sq, CYAN);
    if (!ground) { c.fillRect(hx - 3, hy - 2, 2, 2, GREY); c.fillRect(hx + 1, hy - 3, 2, 2, GREY); }
    else { c.fillRect(hx - 3 + (leg == 1), hy - 2, 2, leg == 1 ? 1 : 2, GREY); c.fillRect(hx + 1 - (leg == 3), hy - 2, 2, leg == 3 ? 1 : 2, GREY); }
  }
  void rocket(Canvas &c, int rx, int ry) {
    c.glow(rx, ry - 12, 18, rgb(30, 50, 90));
    c.fillRect(rx - 5, ry - 22, 11, 20, rgb(220, 225, 245)); c.fillRect(rx + 2, ry - 22, 4, 20, rgb(150, 155, 190));
    c.fillTri(rx - 5, ry - 22, rx + 6, ry - 22, rx + 0.5f, ry - 33, MAGENTA);
    c.fillTri(rx - 5, ry - 10, rx - 5, ry, rx - 11, ry, MAGENTA); c.fillTri(rx + 6, ry - 10, rx + 6, ry, rx + 12, ry, MAGENTA);
    c.fillCircle(rx, ry - 16, 3, won ? GOLD : CYAN); c.fillRect(rx - 3, ry - 2, 7, 2, GREY);
  }
  void world(Canvas &c) override {
    const World &w = wd();
    gradient(c, 0, 127, w.top, w.low);
    stars(c, camX * 0.4f, 0, clock, 40);
    planet(c, 98 - int(camX * 0.02f) % 60, 32, 14, w.orb, dim(w.orb, 36), 0.5f);
    for (int col = 0; col < 128; ++col) {
      float q = col + camX * 0.3f; int hh = int(26 + 10 * sinf(q * 0.045f) + 5 * sinf(q * 0.12f));
      c.vline(col, 118 - hh, 127, w.back); c.pixel(col, 118 - hh, mix(w.back, w.edge, 60));
    }
    int cam = int(floorf(camX - fx.sx)), tx0 = cam / 8, sy = int(fx.sy);
    for (int r = 0; r < ROWS; ++r) for (int q = tx0; q <= tx0 + 16 && q < width; ++q) {
      if (q < 0) continue;
      uint8_t t = map[r][q]; if (t == '.') continue;
      int px = q * 8 - cam, py = r * 8 + sy;
      if (t == '#') {
        bool up = !solid(q, r - 1), lf = !solid(q - 1, r), rt = !solid(q + 1, r), dn = r + 1 < ROWS && !solid(q, r + 1);
        c.fillRect(px, py, 8, 8, w.rock);
        uint32_t hh = hash(q, r); if (hh & 1) c.fillRect(px + 1 + (hh >> 3) % 5, py + 2 + (hh >> 6) % 4, 2, 1, dim(w.rock, 150)); if (hh & 2) c.pixel(px + (hh >> 9) % 8, py + (hh >> 12) % 8, mix(w.rock, w.edge, 90));
        if (up) { c.hline(px, px + 7, py, w.edge); c.hline(px, px + 7, py + 1, mix(w.rock, w.edge, 110)); }
        if (lf) c.vline(px, py, py + 7, mix(w.rock, w.edge, 150));
        if (rt) c.vline(px + 7, py, py + 7, mix(w.rock, w.edge, 150));
        if (dn) c.hline(px, px + 7, py + 7, mix(w.rock, w.edge, 150));
      } else if (t == '=') { c.fillRect(px, py, 8, 2, MAGENTA); c.hline(px + 1, px + 6, py + 2, dim(MAGENTA, 110)); c.pixel(px + 3, py, WHITE); }
      else if (t == '^') { for (int k = 0; k < 2; ++k) c.fillTri(px + k * 4, py + 8, px + k * 4 + 4, py + 8, px + k * 4 + 2, py + 1, RED); c.pixel(px + 2, py + 2, WHITE); c.pixel(px + 6, py + 2, WHITE); }
      else if (t == '~') { int wv = int(1.5f * sinf(clock * 4 + q)); c.fillRect(px, py + 2 + wv, 8, 7 - wv, rgb(255, 80, 20)); c.hline(px, px + 7, py + 2 + wv, GOLD); }
      else if (t == '*') { int by = py + 3 + int(1.5f * sinf(clock * 4 + q)); c.glow(px + 4, by + 1, 7, rgb(0, 70, 90)); c.fillTri(px + 1, by + 1, px + 7, by + 1, px + 4, by - 4, CYAN); c.fillTri(px + 1, by + 1, px + 7, by + 1, px + 4, by + 6, rgb(0, 150, 220)); c.pixel(px + 3, by - 1, WHITE); }
      else if (t == 'S') { c.fillRect(px + 1, py + 6, 6, 2, GREY); c.fillRect(px, py + 3 + (int(clock * 4) & 1), 8, 2, MAGENTA); c.vline(px + 3, py + 4, py + 6, WHITE); }
      else if (t == 'C' || t == 'c') { uint16_t k = t == 'c' ? LIME : RED; c.vline(px + 4, py - 6, py + 7, GREY); c.glow(px + 4, py - 8, 7, dim(k, 140)); c.fillCircle(px + 4, py - 8, 2, k); }
    }
    rocket(c, SX(rocketX), int(rocketY()) + sy);
    for (const auto &a : al) if (a.on) {
      int ax = SX(a.x), ay = int(a.y) + sy; if (ax < -10 || ax > 138) continue;
      if (a.fly) { int f = int(clock * 10) & 1; c.glow(ax, ay - 4, 8, rgb(70, 0, 60)); c.fillCircle(ax, ay - 4, 3, MAGENTA); c.line(ax - 3, ay - 5, ax - 8, ay - (f ? 9 : 3), rgb(255, 160, 240)); c.line(ax + 3, ay - 5, ax + 8, ay - (f ? 9 : 3), rgb(255, 160, 240)); }
      else { c.fillCircle(ax, ay - 4, 4, rgb(40, 170, 60)); c.fillRect(ax - 4, ay - 3, 9, 2, LIME); int f = int(a.x) & 2; c.pixel(ax - 3 + f / 2, ay - 1, LIME); c.pixel(ax + 3 - f / 2, ay - 1, LIME); c.pixel(ax, ay - 1, LIME); }
      c.fillRect(ax - 2, ay - 6, 2, 2, WHITE); c.fillRect(ax + 1, ay - 6, 2, 2, WHITE); c.pixel(ax - (a.vx < 0 ? 2 : 1), ay - 5, INK); c.pixel(ax + (a.vx < 0 ? 1 : 2), ay - 5, INK);
    }
    if (!won && deadT <= 0 && st != OVER && st != RESULTS && !(hurtT > 0 && (int(clock * 16) & 1))) hero(c, SX(x), int(y) + sy);
    fx.drawParticles(c, 0, 0); if (!demo) fx.drawPopups(c, 0, 0); fx.drawFlash(c);
  }
  void hud(Canvas &c) override {
    hudScore(c, 2, 2);
    hearts(c, 126 - 8 * (hearts_ > 3 ? hearts_ : 3), 2, hearts_, hearts_ > 3 ? hearts_ : 3);
    char b[8]; snprintf(b, sizeof b, "%d", int(ceilf(fmaxf(timeLeft, 0)))); c.textCenteredOutlined(64, 2, b, GREY, INK, 1);
    if (fuel < 1) bar(c, SX(x) - 6, int(y) - 18 < 12 ? 12 : int(y) - 18, 13, fuel, fuel < 0.3f ? RED : ORANGE);
    if (bannerT > 0) { char t[16]; snprintf(t, sizeof t, "LEVEL %d", level + 1); c.textCenteredOutlined(64, 34, t, WHITE, INK, 1); c.textCenteredOutlined(64, 46, wd().name, wd().edge, INK, 2); }
  }
  void summary() override { line("LEVEL %ld", level + 1); line("CRYSTALS %ld", crystals); line("STOMPS %ld", stomps); }
};

}  // namespace hopper
