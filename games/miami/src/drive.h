// OCEAN DRIVE: top-down cruise up a neon beach boulevard. L/R steer, OK fires.
// Hitting people or shooting anything raises your wanted level and the cops
// come after you. Lose them to cool off; lose all your health and you're WASTED.
#pragma once
#include "miami.h"

namespace drive {

using namespace miami;

constexpr float ROAD_L = 22, ROAD_R = 106, LANE_W = 21, PY = 98;
enum Kind : uint8_t { NONE, CAR, PED, COP, CASHB, FIX };

struct Ent {
  float x, y, vx, fwd;   // fwd: forward speed in px/s (world scroll is the player's speed)
  uint8_t kind; bool wreck; uint16_t col; float t, hit; bool block;
};
struct Shot { float x, y; bool on; };

struct Drive : Base {
  Ent e[30];
  Shot shots[6];
  float px = 64, pvx = 0, speed = 70, dist = 0, hp = 100, hurtT = 0, gunT = 0, muzzle = 0;
  float heat = 0, evadeT = 0, copT = 0, spawnD = 0, blockD = 0, scroll = 0;
  int stars = 0, maxStars = 0, kills = 0, busts = 0;
  float aiShoot = 0;

  const char *prefKey() const override { return "drvBest"; }
  Drive() { accent = PINK; reset(); }

  static float laneX(int i) { return ROAD_L + LANE_W * 0.5f + i * LANE_W; }

  void reset() override {
    fx.clear();
    for (auto &q : e) q.kind = NONE;
    for (auto &s : shots) s.on = false;
    px = laneX(2); pvx = 0; speed = 70; dist = 0; hp = 100; hurtT = gunT = muzzle = 0;
    stars = 0; maxStars = 0; evadeT = 0; copT = 2; spawnD = 0; blockD = 0; scroll = 0; kills = 0; busts = 0;
    cash = 0;
    for (int i = 0; i < 5; ++i) spawnTraffic(-10 - i * 30.0f);
  }

  Ent *slot() { for (auto &q : e) if (q.kind == NONE) return &q; return nullptr; }

  bool laneFree(float x, float y, float gap) const {
    for (const auto &q : e) if ((q.kind == CAR || q.kind == COP) && fabsf(q.x - x) < 12 && fabsf(q.y - y) < gap) return false;
    return true;
  }
  void spawnTraffic(float y) {
    int lane = int(fx.rnd() % 4);
    float x = laneX(lane);
    if (!laneFree(x, y, 30)) return;
    Ent *q = slot(); if (!q) return;
    static const uint16_t cols[6] = {rgb(255, 214, 80), rgb(60, 200, 255), rgb(255, 140, 40), rgb(170, 120, 255), rgb(240, 240, 250), rgb(60, 230, 120)};
    *q = {x, y, 0, speed * fx.frange(0.35f, 0.65f), CAR, false, cols[fx.rnd() % 6], 0, 0};
  }
  void spawnPed() {
    Ent *q = slot(); if (!q) return;
    bool left = fx.rnd() & 1;
    bool crosser = fx.frand() < 0.35f;
    static const uint16_t shirts[5] = {PINK, TEAL, SUN, ORANGE, rgb(255, 255, 255)};
    float x = left ? fx.frange(12, 20) : fx.frange(108, 116);
    *q = {x, -8, crosser ? (left ? 1.f : -1.f) * fx.frange(10, 18) : 0, fx.frange(-12, 12), PED, false, shirts[fx.rnd() % 5], fx.frand() * 4, 0};
  }
  void spawnCop(float y, float fwd) {
    float x = fminf(fmaxf(px + fx.frange(-20, 20), ROAD_L + 6), ROAD_R - 6);
    Ent *q = slot(); if (!q) return;
    *q = {x, y, 0, fwd, COP, false, WHITE, 0, 0};
  }
  void roadblock() {
    int gap = int(fx.rnd() % 4);
    for (int i = 0; i < 4; ++i) {
      if (i == gap || (stars < 5 && i == (gap + 2) % 4)) continue;
      Ent *q = slot(); if (!q) return;
      *q = {laneX(i), -14, 0, 0, COP, false, WHITE, 0, 0, true};
    }
    fx.popup("ROADBLOCK!", RED, 1, 64, 24);
  }

  void crime(int add, const char *why) {
    int before = stars;
    stars = stars + add > 5 ? 5 : stars + add;
    if (stars > maxStars) maxStars = stars;
    evadeT = 0;
    if (stars > before) { if (before == 0) copT = 1.2f; led(255, 0, 0); }
    if (why) fx.popup(why, SUN, 1, px, PY - 20);
  }
  void hurt(float dmg, float side) {
    if (hurtT > 0) return;
    hp -= dmg; hurtT = 0.8f;
    pvx = side * 70;
    fx.kick(3); fx.doFlash(RED, 0.3f); led(255, 0, 30);
    fx.burst(px, PY - 6, 10, ORANGE, 50, 0.4f);
  }
  void explode(Ent &q, bool big) {
    fx.burst(q.x, q.y, big ? 30 : 18, ORANGE, 70, 0.6f, 0, 2);
    fx.burst(q.x, q.y, 10, SUN, 40, 0.4f);
    q.wreck = true; q.fwd = 0; q.t = 0;
    fx.kick(big ? 4 : 2);
  }

  void sim(float dt, const Pad &p) override {
    // ---- player ----
    float steer = p.steer();
    float target = steer * 95;
    pvx += (target - pvx) * fminf(1, dt * 9);
    px += pvx * dt;
    if (px < 14) { px = 14; pvx = 0; }
    if (px > 114) { px = 114; pvx = 0; }
    speed = fminf(150, 70 + dist / 140);
    float travel = speed * dt;
    dist += travel; scroll += travel;
    cash += long(dist / 25) - long((dist - travel) / 25);
    if (hurtT > 0) hurtT -= dt;
    gunT -= dt; muzzle -= dt;
    if (p.ok && gunT <= 0) {
      for (auto &s : shots) if (!s.on) { s = {px, PY - 9, true}; break; }
      gunT = 0.16f; muzzle = 0.06f; led(255, 200, 80);
    }
    // ---- spawning ----
    spawnD -= travel;
    if (spawnD <= 0) {
      spawnD = fx.frange(22, 48) * (1.4f - fminf(0.5f, dist / 12000));
      if (fx.frand() < 0.72f) spawnTraffic(-20);
      if (fx.frand() < 0.55f) spawnPed();
      if (fx.frand() < 0.10f) { Ent *q = slot(); if (q) *q = {laneX(fx.rnd() % 4), -10, 0, 0, CASHB, false, CASH, 0, 0}; }
      if (fx.frand() < 0.025f) { Ent *q = slot(); if (q) *q = {laneX(fx.rnd() % 4), -10, 0, 0, FIX, false, AQUA, 0, 0}; }
    }
    int copsOn = 0;
    for (auto &q : e) if (q.kind == COP && !q.wreck && q.y > -20 && q.y < 140) ++copsOn;
    if (stars > 0) {
      copT -= dt;
      if (copT <= 0 && copsOn < 1 + stars) { spawnCop(140, speed + 30 + stars * 4); copT = fmaxf(1.4f, 6.5f - stars * 1.1f); }
      if (stars >= 3) { blockD -= travel; if (blockD <= 0) { roadblock(); blockD = fx.frange(700, 1100) - stars * 80; } }
      evadeT += dt * (copsOn ? 0.3f : 1.0f);
      if (evadeT > 7) {
        evadeT = 0; stars--;
        if (stars == 0) {
          long bonus = 100L * maxStars;
          cash += bonus; ++busts;
          char b[20]; snprintf(b, sizeof b, "EVADED +$%ld", bonus);
          fx.popup(b, CASH, 1, 64, 30); led(0, 255, 120);
        }
      }
    }
    // ---- entities ----
    for (auto &q : e) {
      if (q.kind == NONE) continue;
      q.t += dt;
      if (q.hit > 0) q.hit -= dt;
      if (q.kind == COP && !q.wreck && !q.block) {
        // chase: come up from behind, line up with the player, then ram
        float dy = q.y - PY;
        float want = dy > 30 ? speed + 34 : (dy > -6 ? speed + 12 : speed - 20);
        if (q.fwd > 0 || stars > 0) q.fwd += (want - q.fwd) * fminf(1, dt * 2);
        if (stars == 0) q.fwd += (speed * 0.5f - q.fwd) * fminf(1, dt);   // lost you: drift away
        float tx = stars ? px : q.x;
        float k = q.fwd > 0 ? 1 : 0;
        q.vx += ((tx - q.x) * 2.2f - q.vx) * fminf(1, dt * 3) * k;
        q.vx = clampf(q.vx, -55, 55);
      }
      if (q.kind == PED && !q.wreck) {
        if (q.vx != 0 && q.x > ROAD_L - 2 && q.x < ROAD_R + 2) {
          // crossers dodge if the car is bearing down
          if (fabsf(q.y - PY) < 40 && fabsf(q.x - px) < 10 && q.y < PY) q.vx *= 1 + dt * 2;
        }
        if (q.x < 6 || q.x > 122) q.vx = -q.vx;
      }
      if (q.wreck) { q.vx *= 1 - dt * 3; if (q.kind != PED && (int(q.t * 20) & 3) == 0) fx.spawn(q.x + fx.frange(-2, 2), q.y, fx.frange(-4, 4), -10, 0.7f, rgb(70, 60, 80)); }
      q.x += q.vx * dt;
      q.y += (speed - q.fwd) * dt;
      if (q.y > 150 || q.y < -60) { q.kind = NONE; continue; }
      // traffic keeps to lanes and avoids rear-ending
      if (q.kind == CAR && !q.wreck) {
        for (auto &o : e) if (&o != &q && (o.kind == CAR || o.kind == COP) && fabsf(o.x - q.x) < 10 && o.y < q.y && q.y - o.y < 20) q.fwd = fminf(q.fwd, o.fwd);
      }
    }
    // cop vs traffic: cops that hit a car are out
    for (auto &q : e) {
      if (q.kind != COP || q.wreck || q.block) continue;
      for (auto &o : e) {
        if (&o == &q || o.kind != CAR || fabsf(o.x - q.x) > 9 || fabsf(o.y - q.y) > 14) continue;
        explode(q, false); o.wreck = true; o.fwd = 0;
        fx.popup("COP CRASH", TEAL, 1, q.x, q.y - 10);
        cash += 50; break;
      }
    }
    // ---- shots ----
    for (auto &s : shots) {
      if (!s.on) continue;
      s.y -= 280 * dt;
      if (s.y < -6) { s.on = false; continue; }
      for (auto &q : e) {
        if (q.kind == NONE || q.wreck || q.kind == CASHB || q.kind == FIX) continue;
        float hw = q.kind == PED ? 2.5f : 5, hh = q.kind == PED ? 3.5f : 8;
        if (fabsf(s.x - q.x) > hw || fabsf(s.y - q.y) > hh) continue;
        s.on = false;
        if (q.kind == PED) { q.wreck = true; q.vx = (s.x < q.x ? 1 : -1) * 30; crime(1, nullptr); cash += 5; fx.burst(q.x, q.y, 6, q.col, 30, 0.4f); }
        else {
          q.hit = 0.1f; q.t += 0;
          explode(q, q.kind == COP);
          if (q.kind == COP) { cash += 150; ++kills; fx.popup("+$150", CASH, 1, q.x, q.y - 12); crime(1, nullptr); }
          else { cash += 50; fx.popup("+$50", CASH, 1, q.x, q.y - 12); crime(1, nullptr); }
          led(255, 120, 0);
        }
        break;
      }
    }
    // ---- player collisions ----
    for (auto &q : e) {
      if (q.kind == NONE) continue;
      float dx = q.x - px, dy = q.y - PY;
      if (q.kind == CASHB) {
        if (fabsf(dx) < 7 && fabsf(dy) < 9) { cash += 100; fx.popup("+$100", CASH, 1, q.x, q.y - 8); fx.burst(q.x, q.y, 10, CASH, 40, 0.5f); led(0, 255, 60); q.kind = NONE; }
        continue;
      }
      if (q.kind == FIX) {
        if (fabsf(dx) < 7 && fabsf(dy) < 9) { hp = fminf(100, hp + 40); fx.popup("REPAIRED", AQUA, 1, q.x, q.y - 8); led(0, 160, 255); q.kind = NONE; }
        continue;
      }
      if (q.wreck && q.kind == PED) continue;
      if (q.kind == PED) {
        if (fabsf(dx) < 6 && fabsf(dy) < 9) {
          q.wreck = true; q.vx = (dx >= 0 ? 1 : -1) * 70; q.fwd = speed * 0.6f;
          fx.burst(q.x, q.y, 8, q.col, 45, 0.5f);
          cash += 10; crime(1, "+1 STAR"); fx.kick(1.5f);
        }
        continue;
      }
      if (fabsf(dx) < 9 && fabsf(dy) < 14) {
        float side = dx >= 0 ? -1 : 1;
        if (q.kind == COP && !q.wreck) {
          hurt(8 + stars * 2, side);
          q.vx = -side * 70; q.fwd = speed - 60; q.y += 6;
          if (stars == 0) crime(1, "ASSAULT ON COP");
        } else {
          hurt(q.wreck ? 6 : 12, side);
          if (!q.wreck) { q.vx = -side * 50; q.wreck = true; q.fwd = 0; }
          q.y = fminf(q.y, PY - 16);
        }
      }
    }
    // ---- LED ----
    bool chased = stars > 0;
    if (chased) policeLights(*this, clock);
    else { ar = 30; ag = 0; ab = 40; }
    if (hp <= 0) {
      hp = 0;
      fx.burst(px, PY, 40, ORANGE, 90, 0.9f, 0, 2);
      fx.burst(px, PY, 20, SUN, 50, 0.6f);
      fx.kick(6); fx.doFlash(WHITE, 0.8f);
      finish(true);
    }
  }

  void idle(float dt) override {
    for (auto &q : e) if (q.kind == COP && !q.wreck) policeLights(*this, clock);
    if (stars > 0) policeLights(*this, clock);
  }

  Pad ai() override {
    Pad p;
    // steer toward the lane with the most room ahead, and shoot what's in the way
    float bestX = px, bestRoom = -1;
    for (int l = 0; l < 4; ++l) {
      float x = laneX(l), room = 200;
      for (const auto &q : e) if ((q.kind == CAR || q.kind == COP) && !q.wreck && fabsf(q.x - x) < 10 && q.y < PY + 6) room = fminf(room, PY - q.y);
      room -= fabsf(x - px) * 0.4f;
      if (room > bestRoom) { bestRoom = room; bestX = x; }
    }
    float d = bestX - px;
    p.tilt = clampf(d / 10, -1, 1);
    aiShoot -= 1.f / 60;
    for (const auto &q : e) if ((q.kind == COP || (q.kind == CAR && (fx.rnd() % 400) == 0)) && !q.wreck && fabsf(q.x - px) < 5 && q.y < PY && q.y > 10 && aiShoot <= 0) { p.ok = true; aiShoot = 0.5f; }
    return p;
  }

  // ---- drawing ----
  void car(Canvas &c, int x, int y, uint16_t col, bool cop, bool wreck, bool flash, bool player) {
    if (wreck) col = rgb(60, 55, 70);
    if (flash) col = WHITE;
    c.fillRectMix(x - 4, y - 6, 10, 15, INK, 120);                 // shadow
    c.fillRect(x - 4, y - 7, 9, 15, col);
    uint16_t glass = wreck ? rgb(30, 25, 35) : rgb(30, 40, 70);
    if (player) {
      c.fillRect(x - 3, y - 2, 7, 5, rgb(40, 10, 40));             // open top
      c.fillRect(x - 3, y - 3, 7, 1, glass);
      c.pixel(x - 1, y, rgb(255, 210, 160)); c.pixel(x + 1, y + 1, rgb(255, 210, 160));
    } else {
      c.fillRect(x - 3, y - 4, 7, 3, glass);
      c.fillRect(x - 3, y + 3, 7, 2, glass);
      if (!wreck) c.fillRect(x - 3, y - 1, 7, 4, mix(col, WHITE, 60));
    }
    if (cop && !wreck) {
      c.fillRect(x - 4, y - 7, 9, 3, rgb(20, 20, 40));
      c.fillRect(x - 4, y + 5, 9, 3, rgb(20, 20, 40));
      bool ph = int(clock * 9) & 1;
      c.fillRect(x - 3, y, 3, 2, ph ? RED : rgb(80, 0, 0));
      c.fillRect(x + 1, y, 3, 2, ph ? rgb(0, 0, 80) : COPBLUE);
      c.glow(ph ? x - 2 : x + 2, y + 1, 7, ph ? rgb(140, 0, 0) : rgb(0, 30, 150));
    }
    if (!wreck) {
      c.pixel(x - 3, y - 7, SUN); c.pixel(x + 3, y - 7, SUN);
      c.pixel(x - 3, y + 7, RED); c.pixel(x + 3, y + 7, RED);
    }
  }
  void ped(Canvas &c, const Ent &q) {
    int x = int(q.x), y = int(q.y);
    if (q.wreck) {
      c.fillRect(x - 2, y, 5, 2, q.col);
      c.pixel(x + 3, y, rgb(255, 210, 160));
      return;
    }
    int step = int(q.t * 8) & 1;
    c.pixel(x, y - 3, rgb(255, 210, 160));
    c.pixel(x + 1, y - 3, rgb(60, 30, 20));
    c.fillRect(x - 1, y - 2, 3, 3, q.col);
    c.pixel(x - 1 + step * 2, y + 1, rgb(40, 40, 60));
    c.pixel(x + 1 - step * 2, y + 2, rgb(40, 40, 60));
  }

  void world(Canvas &c) override {
    int sy = int(fx.sy), sx = int(fx.sx);
    int off = int(scroll) % 16;
    // beach and ocean on the left, hotels on the right
    for (int y = 0; y < 128; ++y) {
      int wave = int(sinf((y + scroll) * 0.12f + clock * 2) * 1.5f);
      c.hline(0, 3 + wave, y, rgb(20, 150, 190));
      c.hline(4 + wave, 4 + wave, y, rgb(200, 240, 250));
      c.hline(5 + wave, 9, y, SAND);
    }
    for (int k = -1; k < 4; ++k) {                                 // hotel blocks
      int by = k * 40 + int(scroll) % 40;
      static const uint16_t hc[4] = {rgb(255, 170, 200), rgb(140, 230, 220), rgb(255, 220, 150), rgb(190, 170, 255)};
      int idx = (k - int(scroll) / 40) & 3;
      c.fillRect(119, by, 9, 38, hc[idx]);
      for (int w = 0; w < 6; ++w) c.hline(121, 125, by + 4 + w * 6, rgb(60, 50, 90));
      c.hline(119, 127, by + 37, rgb(40, 30, 60));
    }
    // sidewalks
    c.fillRect(10, 0, 12, 128, rgb(225, 150, 175));
    c.fillRect(106, 0, 13, 128, rgb(225, 150, 175));
    for (int y = -16 + off; y < 128; y += 8) { c.hline(10, 21, y, rgb(200, 120, 150)); c.hline(106, 118, y, rgb(200, 120, 150)); }
    // asphalt
    c.fillRect(22, 0, 84, 128, rgb(44, 36, 66));
    for (int i = 1; i < 4; ++i) {
      int lx = int(ROAD_L + i * LANE_W);
      for (int y = -16 + off; y < 128; y += 16) c.fillRect(lx, y, 1, 8, rgb(200, 190, 220));
    }
    c.fillRect(22, 0, 1, 128, PINK); c.fillRect(105, 0, 1, 128, TEAL);
    // palms on the sidewalk
    for (int k = -1; k < 4; ++k) {
      int y = k * 48 + int(scroll) % 48;
      palmTop(c, 15, y, 7, GREEN, rgb(90, 60, 40));
      palmTop(c, 112, y + 24, 7, GREEN, rgb(90, 60, 40));
    }
    // entities: pickups and people first, cars over them
    for (const auto &q : e) {
      if (q.kind == CASHB) {
        int b = int(sinf(clock * 6 + q.x) * 1.5f);
        c.glow(int(q.x) + sx, int(q.y) + b + sy, 7, rgb(0, 90, 30));
        c.textOutlined(int(q.x) - 2 + sx, int(q.y) - 3 + b + sy, "$", CASH, INK, 1);
      } else if (q.kind == FIX) {
        c.fillRect(int(q.x) - 3 + sx, int(q.y) - 1 + sy, 7, 3, AQUA);
        c.fillRect(int(q.x) - 1 + sx, int(q.y) - 3 + sy, 3, 7, AQUA);
      } else if (q.kind == PED) ped(c, q);
    }
    for (const auto &q : e)
      if (q.kind == CAR || q.kind == COP) car(c, int(q.x) + sx, int(q.y) + sy, q.col, q.kind == COP, q.wreck, q.hit > 0, false);
    bool blink = hurtT > 0 && (int(hurtT * 20) & 1);
    car(c, int(px) + sx, int(PY) + sy, PINK, false, false, blink, true);
    if (muzzle > 0) c.glow(int(px) + sx, int(PY) - 10 + sy, 5, SUN);
    for (const auto &s : shots) if (s.on) { c.vline(int(s.x), int(s.y), int(s.y) + 3, SUN); c.pixelAdd(int(s.x), int(s.y) - 1, WHITE); }
    fx.drawParticles(c, sx, sy);
    if (stars > 0 && (st == PLAY || st == TITLE)) policeEdge(c, clock);
    fx.drawPopups(c, 0, 0);
    fx.drawFlash(c);
  }

  void hud(Canvas &c) override {
    c.darkenRect(0, 0, 128, 10, 1);
    hudCash(c, 2, 1);
    bool searching = stars > 0 && (int(clock * 3) & 1) && evadeT > 2;
    wantedStars(c, 127, 2, stars, searching);
    bar(c, 3, 122, 34, hp / 100, hp < 30 && (int(clock * 6) & 1) ? RED : GREEN);
  }

  void summary() override {
    line("DISTANCE %ldm", long(dist / 8));
    line("MAX WANTED %ld", long(maxStars));
    if (kills) line("COPS DOWN %ld", long(kills));
    else line("ESCAPES %ld", long(busts));
  }
};

}  // namespace drive
