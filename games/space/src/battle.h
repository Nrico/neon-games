// STAR BATTLE: L/R fly, guns fire by themselves, OK launches a homing missile
// volley when the meter is full. Clear the waves; every fourth is a mothership.
#pragma once
#include "space.h"

namespace battle {

using namespace space;

enum Kind : uint8_t { DART, SAUCER, BOMBER };
enum Drop : uint8_t { GUN, SHIELD, MISSILE };

struct Battle : Base {
  struct Enemy { float x, y, bx, t, hurt, fire; int hp; uint8_t kind, path; bool on; } en[18];
  struct Shot { float x, y, vx, vy; bool on; } shot[36], bolt[28];
  struct Homer { float x, y, vx, vy, life; int tgt; bool on; } mis[6];
  struct Item { float x, y; uint8_t kind; bool on; } item[4];
  struct Boss { bool on; float x, y, t, hurt[3], fire, dying; int hp[3], max; } boss;
  static constexpr float PY = 108;
  float x = 64, vx = 0, fireT = 0, hurtT = 0, meter = 1, scroll = 0;
  int shields = 3, guns = 1, wave = 0, kills = 0, streak = 0, bosses = 0;
  int left = 0, groupLeft = 0; float groupT = 0, bannerT = 0, clearT = 0; uint8_t gKind = 0, gPath = 0; float gx = 64;

  const char *prefKey() const override { return "batBest"; }
  Battle() { accent = MAGENTA; endTitle = "SHIP LOST"; reset(); }
  int mult() const { int m = 1 + streak / 10; return m > 5 ? 5 : m; }

  void reset() override {
    fx.clear();
    for (auto &e : en) e.on = false;
    for (auto &s : shot) s.on = false;
    for (auto &s : bolt) s.on = false;
    for (auto &m : mis) m.on = false;
    for (auto &i : item) i.on = false;
    boss.on = false; x = 64; vx = 0; hurtT = 0; meter = 1; shields = 3; guns = 1;
    wave = 0; kills = streak = bosses = 0; score = 0;
    nextWave();
  }
  void nextWave() {
    ++wave; bannerT = 1.8f; clearT = 0; groupLeft = 0; groupT = 1.5f;
    if (wave % 4 == 0) {
      left = 0; boss = Boss();
      boss.on = true; boss.x = 64; boss.y = -30; boss.fire = 2;
      boss.hp[0] = boss.hp[1] = 16 + 5 * wave / 4; boss.max = boss.hp[2] = 40 + 7 * wave;
    } else left = 2 + (wave + 1) / 2 > 6 ? 6 : 2 + (wave + 1) / 2;     // groups in this wave
  }
  void spawnGroup() {
    int r = fx.rnd() % 10;
    gKind = wave < 2 ? DART : r < 5 ? DART : r < 8 || wave < 3 ? SAUCER : BOMBER;
    gPath = gKind == BOMBER ? 2 : fx.rnd() % 3;
    groupLeft = gKind == DART ? 5 : gKind == SAUCER ? 3 : 2;
    gx = fx.frange(30, 98); --left;
  }
  void spawnOne() {
    for (auto &e : en) if (!e.on) {
      int idx = --groupLeft;
      e = Enemy(); e.on = true; e.kind = gKind; e.path = gPath; e.t = 0;
      e.hp = (gKind == DART ? 1 : gKind == SAUCER ? 3 : 8) + wave / 5;
      e.bx = gPath == 2 ? 24 + idx * (gKind == DART ? 20 : gKind == SAUCER ? 40 : 60) + (gKind == BOMBER ? 10 : 0) : gx;
      e.x = e.bx; e.y = -10; e.fire = fx.frange(1.0f, 2.6f);
      return;
    }
    groupLeft = 0;
  }
  void fireBolt(float bx, float by, float ax, float ay) {
    for (auto &b : bolt) if (!b.on) { b = {bx, by, ax, ay, true}; return; }
  }
  void aimed(float bx, float by, float spd, float spread = 0) {
    float a = atan2f(PY - by, x - bx) + spread;
    fireBolt(bx, by, cosf(a) * spd, sinf(a) * spd);
  }
  void drop(float dx, float dy, int chance) {
    if (int(fx.rnd() % 100) >= chance) return;
    for (auto &i : item) if (!i.on) { int r = fx.rnd() % 10; i = {dx, dy, uint8_t(r < 4 ? GUN : r < 7 ? MISSILE : SHIELD), true}; return; }
  }
  void kill(Enemy &e) {
    e.on = false; ++kills; ++streak;
    long b = (e.kind == DART ? 10 : e.kind == SAUCER ? 30 : 80) * mult();
    score += b; meter = fminf(1, meter + 0.04f);
    uint16_t col = e.kind == DART ? MAGENTA : e.kind == SAUCER ? LIME : ORANGE;
    fx.burst(e.x, e.y, e.kind == BOMBER ? 26 : 12, col, 55, 0.6f, 0, e.kind == BOMBER ? 2 : 1);
    if (e.kind != DART) { char t[12]; snprintf(t, sizeof t, "+%ld", b); fx.popup(t, GOLD, 1, e.x, e.y); fx.kick(1.5f); }
    led(255, 40, 180);
    drop(e.x, e.y, e.kind == DART ? 6 : e.kind == SAUCER ? 16 : 45);
  }
  void hit() {
    if (hurtT > 0) return;
    --shields; hurtT = 1.8f; streak = 0; if (guns > 1) --guns;
    fx.kick(5); fx.doFlash(RED, 0.45f); led(255, 0, 0);
    fx.burst(x, PY, 20, CYAN, 60, 0.6f);
    for (auto &b : bolt) b.on = false;                         // breathing room
    if (shields <= 0) { fx.burst(x, PY, 40, ORANGE, 80, 1, 0, 2); finish(true); }
  }
  bool hurtBoss(float bx, float by, int dmg) {
    if (!boss.on || boss.dying > 0) return false;
    for (int k = 0; k < 2; ++k) {
      float tx = boss.x + (k ? 26 : -26);
      if (boss.hp[k] > 0 && fabsf(bx - tx) < 8 && fabsf(by - boss.y - 4) < 7) {
        boss.hp[k] -= dmg; boss.hurt[k] = 0.08f;
        if (boss.hp[k] <= 0) { score += 150; fx.burst(tx, boss.y + 4, 30, ORANGE, 60, 0.8f, 0, 2); fx.kick(4); drop(tx, boss.y, 100); if (boss.hp[1 - k] <= 0) fx.popup("CORE OPEN!", CYAN, 1, 64, 60); }
        return true;
      }
    }
    if (fabsf(bx - boss.x) < 17 && by < boss.y + 11 && by > boss.y - 12) {
      if (boss.hp[0] > 0 || boss.hp[1] > 0) { fx.spawn(bx, by, fx.frange(-20, 20), 20, 0.2f, CYAN); return true; }   // shielded
      boss.hp[2] -= dmg; boss.hurt[2] = 0.08f;
      if (boss.hp[2] <= 0) { boss.dying = 1.6f; for (auto &b : bolt) b.on = false; }
      return true;
    }
    return false;
  }

  void sim(float dt, const Pad &p) override {
    ar = 10; ag = 0; ab = 40;
    scroll += dt * 40;
    if (bannerT > 0) bannerT -= dt;
    if (hurtT > 0) hurtT -= dt;
    vx += (p.steer() * 98 - vx) * fminf(1, dt * 14);
    x = clampf(x + vx * dt, 7, 120);
    meter = fminf(1, meter + dt / 9);
    if ((int(clock * 60) & 1)) fx.spawn(x + fx.frange(-1, 1), PY + 6, 0, 40, 0.25f, (int(clock * 20) & 1) ? CYAN : BLUE);
    // guns
    fireT -= dt;
    if (fireT <= 0) {
      fireT = 0.15f;
      for (int g = 0; g < guns; ++g) for (auto &s : shot) if (!s.on) { float o = g - (guns - 1) / 2.f; s = {x + o * 5, PY - 6, guns > 2 ? o * 16 : 0, -190, true}; break; }
    }
    if (p.ok && meter >= 1) {
      meter = 0; led(255, 200, 0); fx.kick(1.5f);
      for (int k = 0; k < 6; ++k) mis[k] = {x, PY, (k - 2.5f) * 34, -30, 2.2f, -1, true};
    }
    // waves
    if (!boss.on) {
      groupT -= dt;
      if (groupLeft > 0) { if (groupT <= 0) { spawnOne(); groupT = gPath == 2 ? 0.05f : 0.32f; } }
      else if (left > 0) { if (groupT <= 0) { spawnGroup(); groupT = 0; } }
    }
    int alive = 0;
    float diff = fminf(1, wave / 14.f);
    for (auto &e : en) {
      if (!e.on) continue;
      ++alive; e.t += dt; if (e.hurt > 0) e.hurt -= dt;
      float spd = 1 + diff * 0.5f;
      if (e.path == 0) { e.y += 34 * spd * dt; e.x = e.bx + 34 * sinf(e.t * 2.1f); }
      else if (e.path == 1) { e.y = -10 + 74 * sinf(fminf(e.t * 0.55f * spd, 1.5708f)) + fmaxf(0, e.t * 0.55f * spd - 1.5708f) * 80; e.x = 64 + (e.bx > 64 ? 1 : -1) * 56 * cosf(e.t * 1.5f); }
      else {
        float slot = e.kind == BOMBER ? 30 : 26 + (int(e.bx) % 3) * 9;
        if (e.t < 5 || e.kind == BOMBER) { e.y += (slot - e.y) * fminf(1, dt * 1.8f); e.x = e.bx + 9 * sinf(clock * 1.4f); if (e.kind == BOMBER && e.t > 9) e.y += dt * 40; }
        else { e.y += 62 * spd * dt; e.x += clampf(x - e.x, -1, 1) * 24 * dt; }
      }
      if (e.kind != DART && e.y > 0 && e.y < 80) {
        e.fire -= dt;
        if (e.fire <= 0) {
          e.fire = (e.kind == SAUCER ? 2.4f : 2.0f) - diff * 0.7f;
          if (e.kind == SAUCER) aimed(e.x, e.y, 46 + diff * 18);
          else for (int k = -1; k <= 1; ++k) aimed(e.x, e.y, 42 + diff * 14, k * 0.35f);
        }
      }
      if (e.y > 136) { e.on = false; continue; }
      float r = e.kind == BOMBER ? 9 : 6;
      if (fabsf(e.x - x) < r + 2 && fabsf(e.y - PY) < r + 1) { if (hurtT <= 0) { kill(e); hit(); if (st != PLAY && !demo) return; continue; } }
      for (auto &s : shot) if (s.on && fabsf(s.x - e.x) < r && fabsf(s.y - e.y) < r) {
        s.on = false; e.hurt = 0.08f;
        if (--e.hp <= 0) { kill(e); break; }
      }
    }
    if (boss.on) simBoss(dt, diff);
    for (auto &s : shot) if (s.on) { s.x += s.vx * dt; s.y += s.vy * dt; if (s.y < -4) s.on = false; else if (hurtBoss(s.x, s.y, 1)) s.on = false; }
    for (auto &m : mis) if (m.on) {
      m.life -= dt; if (m.life <= 0) { m.on = false; continue; }
      float tx = m.x, ty = -20, bd = 1e9f; Enemy *te = nullptr;
      for (auto &e : en) if (e.on) { float d = fabsf(e.x - m.x) + fabsf(e.y - m.y); if (d < bd) { bd = d; tx = e.x; ty = e.y; te = &e; } }
      if (!te && boss.on && boss.dying <= 0) { ty = boss.y + 4; tx = boss.hp[0] > 0 ? boss.x - 26 : boss.hp[1] > 0 ? boss.x + 26 : boss.x; }
      float d = sqrtf((tx - m.x) * (tx - m.x) + (ty - m.y) * (ty - m.y)) + 0.01f;
      m.vx += ((tx - m.x) / d * 150 - m.vx) * fminf(1, dt * 6); m.vy += ((ty - m.y) / d * 150 - m.vy) * fminf(1, dt * 6);
      m.x += m.vx * dt; m.y += m.vy * dt;
      fx.spawn(m.x, m.y, 0, 10, 0.3f, GOLD);
      bool gone = hurtBoss(m.x, m.y, 5);
      if (te && d < 7) { te->hp -= 5; te->hurt = 0.1f; if (te->hp <= 0) kill(*te); gone = true; }
      if (gone) { m.on = false; fx.burst(m.x, m.y, 8, GOLD, 40, 0.3f); }
    }
    for (auto &b : bolt) if (b.on) {
      b.x += b.vx * dt; b.y += b.vy * dt;
      if (b.x < -4 || b.x > 132 || b.y > 132 || b.y < -10) b.on = false;
      else if (hurtT <= 0 && fabsf(b.x - x) < 4 && fabsf(b.y - PY) < 5) { b.on = false; hit(); if (st != PLAY && !demo) return; }
    }
    for (auto &i : item) if (i.on) {
      i.y += 30 * dt; if (i.y > 134) i.on = false;
      if (fabsf(i.x - x) < 11 && fabsf(i.y - PY) < 10) {
        i.on = false; score += 20; led(0, 255, 160); fx.burst(i.x, i.y, 12, LIME, 45, 0.5f);
        if (i.kind == GUN) { if (guns < 4) ++guns; fx.popup("GUNS UP", MAGENTA, 1, x, PY - 16); }
        else if (i.kind == SHIELD) { if (shields < 4) ++shields; fx.popup("SHIELD", CYAN, 1, x, PY - 16); }
        else { meter = 1; fx.popup("MISSILES", GOLD, 1, x, PY - 16); }
      }
    }
    if (!boss.on && left == 0 && groupLeft == 0 && alive == 0) {
      clearT += dt;
      if (clearT > 0.8f) { score += 50 * wave; char t[20]; snprintf(t, sizeof t, "WAVE CLEAR +%d", 50 * wave); fx.popup(t, GOLD, 1, 64, 88); nextWave(); }
    }
  }
  void simBoss(float dt, float diff) {
    Boss &b = boss;
    b.t += dt; for (auto &q : b.hurt) if (q > 0) q -= dt;
    if (b.dying > 0) {
      b.dying -= dt; ar = 200; ag = 80;
      if (int(clock * 14) != int((clock - dt) * 14)) { fx.burst(b.x + fx.frange(-28, 28), b.y + fx.frange(-10, 12), 14, fx.rnd() & 1 ? ORANGE : GOLD, 50, 0.6f, 0, 2); fx.kick(3); }
      if (b.dying <= 0) {
        b.on = false; ++bosses; score += 1000 * bosses; meter = 1;
        fx.doFlash(WHITE, 1); fx.kick(7); led(255, 255, 255); fx.burst(b.x, b.y, 50, CYAN, 90, 1.1f, 0, 2);
        char t[18]; snprintf(t, sizeof t, "+%d", 1000 * bosses); fx.popup(t, GOLD, 2, 64, 50);
        nextWave();
      }
      return;
    }
    b.y += (28 - b.y) * fminf(1, dt * 1.2f);
    b.x = 64 + 26 * sinf(b.t * 0.7f);
    b.fire -= dt;
    if (b.fire <= 0 && b.y > 15) {
      bool open = b.hp[0] <= 0 && b.hp[1] <= 0;
      int step = int(b.t) % 6;
      if (open) { for (int k = -2; k <= 2; ++k) aimed(b.x, b.y + 10, 44 + diff * 12, k * 0.38f + 0.1f * sinf(b.t)); b.fire = 1.7f - diff * 0.4f; }
      else { for (int k = 0; k < 2; ++k) if (b.hp[k] > 0) aimed(b.x + (k ? 26 : -26), b.y + 10, 48 + diff * 14, step < 3 ? 0 : (k ? -0.2f : 0.2f)); b.fire = 1.15f - diff * 0.35f; }
    }
    if (fmodf(b.t, 7) < dt && b.t > 3) { gKind = DART; gPath = 0; gx = fx.frange(30, 98); groupLeft = 3; groupT = 0; }
    if (groupLeft > 0) { groupT -= dt; if (groupT <= 0) { spawnOne(); groupT = 0.35f; } }
  }

  Pad ai() override {
    Pad p;
    float bestD = 1e9f; int dir = 0;
    float tx = 64;
    if (boss.on) tx = boss.hp[0] > 0 ? boss.x - 26 : boss.hp[1] > 0 ? boss.x + 26 : boss.x;
    else { float ly = -20; for (auto &e : en) if (e.on && e.y > ly && e.y < 92) { ly = e.y; tx = e.x; } }
    for (auto &i : item) if (i.on && i.y > 50) tx = i.x;
    for (int d = -1; d <= 1; ++d) {
      float danger = 0;
      for (int k = 1; k <= 7; ++k) {
        float ft = k * 0.09f, px = clampf(x + d * 90 * fminf(ft, 0.35f), 7, 120);
        for (auto &b : bolt) if (b.on) { float ex = b.x + b.vx * ft - px, ey = b.y + b.vy * ft - PY; if (fabsf(ex) < 8 && fabsf(ey) < 9) danger += 60; }
        for (auto &e : en) if (e.on && fabsf(e.x - px) < 14 && fabsf(e.y + 40 * ft - PY) < 14) danger += 60;
      }
      danger += fabsf(x + d * 14 - tx) * 0.5f;
      if (danger < bestD) { bestD = danger; dir = d; }
    }
    p.leftDown = dir < 0; p.rightDown = dir > 0;
    int n = 0; for (auto &e : en) if (e.on) ++n;
    p.ok = meter >= 1 && (n >= 4 || (boss.on && boss.y > 20));
    return p;
  }

  // ---- drawing ----
  void drawEnemy(Canvas &c, const Enemy &e) {
    int ex = int(e.x + fx.sx), ey = int(e.y + fx.sy);
    bool w = e.hurt > 0;
    if (e.kind == DART) {
      uint16_t q = w ? WHITE : MAGENTA;
      c.glow(ex, ey, 8, rgb(70, 0, 50));
      c.fillTri(ex - 5, ey - 4, ex + 6, ey - 4, ex + 0.5f, ey + 6, dim(q, 120));
      c.line(ex - 5, ey - 4, ex, ey + 5, q); c.line(ex + 5, ey - 4, ex, ey + 5, q); c.line(ex - 5, ey - 4, ex, ey - 2, q); c.line(ex + 5, ey - 4, ex, ey - 2, q);
      c.pixel(ex, ey, WHITE);
    } else if (e.kind == SAUCER) {
      uint16_t q = w ? WHITE : LIME;
      c.glow(ex, ey, 9, rgb(10, 70, 10));
      c.fillCircle(ex, ey - 2, 3, rgb(120, 230, 255));
      c.hline(ex - 4, ex + 4, ey, q); c.hline(ex - 7, ex + 7, ey + 1, q); c.hline(ex - 6, ex + 6, ey + 2, dim(q, 170)); c.hline(ex - 3, ex + 3, ey + 3, dim(q, 100));
      c.pixel(ex - 5 + int(clock * 12) % 11, ey + 1, WHITE);
    } else {
      uint16_t q = w ? WHITE : ORANGE;
      c.glow(ex, ey, 13, rgb(80, 30, 0));
      c.fillRect(ex - 6, ey - 5, 13, 9, dim(q, 100)); c.rect(ex - 6, ey - 5, 13, 9, q);
      c.fillRect(ex - 10, ey - 2, 4, 7, q); c.fillRect(ex + 7, ey - 2, 4, 7, q);
      c.fillRect(ex - 2, ey, 5, 5, int(clock * 6) & 1 ? RED : GOLD);
    }
  }
  void drawBoss(Canvas &c) {
    const Boss &b = boss;
    int bx = int(b.x + fx.sx), by = int(b.y + fx.sy);
    c.glow(bx, by, 34, rgb(50, 0, 70));
    uint16_t hull = rgb(70, 40, 120), edge = b.dying > 0 && (int(clock * 20) & 1) ? WHITE : VIOLET;
    c.fillTri(bx - 38, by - 2, bx, by - 14, bx, by + 6, hull); c.fillTri(bx + 38, by - 2, bx, by - 14, bx, by + 6, hull);
    c.line(bx - 38, by - 2, bx, by - 14, edge); c.line(bx + 38, by - 2, bx, by - 14, edge);
    c.line(bx - 38, by - 2, bx - 12, by + 8, edge); c.line(bx + 38, by - 2, bx + 12, by + 8, edge);
    for (int k = -3; k <= 3; ++k) c.pixel(bx + k * 9, by - 5 + (k < 0 ? -k : k), int(clock * 5 + k + 9) & 1 ? GOLD : MAGENTA);
    for (int k = 0; k < 2; ++k) {
      int tx = bx + (k ? 26 : -26);
      uint16_t q = b.hp[k] <= 0 ? rgb(50, 40, 60) : b.hurt[k] > 0 ? WHITE : RED;
      c.fillCircle(tx, by + 4, 5, dim(q, 130)); c.fillCircle(tx, by + 4, 3, q); c.vline(tx, by + 6, by + 11, q); c.vline(tx + 1, by + 6, by + 11, q);
    }
    bool open = b.hp[0] <= 0 && b.hp[1] <= 0;
    c.fillCircle(bx, by, 9, rgb(30, 10, 60));
    c.fillCircle(bx, by, open ? 6 + (int(clock * 8) & 1) : 4, b.hurt[2] > 0 ? WHITE : open ? CYAN : rgb(60, 60, 110));
    if (!open) { c.line(bx - 9, by + 9, bx + 9, by + 9, CYAN); c.line(bx - 14, by + 4, bx - 9, by + 9, CYAN); c.line(bx + 14, by + 4, bx + 9, by + 9, CYAN); }
  }
  void world(Canvas &c) override {
    int t = (wave - 1) / 4 % 4;
    const uint16_t neb[4] = {rgb(40, 0, 60), rgb(60, 14, 20), rgb(0, 40, 50), rgb(20, 30, 0)};
    const uint16_t pl[4] = {rgb(90, 170, 255), rgb(255, 130, 70), rgb(120, 255, 210), rgb(255, 110, 220)};
    gradient(c, 0, 127, rgb(2, 1, 12), neb[t]);
    stars(c, x * 0.3f, -scroll * 2, clock, 70);
    float py = fmodf(scroll * 0.18f, 220) - 40;
    planet(c, 96, int(py), 20, pl[t], dim(pl[t], 30), 1);
    if (boss.on) drawBoss(c);
    for (const auto &e : en) if (e.on) drawEnemy(c, e);
    for (const auto &i : item) if (i.on) {
      uint16_t q = i.kind == GUN ? MAGENTA : i.kind == SHIELD ? CYAN : GOLD;
      int ix = int(i.x), iy = int(i.y);
      c.glow(ix, iy, 9, dim(q, 130)); c.fillRect(ix - 4, iy - 5, 9, 11, INK); c.rect(ix - 4, iy - 5, 9, 11, q);
      c.text(ix - 2, iy - 3, i.kind == GUN ? "G" : i.kind == SHIELD ? "S" : "M", q, 1);
    }
    for (const auto &s : shot) if (s.on) { int sx = int(s.x), sy = int(s.y); c.vline(sx, sy, sy + 4, CYAN); c.pixel(sx, sy, WHITE); c.pixelAdd(sx - 1, sy + 1, rgb(0, 80, 90)); c.pixelAdd(sx + 1, sy + 1, rgb(0, 80, 90)); }
    for (const auto &m : mis) if (m.on) { c.glow(int(m.x), int(m.y), 4, GOLD); c.pixel(int(m.x), int(m.y), WHITE); }
    for (const auto &b : bolt) if (b.on) { int q = int(b.x), r = int(b.y); c.glow(q, r, 5, rgb(200, 40, 40)); c.fillCircle(q, r, 1, WHITE); c.pixel(q - 2, r, RED); c.pixel(q + 2, r, RED); c.pixel(q, r - 2, RED); c.pixel(q, r + 2, RED); }
    if (!(st == OVER || st == RESULTS) && !(hurtT > 0 && (int(clock * 16) & 1))) {
      int sx = int(x + fx.sx), sy = int(PY + fx.sy), b = int(vx * 0.03f);
      c.glow(sx, sy, 12, rgb(0, 40, 70));
      c.fillTri(sx - 6 + b, sy + 5, sx + 7 + b, sy + 5, sx + 0.5f, sy - 7, rgb(30, 60, 120));
      c.line(sx, sy - 7, sx - 6, sy + 5 - b, WHITE); c.line(sx, sy - 7, sx + 6, sy + 5 + b, WHITE); c.line(sx - 6, sy + 5 - b, sx, sy + 2, CYAN); c.line(sx + 6, sy + 5 + b, sx, sy + 2, CYAN);
      c.vline(sx, sy - 3, sy, MAGENTA); c.vline(sx - 6, sy + 1, sy + 4 - b, CYAN); c.vline(sx + 6, sy + 1, sy + 4 + b, CYAN);
    }
    fx.drawParticles(c, fx.sx, fx.sy); if (!demo) fx.drawPopups(c, 0, 0); fx.drawFlash(c);
  }
  void hud(Canvas &c) override {
    hudScore(c, 2, 2);
    for (int i = 0; i < (shields > 3 ? shields : 3); ++i) { uint16_t q = i < shields ? CYAN : rgb(50, 50, 80); int hx = 120 - i * 8; c.fillRect(hx, 2, 5, 4, q); c.hline(hx + 1, hx + 3, 6, q); c.pixel(hx + 2, 7, q); }
    if (mult() > 1) { char b[6]; snprintf(b, sizeof b, "x%d", mult()); c.textCenteredOutlined(64, 2, b, GOLD, INK, 1); }
    bool rdy = meter >= 1;
    bar(c, 3, 122, 28, meter, rdy ? (int(clock * 6) & 1 ? WHITE : GOLD) : rgb(150, 110, 30));
    if (rdy) c.textOutlined(35, 119, "OK!", GOLD, INK, 1);
    if (boss.on && boss.dying <= 0 && boss.y > 10) {
      int tot = (boss.hp[0] > 0 ? boss.hp[0] : 0) + (boss.hp[1] > 0 ? boss.hp[1] : 0) + (boss.hp[2] > 0 ? boss.hp[2] : 0);
      bar(c, 24, 11, 80, float(tot) / (boss.max + 2 * (16 + 5 * wave / 4)), RED);
    }
    if (bannerT > 0) {
      char b[16]; snprintf(b, sizeof b, "WAVE %d", wave);
      if (wave % 4 == 0) c.textCenteredOutlined(64, 46, int(clock * 6) & 1 ? "WARNING" : "", RED, INK, 2), c.textCenteredOutlined(64, 66, "MOTHERSHIP", GOLD, INK, 1);
      else c.textCenteredOutlined(64, 50, b, CYAN, INK, 2);
    }
  }
  void summary() override { line("WAVE %ld", wave); line("KILLS %ld", kills); line("MOTHERSHIPS %ld", bosses); }
};

}  // namespace battle
