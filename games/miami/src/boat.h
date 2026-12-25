// SPEEDBOAT: free-roam bay run. L/R steer, OK toggles FORWARD / REVERSE.
// Grab a floating package, then run it to the marina while police boats chase.
// Each delivery buys time. Wreck the boat and you're WASTED.
#pragma once
#include "miami.h"

namespace boat {

using namespace miami;

constexpr float WORLD = 640;
constexpr int NISLE = 13, NCOP = 5;

struct Isle { float x, y, r; };
struct Cop { float x, y, h, s; bool on; float hitT; };

inline float wrapd(float d) { if (d > WORLD / 2) d -= WORLD; if (d < -WORLD / 2) d += WORLD; return d; }
inline float wrap(float v) { v = fmodf(v, WORLD); return v < 0 ? v + WORLD : v; }

struct Boat : Base {
  Isle isles[NISLE];
  Cop cops[NCOP];
  float bx = 0, by = 0, hd = 0, spd = 0, vx = 0, vy = 0;   // heading 0 = up
  bool rev = false;
  float hp = 100, hurtT = 0, timeLeft = 60, copT = 0, gearT = 0;
  float pkX = 0, pkY = 0, mx = 0, my = 0;    // package and marina
  bool carrying = false;
  int delivered = 0;
  float camX = 0, camY = 0;
  float aiStuck = 0, aiRev = 0;

  const char *prefKey() const override { return "boatBest"; }
  Boat() { accent = AQUA; reset(); }

  bool clear(float x, float y, float r) const {
    for (const auto &i : isles) if (i.r > 0) { float dx = wrapd(i.x - x), dy = wrapd(i.y - y); if (dx * dx + dy * dy < (i.r + r) * (i.r + r)) return false; }
    return true;
  }
  void placePackage() {
    for (int k = 0; k < 60; ++k) {
      float x = fx.frand() * WORLD, y = fx.frand() * WORLD;
      float dx = wrapd(x - bx), dy = wrapd(y - by);
      float d = sqrtf(dx * dx + dy * dy);
      if (d > 140 && d < 300 && clear(x, y, 12)) { pkX = x; pkY = y; return; }
    }
    pkX = wrap(bx + 150); pkY = by;
  }

  void reset() override {
    fx.clear();
    for (auto &i : isles) i.r = 0;
    mx = WORLD / 2; my = WORLD / 2;
    isles[0] = {mx + 30, my, 22};                           // the marina's island
    for (int n = 1; n < NISLE; ++n) {
      for (int k = 0; k < 80; ++k) {
        float x = fx.frand() * WORLD, y = fx.frand() * WORLD, r = fx.frange(12, 32);
        float dx = wrapd(x - mx), dy = wrapd(y - my);
        if (dx * dx + dy * dy < 90 * 90) continue;
        if (clear(x, y, r + 26)) { isles[n] = {x, y, r}; break; }
      }
    }
    for (auto &c : cops) c.on = false;
    bx = mx - 20; by = my + 30; hd = 0; spd = 0; vx = vy = 0; rev = false;
    hp = 100; hurtT = 0; timeLeft = 60; copT = 0; gearT = 0; carrying = false; delivered = 0; cash = 0;
    camX = bx; camY = by;
    placePackage();
  }

  void hurt(float d) {
    if (hurtT > 0) return;
    hp -= d; hurtT = 0.7f;
    fx.kick(3); fx.doFlash(RED, 0.3f); led(255, 0, 30);
  }

  void spawnCop() {
    for (auto &c : cops) if (!c.on) {
      float a = fx.frand() * 6.283f;
      c = {wrap(bx + cosf(a) * 110), wrap(by + sinf(a) * 110), a + 3.14f, 0, true, 0};
      if (!clear(c.x, c.y, 6)) { c.on = false; continue; }
      fx.popup("POLICE!", COPBLUE, 1, 64, 26);
      return;
    }
  }

  // Push a point out of every island; returns true on contact.
  bool collide(float &x, float &y, float r) {
    bool hit = false;
    for (const auto &i : isles) {
      if (i.r <= 0) continue;
      float dx = wrapd(x - i.x), dy = wrapd(y - i.y), d = sqrtf(dx * dx + dy * dy);
      float m = i.r + r;
      if (d < m && d > 0.01f) { x = wrap(x + dx / d * (m - d)); y = wrap(y + dy / d * (m - d)); hit = true; }
    }
    return hit;
  }

  void sim(float dt, const Pad &p) override {
    if (p.ok) {
      rev = !rev; gearT = 1;
      fx.popup(rev ? "REVERSE" : "FORWARD", rev ? ORANGE : TEAL, 1, 64, 100);
      led(rev ? 255 : 0, rev ? 120 : 200, rev ? 0 : 255);
    }
    if (gearT > 0) gearT -= dt;
    float steer = p.steer();
    float turn = 2.6f * (0.35f + 0.65f * fminf(1, fabsf(spd) / 50));
    hd += steer * turn * dt * (spd < -2 ? -1 : 1);
    float target = rev ? -32 : 82;
    spd += (target - spd) * fminf(1, dt * (rev ? 1.6f : 1.1f));
    float fxh = sinf(hd), fyh = -cosf(hd);
    // velocity slides toward the heading: a little drift
    vx += (fxh * spd - vx) * fminf(1, dt * 3.5f);
    vy += (fyh * spd - vy) * fminf(1, dt * 3.5f);
    bx = wrap(bx + vx * dt); by = wrap(by + vy * dt);
    if (collide(bx, by, 5)) {
      float imp = sqrtf(vx * vx + vy * vy);
      if (imp > 25) { hurt(imp * 0.2f); fx.burst(64, 64, 10, SAND, 40, 0.4f); }
      spd *= -0.3f; vx *= -0.3f; vy *= -0.3f;
    }
    if (hurtT > 0) hurtT -= dt;
    // wake
    if (fabsf(spd) > 20 && (int(clock * 40) & 1)) {
      float sx = wrapd(bx - fxh * 7 * (spd > 0 ? 1 : -1) - camX) + 64, sy = wrapd(by - fyh * 7 * (spd > 0 ? 1 : -1) - camY) + 64;
      fx.spawn(sx + camX - 64, sy + camY - 64, fx.frange(-6, 6), fx.frange(-6, 6), 0.9f, rgb(150, 220, 230));
    }
    // package and marina
    if (!carrying) {
      float dx = wrapd(pkX - bx), dy = wrapd(pkY - by);
      if (dx * dx + dy * dy < 100) {
        carrying = true; copT = 1.5f;
        fx.popup("GOT THE GOODS!", SUN, 1, 64, 30); fx.doFlash(SUN, 0.25f); led(255, 200, 0);
        cash += 50;
      }
    } else {
      float dx = wrapd(mx - bx), dy = wrapd(my - by);
      if (dx * dx + dy * dy < 14 * 14) {
        carrying = false; ++delivered;
        long pay = 250 + 50L * delivered + long(hp);
        cash += pay; timeLeft += 22;
        char b[22]; snprintf(b, sizeof b, "DELIVERED +$%ld", pay);
        fx.popup(b, CASH, 1, 64, 30); fx.popup("+22s", TEAL, 1, 64, 40); fx.doFlash(CASH, 0.3f); led(0, 255, 80);
        for (auto &c : cops) if (c.on) { c.on = false; fx.burst(wrapd(c.x - camX) + camX, wrapd(c.y - camY) + camY, 10, COPBLUE, 30, 0.5f); }
        placePackage();
      }
    }
    // police boats while carrying
    int copsOn = 0;
    for (auto &c : cops) if (c.on) ++copsOn;
    if (carrying) {
      copT -= dt;
      int maxCops = 1 + delivered / 2; if (maxCops > NCOP) maxCops = NCOP;
      if (copT <= 0 && copsOn < maxCops) { spawnCop(); copT = fmaxf(3, 7 - delivered * 0.5f); }
    }
    for (auto &c : cops) {
      if (!c.on) continue;
      float dx = wrapd(bx - c.x), dy = wrapd(by - c.y);
      float want = atan2f(dx, -dy);
      float da = want - c.h;
      while (da > 3.14159f) da -= 6.28318f;
      while (da < -3.14159f) da += 6.28318f;
      c.h += clampf(da, -2.0f * dt, 2.0f * dt);
      float top = 74 + delivered * 2.5f;
      c.s += (top - c.s) * fminf(1, dt * 0.8f);
      c.x = wrap(c.x + sinf(c.h) * c.s * dt); c.y = wrap(c.y - cosf(c.h) * c.s * dt);
      if (collide(c.x, c.y, 5)) c.s *= 0.3f;
      if (c.hitT > 0) c.hitT -= dt;
      if (dx * dx + dy * dy < 9 * 9 && c.hitT <= 0) {
        hurt(14); c.hitT = 1; c.s = -20;
        vx += sinf(c.h) * 60; vy -= cosf(c.h) * 60;
      }
      if (dx * dx + dy * dy > 240 * 240) c.on = false;
    }
    if (copsOn) policeLights(*this, clock);
    else { ar = 0; ag = rev ? 20 : 40; ab = rev ? 0 : 60; if (rev) ar = 60; }
    // camera leads in the direction of travel
    float lx = wrap(bx + vx * 0.35f), ly = wrap(by + vy * 0.35f);
    camX = wrap(camX + wrapd(lx - camX) * fminf(1, dt * 4));
    camY = wrap(camY + wrapd(ly - camY) * fminf(1, dt * 4));
    if (!demo) timeLeft -= dt;
    if (hp <= 0) {
      hp = 0;
      fx.burst(wrapd(bx - camX) + camX, wrapd(by - camY) + camY, 40, ORANGE, 80, 0.9f, 0, 2);
      fx.kick(6); fx.doFlash(WHITE, 0.8f);
      finish(true);
    } else if (timeLeft <= 0) { timeLeft = 0; finish(false, "TIME UP", SUN); }
  }

  void idle(float dt) override { for (auto &c : cops) if (c.on) { policeLights(*this, clock); break; } }

  Pad ai() override {
    Pad p;
    float tx = carrying ? mx : pkX, ty = carrying ? my : pkY;
    float dx = wrapd(tx - bx), dy = wrapd(ty - by);
    // steer around islands: push away and slide along the shore toward the goal
    float gl = sqrtf(dx * dx + dy * dy) + 0.01f;
    float ux = dx / gl, uy = dy / gl;
    for (const auto &i : isles) {
      if (i.r <= 0) continue;
      float nx = wrapd(bx - i.x), ny = wrapd(by - i.y);
      float d = sqrtf(nx * nx + ny * ny) + 0.01f;
      float w = clampf((i.r + 34 - d) / 22, 0, 1.6f);
      if (w <= 0) continue;
      nx /= d; ny /= d;
      float tx2 = -ny, ty2 = nx;
      if (tx2 * ux + ty2 * uy < 0) { tx2 = -tx2; ty2 = -ty2; }
      ux += (nx * 0.7f + tx2 * 1.3f) * w; uy += (ny * 0.7f + ty2 * 1.3f) * w;
    }
    dx = ux; dy = uy;
    float want = atan2f(dx, -dy), da = want - hd;
    while (da > 3.14159f) da -= 6.28318f;
    while (da < -3.14159f) da += 6.28318f;
    p.tilt = clampf(da * 2, -1, 1);
    if (rev) p.tilt = -p.tilt;
    aiStuck = fabsf(spd) < 12 && !rev ? aiStuck + 1 / 60.f : 0;
    if (aiStuck > 0.6f) { p.ok = true; aiRev = 0.8f; aiStuck = 0; }
    if (rev) { aiRev -= 1 / 60.f; if (aiRev <= 0) p.ok = true; }
    return p;
  }

  // ---- drawing ----
  void hull(Canvas &c, float x, float y, float h, uint16_t body, uint16_t stripe, bool cop) {
    float s = sinf(h), co = cosf(h);
    auto P = [&](float lx, float ly, float &ox, float &oy) { ox = x + lx * co - ly * s; oy = y + lx * s + ly * co; };
    float ax, ay, bx2, by2, cx, cy, dx, dy, ex, ey;
    P(0, -9, ax, ay); P(-3.5f, -3, bx2, by2); P(3.5f, -3, cx, cy); P(-3.5f, 6, dx, dy); P(3.5f, 6, ex, ey);
    c.fillTri(ax, ay, bx2, by2, cx, cy, body);
    c.fillTri(bx2, by2, cx, cy, dx, dy, body);
    c.fillTri(cx, cy, dx, dy, ex, ey, body);
    float wx, wy, w2x, w2y, w3x, w3y;
    P(-2.5f, -1, wx, wy); P(2.5f, -1, w2x, w2y); P(0, -4, w3x, w3y);
    c.fillTri(wx, wy, w2x, w2y, w3x, w3y, rgb(30, 40, 70));
    float sx1, sy1, sx2, sy2;
    P(-3, 3, sx1, sy1); P(3, 3, sx2, sy2);
    c.line(int(sx1), int(sy1), int(sx2), int(sy2), stripe);
    if (cop) {
      bool ph = int(clock * 9) & 1;
      float lx, ly; P(0, 1, lx, ly);
      c.glow(int(lx), int(ly), 7, ph ? rgb(150, 0, 0) : rgb(0, 30, 160));
      c.pixel(int(lx), int(ly), ph ? RED : COPBLUE);
    }
  }

  void world(Canvas &c) override {
    int sx = int(fx.sx), sy = int(fx.sy);
    float ox = camX - 64, oy = camY - 64;
    // water with shimmering wave marks on a world grid
    c.fillRect(0, 0, 128, 128, rgb(10, 110, 150));
    int gx0 = int(floorf(ox / 10)), gy0 = int(floorf(oy / 10));
    for (int gy = gy0; gy < gy0 + 14; ++gy)
      for (int gx = gx0; gx < gx0 + 14; ++gx) {
        uint32_t hh = hash(((gx % 64) + 64) % 64, ((gy % 64) + 64) % 64);
        float ph = sinf(clock * 2 + (hh & 63) * 0.1f);
        if (ph < 0.2f) continue;
        int x = int(gx * 10 + (hh & 7) - ox) + sx, y = int(gy * 10 + ((hh >> 3) & 7) - oy) + sy;
        c.hline(x, x + 2, y, ph > 0.8f ? rgb(170, 240, 250) : rgb(60, 170, 200));
      }
    // islands
    for (const auto &i : isles) {
      if (i.r <= 0) continue;
      int x = int(wrapd(i.x - camX)) + 64 + sx, y = int(wrapd(i.y - camY)) + 64 + sy;
      if (x < -50 || x > 178 || y < -50 || y > 178) continue;
      int r = int(i.r);
      c.fillCircle(x, y, r + 7, rgb(40, 190, 200));
      c.fillCircle(x, y, r + 2, SAND);
      c.fillCircle(x, y, r - 3, rgb(40, 160, 90));
      for (int k = 0; k < 3; ++k) {
        uint32_t hh = hash(int(i.x) + k, int(i.y));
        palmTop(c, x + int(hh % (r)) - r / 2, y + int((hh >> 8) % r) - r / 2, 6, GREEN, rgb(90, 60, 40));
      }
    }
    // marina: a dock with a neon sign
    {
      int x = int(wrapd(mx - camX)) + 64 + sx, y = int(wrapd(my - camY)) + 64 + sy;
      c.fillRect(x - 2, y - 16, 22, 4, rgb(150, 100, 60));
      c.fillRect(x - 2, y + 12, 22, 4, rgb(150, 100, 60));
      for (int k = 0; k < 5; ++k) { c.pixel(x - 1 + k * 5, y - 12, rgb(80, 50, 30)); c.pixel(x - 1 + k * 5, y + 16, rgb(80, 50, 30)); }
      int pulse = int((sinf(clock * 5) * 0.5f + 0.5f) * 3);
      if (carrying) {
        c.glow(x, y, 16 + pulse, rgb(0, 60, 40));
        c.rect(x - 9 - pulse, y - 9 - pulse, 18 + pulse * 2, 18 + pulse * 2, CASH);
      }
      c.textOutlined(x + 6, y - 4, "M", PINK, INK, 1);
    }
    if (!carrying) {
      int x = int(wrapd(pkX - camX)) + 64 + sx, y = int(wrapd(pkY - camY)) + 64 + sy + int(sinf(clock * 4) * 1.5f);
      c.glow(x, y, 10, rgb(90, 70, 0));
      c.fillRect(x - 3, y - 3, 7, 7, rgb(190, 130, 60));
      c.rect(x - 3, y - 3, 7, 7, rgb(110, 70, 30));
      c.hline(x - 3, x + 3, y, rgb(110, 70, 30));
    }
    fx.drawParticles(c, -ox + sx, -oy + sy);
    for (const auto &cp : cops) if (cp.on) hull(c, wrapd(cp.x - camX) + 64 + sx, wrapd(cp.y - camY) + 64 + sy, cp.h, rgb(240, 240, 250), COPBLUE, true);
    bool blink = hurtT > 0 && (int(hurtT * 20) & 1);
    if (!(st == OVER || st == RESULTS)) hull(c, wrapd(bx - camX) + 64 + sx, wrapd(by - camY) + 64 + sy, hd, blink ? WHITE : rgb(250, 250, 255), PINK, false);
    // arrow to the objective when it's off screen
    float tx = carrying ? mx : pkX, ty = carrying ? my : pkY;
    float dx = wrapd(tx - camX), dy = wrapd(ty - camY);
    if (fabsf(dx) > 58 || fabsf(dy) > 58) {
      float a = atan2f(dy, dx), k = 54 / fmaxf(fabsf(cosf(a)), fabsf(sinf(a)));
      float ax = 64 + cosf(a) * k, ay = 64 + sinf(a) * k;
      uint16_t col = carrying ? CASH : SUN;
      c.fillTri(ax + cosf(a) * 6, ay + sinf(a) * 6, ax + cosf(a + 2.4f) * 5, ay + sinf(a + 2.4f) * 5, ax + cosf(a - 2.4f) * 5, ay + sinf(a - 2.4f) * 5, col);
    }
    fx.drawPopups(c, 0, 0);
    fx.drawFlash(c);
  }

  void hud(Canvas &c) override {
    hudCash(c, 2, 2);
    timer(c, timeLeft);
    bar(c, 3, 122, 34, hp / 100, hp < 30 && (int(clock * 6) & 1) ? RED : GREEN);
    const char *g = rev ? "R" : "F";
    c.fillRect(110, 106, 16, 20, INK);
    c.textCentered(118, 109, g, rev ? ORANGE : TEAL, 2);
    if (carrying) c.textOutlined(80, 2, "HOT", (int(clock * 4) & 1) ? RED : ORANGE, INK, 1);
  }

  void summary() override {
    line("DELIVERIES %ld", long(delivered));
    line("HULL %ld%%", long(hp));
  }
};

}  // namespace boat
