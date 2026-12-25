// LUNAR LANDER: L/R tilt the ship (it levels itself when you let go), hold OK
// for thrust. Set down on a lit pad slowly and upright. Smaller pads pay more.
// Every landing moves you to a harder site: Moon, Mars, Europa, Titan.
#pragma once
#include "space.h"

namespace lander {

using namespace space;

constexpr int SEG = 8, N = 80;                      // terrain: 640 px wide, one height every 8 px
constexpr float WORLD = SEG * N, FEET = 6;          // FEET: hull centre down to the legs
constexpr float SAFE_V = 26, HARD_V = 40, SAFE_H = 18, SAFE_ANG = 0.45f, THRUST = 42;

struct Site { const char *name; uint16_t lit, dark, edge, sky, orb, orbDark; };
const Site SITES[4] = {
  {"MOON", rgb(120, 110, 170), rgb(20, 14, 50), CYAN, rgb(16, 8, 50), rgb(90, 170, 255), rgb(6, 14, 60)},
  {"MARS", rgb(200, 80, 60), rgb(50, 8, 30), ORANGE, rgb(60, 14, 40), rgb(255, 190, 140), rgb(70, 20, 30)},
  {"EUROPA", rgb(90, 180, 220), rgb(6, 24, 70), rgb(170, 255, 255), rgb(4, 24, 60), rgb(255, 170, 110), rgb(90, 30, 40)},
  {"TITAN", rgb(190, 150, 50), rgb(40, 20, 20), LIME, rgb(60, 34, 14), rgb(230, 200, 140), rgb(80, 50, 40)},
};

struct Lander : Base {
  float h[N + 1];
  struct Pad3 { int a, w, mult; } pads[3];
  struct Cell { float x, y; bool on; } cells[2];
  enum Phase : uint8_t { FLY, DOWN, BOOM } phase = FLY;
  float phT = 0, x = 0, y = 0, vx = 0, vy = 0, ang = 0, fuel = 100, grav = 13;
  float zoom = 0.5f, cx = 0, cy = 0;
  int ships = 3, level = 0, perfects = 0;
  bool burning = false;

  const char *prefKey() const override { return "landBest"; }
  Lander() { accent = CYAN; endTitle = "SHIP LOST"; reset(); }
  const Site &site() const { return SITES[level % 4]; }

  int X(float wx) const { return int(floorf(64 + (wx - cx) * zoom + fx.sx)); }
  int Y(float wy) const { return int(floorf(64 + (wy - cy) * zoom + fx.sy)); }
  float ground(float wx) const {
    float f = clampf(wx / SEG, 0, N - 0.001f); int i = int(f);
    return h[i] + (h[i + 1] - h[i]) * (f - i);
  }
  int padAt(float wx) const {
    for (int i = 0; i < 3; ++i) if (wx >= pads[i].a * SEG && wx <= (pads[i].a + pads[i].w) * SEG) return i;
    return -1;
  }

  void newSite() {
    float a = fx.frand() * 6, b = fx.frand() * 6, rough = fminf(1.4f, 0.8f + level * 0.08f);
    for (int i = 0; i <= N; ++i)
      h[i] = 190 + rough * (24 * sinf(i * 0.13f + a) + 13 * sinf(i * 0.37f + b) + fx.frange(-7, 7));
    // one wide, one medium and one small pad, each in its own third of the map
    int order = fx.rnd() % 3, shrink = level >= 6 ? 1 : 0;
    for (int k = 0; k < 3; ++k) {
      int size = (k + order) % 3;                    // 0 wide, 1 medium, 2 small
      Pad3 &p = pads[k];
      p.w = 6 - size - shrink; p.mult = size == 0 ? 1 : size == 1 ? 2 : 4;
      p.a = 6 + k * 24 + fx.rnd() % 14;
      float ph = h[p.a + p.w / 2];
      for (int i = p.a; i <= p.a + p.w; ++i) h[i] = ph;
    }
    for (auto &q : cells) { q.x = fx.frange(60, WORLD - 60); q.y = ground(q.x) - fx.frange(45, 80); q.on = true; }
    grav = 11 + fminf(level, 10) * 0.9f;
    launch();
  }
  void launch() {
    phase = FLY; phT = 0;
    bool left = fx.rnd() & 1;
    x = left ? fx.frange(60, 200) : fx.frange(WORLD - 200, WORLD - 60);
    y = 40; vx = left ? 16 : -16; vy = 4; ang = 0; burning = false;
    zoom = 0.5f; cx = x; cy = y + 40;
  }
  void reset() override {
    fx.clear();
    score = 0; ships = 3; level = 0; perfects = 0; fuel = 100;
    newSite();
  }

  void touchdown(int pad) {
    bool perfect = vy < 13 && fabsf(vx) < 8;
    long pts = 100L * pads[pad].mult + long(fuel);
    if (perfect) { pts += 100; ++perfects; }
    score += pts;
    char t[20]; snprintf(t, sizeof t, "+%ld", pts);
    fx.popup(t, GOLD, 2, 64, 106);
    fx.popup(perfect ? "PERFECT LANDING" : vy > SAFE_V ? "ROUGH LANDING" : "LANDED", perfect ? GOLD : WHITE, 1, 64, 92);
    led(0, 255, 120); fx.kick(vy > SAFE_V ? 3 : 0.5f);
    fx.burst(X(x), Y(y + FEET), 16, site().lit, 30, 0.7f);
    phase = DOWN; phT = 0; vx = vy = 0; burning = false;
    y = ground(x) - FEET;
  }
  void boom(const char *why) {
    fx.popup(why, RED, 1, 64, 44);
    fx.burst(X(x), Y(y), 34, ORANGE, 60, 1, 20, 2); fx.burst(X(x), Y(y), 20, WHITE, 40, 0.7f);
    fx.kick(6); fx.doFlash(ORANGE, 0.6f); led(255, 60, 0);
    phase = BOOM; phT = 0; --ships; burning = false;
  }

  void idle(float dt) override { camera(dt); }
  void camera(float dt) {
    float alt = fmaxf(0, ground(x) - y);
    float tz = clampf(88 / (alt + 34), 0.45f, 1.25f);
    zoom += (tz - zoom) * fminf(1, dt * 1.6f);
    cx += (x + vx * 0.7f - cx) * fminf(1, dt * 4);
    cy += (y + 18 / zoom - cy) * fminf(1, dt * 6);
  }

  void sim(float dt, const Pad &p) override {
    phT += dt;
    ar = ag = ab = 0;
    camera(dt);
    if (phase == DOWN) {
      ag = 60; ang *= 1 - fminf(1, dt * 8);
      if (phT > 1.7f) { ++level; fuel = fminf(100, fuel + 55); newSite(); }
      return;
    }
    if (phase == BOOM) {
      if (phT > 1.6f) { if (ships <= 0) { finish(true); return; } fuel = fmaxf(fuel, 70); launch(); }
      return;
    }
    float s = p.steer();
    if (fabsf(s) > 0.1f) ang = clampf(ang + s * 2.4f * dt, -1.2f, 1.2f);
    else ang -= clampf(ang, -1.7f * dt, 1.7f * dt);           // hands off: level out
    burning = p.okDown && fuel > 0;
    vy += grav * dt;
    if (burning) {
      vx += sinf(ang) * THRUST * dt; vy -= cosf(ang) * THRUST * dt;
      fuel = fmaxf(0, fuel - 8.5f * dt);
      for (int i = 0; i < 2; ++i)
        fx.spawn(X(x - sinf(ang) * 6), Y(y + cosf(ang) * 6), -sinf(ang) * 60 + fx.frange(-12, 12), cosf(ang) * 60 + fx.frange(-8, 8), 0.35f, (i & 1) ? ORANGE : CYAN);
      ar = 160; ag = 60;
    }
    vx = clampf(vx, -60, 60); vy = clampf(vy, -50, 80);
    x += vx * dt; y += vy * dt;
    if (x < 14) { x = 14; vx = fabsf(vx) * 0.4f; }
    if (x > WORLD - 14) { x = WORLD - 14; vx = -fabsf(vx) * 0.4f; }
    if (y < 10) { y = 10; vy = fmaxf(vy, 0); }
    for (auto &q : cells) if (q.on && fabsf(q.x - x) < 11 && fabsf(q.y - y) < 11) {
      q.on = false; fuel = fminf(100, fuel + 30); score += 25;
      fx.popup("FUEL +30", LIME, 1, 64, 40); fx.burst(X(q.x), Y(q.y), 14, LIME, 40, 0.5f); led(0, 255, 60);
    }
    float feet = y + FEET;
    if (feet >= ground(x) || feet >= ground(x - 5) || feet >= ground(x + 5)) {
      int pd = padAt(x);
      if (pd < 0) boom("MISSED THE PAD");
      else if (vy > HARD_V) boom("TOO FAST");
      else if (fabsf(vx) > SAFE_H) boom("TOO MUCH DRIFT");
      else if (fabsf(ang) > SAFE_ANG) boom("TIPPED OVER");
      else touchdown(pd);
    }
  }

  int target() const {                                  // nearest pad, a little biased toward easy ones
    int b = 0; float bd = 1e9f;
    for (int i = 0; i < 3; ++i) {
      float d = fabsf((pads[i].a + pads[i].w * 0.5f) * SEG - x) + pads[i].mult * 15;
      if (d < bd) { bd = d; b = i; }
    }
    return b;
  }
  Pad ai() override {
    Pad p;
    if (phase != FLY) return p;
    const Pad3 &t = pads[target()];
    float px = (t.a + t.w * 0.5f) * SEG, dx = px - x;
    float wantV = clampf(dx * 0.3f, -26, 26), ta = clampf((wantV - vx) * 0.07f, -0.6f, 0.6f);
    bool over = fabsf(dx) < t.w * SEG * 0.35f;
    float hi = 1e9f;                                     // highest rock between here and the pad
    for (float q = 0; q <= 1; q += 0.05f) hi = fminf(hi, ground(x + dx * q));
    float alt = ground(x) - FEET - y, wantY = over ? clampf(alt * 0.4f, 9, 30) : clampf((hi - 34 - y) * 0.5f, -20, 26);
    if (over && alt < 16) ta = clampf(-vx * 0.04f, -0.25f, 0.25f);
    if (ang < ta - 0.06f) p.rightDown = true; else if (ang > ta + 0.06f) p.leftDown = true;
    p.okDown = vy > wantY || (fabsf(wantV - vx) > 6 && fabsf(ang) > 0.2f && vy > wantY - 9);
    return p;
  }

  void ship(Canvas &c) {
    float k = fmaxf(zoom, 0.7f), ca = cosf(ang) * k, sa = sinf(ang) * k;
    int bx = X(x), by = Y(y);
    auto L = [&](float ax, float ay, float qx, float qy, uint16_t col) {
      c.line(int(roundf(bx + ax * ca - ay * sa)), int(roundf(by + ax * sa + ay * ca)), int(roundf(bx + qx * ca - qy * sa)), int(roundf(by + qx * sa + qy * ca)), col);
    };
    c.glow(bx, by, int(11 * k), rgb(30, 40, 90));
    if (burning) {
      float f = 9 + 4 * sinf(clock * 60);
      L(-2, 4, 0, f + 2, ORANGE); L(2, 4, 0, f + 2, ORANGE); L(0, 4, 0, f, WHITE);
    }
    c.fillCircle(bx, by - int(k), int(4 * k), rgb(60, 60, 110));
    L(-3, -5, 3, -5, WHITE); L(3, -5, 5, -1, WHITE); L(5, -1, 3, 2, WHITE);
    L(3, 2, -3, 2, WHITE); L(-3, 2, -5, -1, WHITE); L(-5, -1, -3, -5, WHITE);
    uint16_t leg = vy > HARD_V || fabsf(vx) > SAFE_H ? RED : vy > SAFE_V ? ORANGE : LIME;
    L(-3, 2, -6, 6, leg); L(3, 2, 6, 6, leg); L(-7, 6, -4, 6, leg); L(4, 6, 7, 6, leg);
    c.pixel(bx, by - int(2 * k), CYAN); c.pixel(bx + 1, by - int(2 * k), CYAN);
  }

  void world(Canvas &c) override {
    const Site &s = site();
    gradient(c, 0, 127, rgb(4, 2, 16), s.sky);
    stars(c, cx * 0.5f, cy * 0.5f, clock);
    planet(c, 100 - int(cx * 0.04f), 30 - int(cy * 0.05f), 13, s.orb, s.orbDark, clock * 0.1f);
    for (int col = 0; col < 128; ++col) {               // distant ridge
      float w = col + cx * 0.3f;
      int ry = 96 - int((cy - 150) * 0.2f) + int(7 * sinf(w * 0.07f) + 4 * sinf(w * 0.19f));
      if (ry < 128) c.vline(col, ry < 0 ? 0 : ry, 127, mix(s.sky, s.dark, 170));
    }
    for (int col = 0; col < 128; ++col) {
      float wx = cx + (col - 64 - fx.sx) / zoom;
      int gy = Y(ground(wx));
      if (gy > 127) continue;
      for (int yy = gy < 0 ? 0 : gy; yy < 128; ++yy) {
        int d = yy - gy;
        uint16_t q = d < 1 ? s.edge : d < 2 ? dim(s.edge, 130) : mix(s.lit, s.dark, d * 7 > 256 ? 256 : d * 7);
        if (d > 3 && (hash(int(wx / 2), int(d / (2 * zoom))) & 31) == 0) q = mix(q, s.lit, 90);
        c.pixel(col, yy, q);
      }
    }
    for (const auto &p : pads) {
      int a = X(p.a * SEG), b = X((p.a + p.w) * SEG), py = Y(h[p.a]);
      if (b < 0 || a > 127) continue;
      uint16_t pc = p.mult == 1 ? LIME : p.mult == 2 ? GOLD : MAGENTA;
      c.fillRect(a, py - 1, b - a + 1, 3, pc);
      bool on = int(clock * 4) & 1;
      c.glow(a, py - 2, 5, on ? pc : dim(pc, 80)); c.glow(b, py - 2, 5, on ? dim(pc, 80) : pc);
      char t[6]; snprintf(t, sizeof t, "x%d", p.mult);
      c.textCenteredOutlined((a + b) / 2, py + 5, t, pc, INK, 1);
    }
    for (const auto &q : cells) if (q.on) {
      int qx = X(q.x), qy = Y(q.y + 2 * sinf(clock * 3 + q.x));
      c.glow(qx, qy, 8, rgb(20, 110, 20)); c.fillRect(qx - 2, qy - 3, 5, 7, LIME); c.fillRect(qx - 1, qy - 4, 3, 1, WHITE); c.textCentered(qx + 1, qy - 3, "F", INK, 1);
    }
    if (phase == FLY && st != OVER && st != RESULTS) {
      // dotted path: where you'll come down if you coast
      float px = x, py = y + FEET, pvy = vy;
      for (int i = 1; i < 150; ++i) {
        pvy += grav / 30; px += vx / 30; py += pvy / 30;
        if (py >= ground(px)) { int hx = X(px), hy = Y(ground(px)); uint16_t q = padAt(px) >= 0 ? LIME : RED; c.line(hx - 3, hy - 5, hx, hy - 2, q); c.line(hx + 3, hy - 5, hx, hy - 2, q); break; }
        if (i % 6 == 0) c.pixel(X(px), Y(py), rgb(200, 200, 255));
      }
    }
    if (phase != BOOM) ship(c);
    fx.drawParticles(c, 0, 0);
    if (!demo) fx.drawPopups(c, 0, 0);
    fx.drawFlash(c);
  }

  void hud(Canvas &c) override {
    hudScore(c, 2, 2);
    for (int i = 0; i < ships; ++i) { c.fillRect(120 - i * 8, 3, 5, 3, WHITE); c.pixel(120 - i * 8, 6, WHITE); c.pixel(124 - i * 8, 6, WHITE); }
    c.text(2, 12, "FUEL", fuel < 25 && (int(clock * 5) & 1) ? RED : GREY, 1);
    bar(c, 29, 14, 40, fuel / 100, fuel < 25 ? RED : LIME);
    char b[12];
    snprintf(b, sizeof b, "v%d", int(fabsf(vy)));
    c.textOutlined(76, 12, b, vy > HARD_V ? RED : vy > SAFE_V ? ORANGE : LIME, INK, 1);
    snprintf(b, sizeof b, "%c%d", vx < 0 ? '<' : '>', int(fabsf(vx)));
    c.textOutlined(102, 12, b, fabsf(vx) > SAFE_H ? RED : LIME, INK, 1);
    if (phase != FLY) return;
    if (phT < 2) { c.textCenteredOutlined(64, 72, site().name, site().edge, INK, 2); }
    // arrow to the nearest pad when none is on screen
    bool seen = false;
    for (const auto &p : pads) { int m = X((p.a + p.w * 0.5f) * SEG); if (m > 2 && m < 125) seen = true; }
    if (!seen) {
      const Pad3 &t = pads[target()];
      bool right = (t.a + t.w * 0.5f) * SEG > x;
      int ax = right ? 122 : 5, d = right ? -1 : 1, bob = int(clock * 5) & 1;
      for (int i = 0; i < 5; ++i) c.vline(ax + d * (i + bob), 64 - i, 64 + i, LIME);
    }
  }
  void summary() override { line("LANDINGS %ld", level); line("PERFECT %ld", perfects); }
};

}  // namespace lander
