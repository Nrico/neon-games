// ORBIT: circle a pulsing hexagon while walls close in (Super Hexagon style).
// L/R or tilt rotate; hold OK to slow time while the focus meter lasts.
#pragma once
#include "arcade.h"

namespace orbit {

using namespace arcade;

constexpr int SECT = 6, MAXW = 28;
constexpr float TAU = 6.2831853f, SECT_A = TAU / SECT;
constexpr float PR = 18;        // player's orbit radius
constexpr float SPAWN_R = 110;  // walls appear here (beyond the screen corners)

struct Wall { float r, th; uint8_t mask; bool on; };

struct Level { float at; const char *name; float hueA; };
constexpr Level LEVELS[6] = {{0, "POINT", 0.55f}, {10, "LINE", 0.83f}, {20, "TRIANGLE", 0.08f}, {30, "SQUARE", 0.33f}, {45, "PENTAGON", 0.62f}, {60, "HEXAGON", 0.95f}};

inline float wrapA(float a) { a = fmodf(a, TAU); return a < 0 ? a + TAU : a; }
inline int sectorOf(float a) { int s = int(wrapA(a) / SECT_A); return s >= SECT ? SECT - 1 : s; }

struct Orbit : Game {
  Fx fx;
  State st = TITLE; float stT = 0, clock = 0, t = 0;
  Wall w[MAXW];
  float pa = 0, rot = 0, rotVel = 1.2f, rotTarget = 1.2f, flipIn = 4;
  float speed = 55, beat = 0, pulse = 0, squash = 0.9f, focus = 1;
  int level = 0;
  bool focusing = false;

  const char *prefKey() const override { return "orbBest"; }
  bool atTitle() const override { return st == TITLE; }
  Orbit() { reset(); }

  uint16_t colA() const { return hue(LEVELS[level].hueA, 0.18f); }
  uint16_t colB() const { return hue(LEVELS[level].hueA, 0.10f); }
  uint16_t colWall() const { return hue(LEVELS[level].hueA + 0.02f, 1); }

  void reset() {
    fx.clear();
    for (auto &x : w) x.on = false;
    pa = 3 * SECT_A + SECT_A / 2; rot = 0; rotVel = rotTarget = 0.7f; flipIn = 4;
    speed = 55; t = 0; level = 0; focus = 1; newBest = false;
  }
  void start() override { reset(); st = PLAY; stT = 0; fx.popup("POINT", colWall(), 1, 64, 100); add(SPAWN_R + 50, 5, 0b000111); }   // first wall arrives after ~4 s

  float farthest() const { float m = 0; for (auto &x : w) if (x.on && x.r > m) m = x.r; return m; }
  void add(float r, float th, uint8_t mask) {
    for (auto &x : w) if (!x.on) { x = {r, th, uint8_t(mask & 63), true}; return; }
  }
  static uint8_t rotl(uint8_t m, int k) { k = ((k % 6) + 6) % 6; return uint8_t(((m << k) | (m >> (6 - k))) & 63); }

  // 0 at the start, 1 once the warm-up is over (~40 s): drives the pacing.
  float ramp() const { return clampf(t / 40.0f, 0, 1); }

  // Lay down one pattern beyond the screen; returns how far it extends.
  float pattern(float r0) {
    int k = int(fx.rnd() % 6);
    float th = lerpf(5, 7, ramp());
    if (t < 12) {                    // warm-up: roomy walls with several ways through
      static const uint8_t easy[4] = {0b000111, 0b001001, 0b000011, 0b010101};
      add(r0, th, rotl(easy[fx.rnd() % 4], k));
      return th;
    }
    int pick = int(fx.rnd() % (t < 25 ? 3 : 6));
    float sp = lerpf(1.4f, 1.0f, ramp());   // spacing inside multi-wall patterns
    switch (pick) {
      case 0: add(r0, th, rotl(0b111110, k)); return th;                           // one gap
      case 1: add(r0, th, rotl(0b110110, k)); return th;                           // two gaps
      case 2:                                                                       // alternating trio
        for (int i = 0; i < 3; ++i) add(r0 + i * 24 * sp, th, rotl(i & 1 ? 0b101010 : 0b010101, k));
        return 48 * sp + th;
      case 3:                                                                       // the "C": go half way round
        add(r0, th, rotl(0b111110, k)); add(r0 + 34 * sp, th, rotl(0b111110, k + 3));
        return 34 * sp + th;
      case 4: {                                                                     // spiral: chase the gap round
        int d = (fx.rnd() & 1) ? 1 : -1;
        for (int i = 0; i < 6; ++i) add(r0 + i * 13 * sp, 6, rotl(0b111000, k + i * d));
        return 65 * sp + 6;
      }
      default:                                                                      // ladder
        for (int i = 0; i < 4; ++i) add(r0 + i * 20 * sp, 6, rotl(i & 1 ? 0b100100 : 0b011011, k));
        return 60 * sp + 6;
    }
  }

  void die() {
    if (st == PLAY) submit(uint32_t(t * 100));
    st = OVER; stT = 0;
    fx.kick(6); fx.doFlash(WHITE, 1); led(255, 255, 255);
    float px = 64 + cosf(pa + rot) * PR, py = 64 + sinf(pa + rot) * PR * squash;
    fx.burst(px, py, 30, colWall(), 70, 0.8f);
    fx.burst(px, py, 12, WHITE, 40, 0.5f);
  }

  bool blockedAt(int sect, float rad) const {
    for (auto &x : w) if (x.on && x.r <= rad + 2.5f && x.r + x.th >= rad - 2.5f && ((x.mask >> sect) & 1)) return true;
    return false;
  }

  float aiSteer() {
    // pick the free sector (at the nearest threatening wall) closest to us
    float bestR = 1e9; const Wall *near = nullptr;
    for (auto &x : w) if (x.on && x.r + x.th > PR - 3 && x.r < bestR) { bestR = x.r; near = &x; }
    if (!near || near->r > PR + 45) return 0;
    int cur = sectorOf(pa);
    for (int d = 0; d <= 3; ++d)
      for (int s = -1; s <= 1; s += 2) {
        int sec = ((cur + d * s) % 6 + 6) % 6;
        if (!((near->mask >> sec) & 1)) {
          float target = sec * SECT_A + SECT_A / 2, diff = wrapA(target - pa + TAU / 2) - TAU / 2;
          return fabsf(diff) < 0.12f ? 0 : (diff > 0 ? 1 : -1);
        }
      }
    return 0;
  }

  void update(float dt, const Pad &p) override {
    clock += dt; stT += dt;
    fx.update(dt);
    if (st == PAUSED) { if (p.ok && stT > 0.2f) { st = PLAY; stT = 0; } if (p.quit) { st = TITLE; reset(); } return; }
    if (st == RESULTS) {
      if (stT > 0.7f && p.ok) start();
      else if (stT > 0.7f && p.menuTap) { st = TITLE; reset(); }
      rot += rotVel * dt * 0.2f;
      return;
    }
    if (st == OVER) { rot += rotVel * dt * fmaxf(0, 1 - stT); if (stT > 1.2f) { st = RESULTS; stT = 0; } return; }
    if (st == PLAY && p.quit) { st = PAUSED; stT = 0; return; }

    // focus: hold OK to slow everything while the meter lasts
    focusing = st == PLAY && p.okDown && focus > 0.02f;
    focus = clampf(focus + (focusing ? -0.55f : 0.14f) * dt, 0, 1);
    float sdt = dt * (focusing ? 0.5f : 1);

    t += sdt;
    int lv = 0; for (int i = 0; i < 6; ++i) if (t >= LEVELS[i].at) lv = i;
    if (lv != level && st == PLAY) {
      level = lv; fx.popup(LEVELS[lv].name, colWall(), 2, 64, 96); fx.doFlash(colWall(), 0.5f); led(255, 255, 255);
      rotTarget = -rotTarget * 1.15f;
    } else level = lv;
    // starts gentle, reaches the old opening pace around 15 s, keeps climbing after
    speed = fminf(118, 36 + t * 1.25f);

    // world spin with occasional direction flips
    flipIn -= sdt;
    if (flipIn <= 0) { rotTarget = -rotTarget; flipIn = fx.frange(3, 6.5f); }
    float spin = 0.7f + 0.5f * ramp() + level * 0.3f;
    rotTarget = rotTarget > 0 ? spin : -spin;
    rotVel += (rotTarget - rotVel) * fminf(1, sdt * 2.2f);
    rot += rotVel * sdt;
    squash = 0.86f + 0.08f * sinf(clock * 0.9f);
    beat += sdt;
    float period = 60.0f / (120 + level * 8);
    if (beat >= period) { beat -= period; pulse = 1; led(30, 30, 30); }
    pulse = pulse > 0 ? pulse - dt * 5 : 0;

    // walls close in; spawn more beyond the edge
    for (auto &x : w) if (x.on) { x.r -= speed * sdt; if (x.r + x.th < 4) x.on = false; }
    float gap = lerpf(62, 26, ramp());   // breathing room between patterns
    if (farthest() < SPAWN_R - gap) { float f = farthest(); pattern(fmaxf(SPAWN_R, f + gap)); }

    // player rotation, blocked sideways by walls
    float input = st == TITLE ? aiSteer() : p.steer();
    float na = pa + input * 7.2f * sdt;
    int cs = sectorOf(pa), ns = sectorOf(na);
    if (ns != cs && blockedAt(ns, PR)) na = pa;
    pa = wrapA(na);
    if (blockedAt(sectorOf(pa), PR)) {
      if (st == TITLE) { reset(); return; }
      die();
      return;
    }
    // trail
    if (st == PLAY && (fx.rnd() & 1)) {
      float px = 64 + cosf(pa + rot) * PR, py = 64 + sinf(pa + rot) * PR * squash;
      fx.spawn(px, py, 0, 0, 0.25f, colWall());
    }
    uint16_t c = colWall();
    ar = float(c >> 11) * 1.5f; ag = float((c >> 5) & 63) * 0.75f; ab = float(c & 31) * 1.5f;
  }

  // hex-frame polar point -> screen
  void P(float r, float a, float &x, float &y) const {
    float z = 1 + pulse * 0.04f;
    x = 64 + fx.sx + cosf(a + rot) * r * z;
    y = 64 + fx.sy + sinf(a + rot) * r * z * squash;
  }

  void draw(Canvas &c) override {
    uint16_t A = colA(), B = colB(), W = colWall();
    float cx, cy; P(0, 0, cx, cy);
    for (int k = 0; k < SECT; ++k) {          // alternating sectors
      float x0, y0, x1, y1; P(200, k * SECT_A, x0, y0); P(200, (k + 1) * SECT_A, x1, y1);
      c.fillTri(cx, cy, x0, y0, x1, y1, (k & 1) ? A : B);
    }
    for (const auto &x : w) {                 // walls: hexagonal ring segments
      if (!x.on) continue;
      float r0 = fmaxf(x.r, 0), r1 = x.r + x.th;
      for (int k = 0; k < SECT; ++k) {
        if (!((x.mask >> k) & 1)) continue;
        float ax, ay, bx, by, qx, qy, dx, dy;
        P(r0, k * SECT_A, ax, ay); P(r0, (k + 1) * SECT_A, bx, by);
        P(r1, (k + 1) * SECT_A, qx, qy); P(r1, k * SECT_A, dx, dy);
        c.fillTri(ax, ay, bx, by, qx, qy, W);
        c.fillTri(ax, ay, qx, qy, dx, dy, W);
      }
    }
    // centre hexagon, pulsing to the beat
    float hr = 9 + pulse * 2.5f;
    float hx[6], hy[6];
    for (int k = 0; k < 6; ++k) P(hr, k * SECT_A, hx[k], hy[k]);
    for (int k = 0; k < 6; ++k) c.fillTri(cx, cy, hx[k], hy[k], hx[(k + 1) % 6], hy[(k + 1) % 6], dim(A, 120));
    for (int k = 0; k < 6; ++k) c.line(int(hx[k]), int(hy[k]), int(hx[(k + 1) % 6]), int(hy[(k + 1) % 6]), W);
    // the player: a small arrow pointing outward
    if (st == PLAY || st == TITLE || st == PAUSED) {
      float tx, ty, lx, ly, rx, ry;
      P(PR + 4, pa, tx, ty); P(PR - 1.5f, pa - 0.17f, lx, ly); P(PR - 1.5f, pa + 0.17f, rx, ry);
      c.glow(int(tx), int(ty), 5, dim(W, 140));
      c.fillTri(tx, ty, lx, ly, rx, ry, WHITE);
    }
    fx.drawParticles(c, 0, 0);
    if (focusing) for (int y = 0; y < 128; y += 3) c.hlineAdd(0, 127, y, rgb(0, 10, 20));   // slow-mo scanlines
    fx.drawFlash(c);
    char buf[24];
    if (st == PLAY || st == PAUSED || st == OVER) {
      snprintf(buf, sizeof buf, "%d.%02d", int(t), int(t * 100) % 100);
      c.textOutlined(3, 3, buf, WHITE, INK, 2);
      c.textOutlined(124 - Canvas::textWidth(LEVELS[level].name, 1), 4, LEVELS[level].name, W, INK, 1);
      c.fillRect(30, 124, 68, 2, rgb(30, 30, 50));
      c.fillRect(30, 124, int(68 * focus), 2, focusing ? WHITE : W);
      fx.drawPopups(c, 0, 0);
    }
    if (st == PAUSED) pauseScreen(c, W);
    if (st == RESULTS) {
      char s[16], b[16], l1[24];
      snprintf(s, sizeof s, "%d.%02d", int(t), int(t * 100) % 100);
      snprintf(b, sizeof b, "%u.%02u", unsigned(best / 100), unsigned(best % 100));
      snprintf(l1, sizeof l1, "REACHED %s", LEVELS[level].name);
      const char *lines[1] = {l1};
      resultsScreen(c, "GAME OVER", W, s, best, newBest, b, lines, 1, clock, stT);
    }
  }
};

}  // namespace orbit
