// JET SKI: slalom up the bay. L/R carve, OK hops. Pass between the buoys for
// cash and time; miss one and lose time. Hit a ramp to fly: tap OK in the air
// to spin for cash. Yachts and land don't move: hit them three times, WASTED.
#pragma once
#include "miami.h"

namespace jetski {

using namespace miami;

enum Kind : uint8_t { NONE, GATE, YACHT, RAMP, SEAWEED };
struct Thing { float x, y, w, vx; uint8_t kind; bool on, done; uint16_t col; };

struct JetSki : Base {
  Thing th[16];
  float x = 64, vx = 0, speed = 80, dist = 0, scroll = 0, nextD = 0;
  float z = 0, vz = 0, spin = 0, spinV = 0, hurtT = 0, timeLeft = 45, tilt = 0;
  int lives = 3, combo = 0, gates = 0, missed = 0, tricks = 0;
  float aiT = 0;
  static constexpr float PY = 96;

  const char *prefKey() const override { return "jetBest"; }
  JetSki() { accent = TEAL; reset(); }

  void reset() override {
    fx.clear();
    for (auto &t : th) t.on = false;
    x = 64; vx = 0; speed = 80; dist = 0; scroll = 0; nextD = 60;
    z = vz = spin = spinV = 0; hurtT = 0; timeLeft = 45; tilt = 0;
    lives = 3; combo = 0; gates = missed = tricks = 0; cash = 0;
  }
  Thing *slot() { for (auto &t : th) if (!t.on) return &t; return nullptr; }

  void spawn() {
    float diff = fminf(1, dist / 9000);
    Thing *t = slot(); if (!t) return;
    float r = fx.frand();
    if (r < 0.62f) {
      float gap = 34 - diff * 12;
      *t = {fx.frange(20 + gap / 2, 120 - gap / 2), -10, gap, 0, GATE, true, false, (fx.rnd() & 1) ? PINK : TEAL};
      nextD = fx.frange(55, 80);
    } else if (r < 0.80f) {
      bool left = fx.rnd() & 1;
      *t = {left ? -20.f : 148.f, -30, 0, (left ? 1 : -1) * fx.frange(14, 26 + diff * 16), YACHT, true, false, WHITE};
      nextD = fx.frange(30, 50);
    } else if (r < 0.92f) {
      *t = {fx.frange(30, 110), -10, 0, 0, RAMP, true, false, ORANGE};
      nextD = fx.frange(40, 60);
    } else {
      *t = {fx.frange(28, 112), -10, fx.frange(10, 18), 0, SEAWEED, true, false, GREEN};
      nextD = fx.frange(30, 50);
    }
  }

  void hurt(const char *why) {
    if (hurtT > 0 || z > 4) return;
    --lives; hurtT = 1.3f; combo = 0;
    fx.kick(4); fx.doFlash(RED, 0.4f); led(255, 0, 0);
    fx.popup(why, RED, 1, 64, 44);
    speed *= 0.6f;
    if (lives <= 0) { fx.burst(x, PY, 30, ORANGE, 70, 0.8f, 0, 2); finish(true); }
  }

  void sim(float dt, const Pad &p) override {
    float steer = p.steer();
    vx += steer * 260 * dt;
    vx *= 1 - dt * 2.4f;
    x += vx * dt;
    tilt += (steer - tilt) * fminf(1, dt * 8);
    if (x < 18) { x = 18; vx = 20; hurt("BEACH!"); }
    if (x > 122) { x = 122; vx = -20; }
    speed += (fminf(155, 85 + dist / 120) - speed) * fminf(1, dt * 0.8f);
    float travel = speed * dt;
    dist += travel; scroll += travel;
    if (hurtT > 0) hurtT -= dt;
    // hops and jumps
    if (p.ok) {
      if (z <= 0) { vz = 55; led(0, 200, 255); }
      else if (spinV == 0) { spinV = 14; led(255, 0, 200); }
    }
    if (z > 0 || vz > 0) {
      vz -= 170 * dt; z += vz * dt;
      if (spinV) { spin += spinV * dt; }
      if (z <= 0) {
        z = 0; vz = 0;
        if (spinV) {
          float turns = spin / 6.28318f;
          int full = int(turns + 0.2f);
          float frac = turns - floorf(turns);
          if (frac > 0.25f && frac < 0.75f) { hurt("WIPEOUT!"); }
          else if (full > 0) {
            ++tricks; long b = 120L * full * full;
            cash += b;
            char s[20];
            if (full == 1) snprintf(s, sizeof s, "360! +$%ld", b);
            else snprintf(s, sizeof s, "%dx SPIN +$%ld", full, b);
            fx.popup(s, SUN, 1, 64, 40); led(255, 200, 0);
          }
          spin = 0; spinV = 0;
        }
        fx.burst(x, PY, 10, rgb(200, 240, 255), 35, 0.4f);
      }
    }
    // spray
    if (z <= 0 && (int(clock * 40) & 1)) {
      fx.spawn(x - 2, PY + 5, -12 - vx * 0.1f, 25, 0.5f, rgb(190, 240, 255));
      fx.spawn(x + 2, PY + 5, 12 - vx * 0.1f, 25, 0.5f, rgb(190, 240, 255));
    }
    nextD -= travel;
    if (nextD <= 0) spawn();
    for (auto &t : th) {
      if (!t.on) continue;
      t.y += travel;
      t.x += t.vx * dt;
      if (t.y > 150 || (t.kind == YACHT && (t.x < -40 || t.x > 170))) { t.on = false; continue; }
      float dx = x - t.x, dy = PY - t.y;
      switch (t.kind) {
        case GATE:
          if (!t.done && t.y >= PY) {
            t.done = true;
            if (fabsf(dx) < t.w / 2 - 1) {
              ++gates; ++combo;
              long b = 25L * (combo < 8 ? combo : 8);
              cash += b; timeLeft += 1.5f;
              char s[18]; snprintf(s, sizeof s, combo > 1 ? "+$%ld x%d" : "+$%ld", b, combo);
              fx.popup(s, CASH, 1, t.x, PY - 18); led(0, 255, 100);
              fx.burst(t.x - t.w / 2, PY, 6, t.col, 30, 0.4f); fx.burst(t.x + t.w / 2, PY, 6, t.col, 30, 0.4f);
            } else {
              ++missed; combo = 0; timeLeft -= 3;
              fx.popup("MISSED -3s", ORANGE, 1, t.x, PY - 18); led(255, 80, 0);
            }
          }
          if (z <= 2 && fabsf(dy) < 3 && (fabsf(dx - t.w / 2) < 3 || fabsf(dx + t.w / 2) < 3)) { vx = -vx * 0.6f; fx.kick(1.5f); }
          break;
        case YACHT:
          if (fabsf(dx) < 17 && fabsf(dy) < 8) { hurt("YACHT!"); vx = dx > 0 ? 80 : -80; }
          break;
        case RAMP:
          if (z <= 0 && fabsf(dx) < 7 && fabsf(dy) < 5) { vz = 120; fx.popup("AIR!", WHITE, 1, 64, 50); led(255, 140, 0); }
          break;
        case SEAWEED:
          if (z <= 0 && fabsf(dx) < t.w / 2 && fabsf(dy) < 5) speed *= 1 - dt * 3;
          break;
        default: break;
      }
    }
    if (!demo) timeLeft -= dt;
    ar = 0; ag = 80; ab = 100;
    if (z > 0) { ar = 120; ag = 0; ab = 160; }
    if (timeLeft <= 0) { timeLeft = 0; finish(false, "TIME UP", SUN); }
  }

  Pad ai() override {
    Pad p;
    float tx = 70;
    float best = 999;
    for (const auto &t : th) {
      if (!t.on || t.done) continue;
      if (t.kind == GATE && t.y < PY && PY - t.y < best) { best = PY - t.y; tx = t.x; }
    }
    for (const auto &t : th) if (t.on && t.kind == YACHT && t.y < PY && PY - t.y < 50 && fabsf(t.x - x) < 28) tx = t.x + (x > t.x ? 34 : -34);
    float want = (tx - x) * 3 - vx;
    p.tilt = clampf(want / 40, -1, 1);
    if (z > 20 && spinV == 0 && vz > 0) p.ok = true;
    return p;
  }

  void buoy(Canvas &c, int x, int y, uint16_t col) {
    int bob = int(sinf(clock * 4 + x) * 1);
    c.fillCircle(x, y + bob, 2, col);
    c.pixel(x, y - 2 + bob, WHITE);
    c.glow(x, y + bob, 5, dim(col, 90));
  }
  void yacht(Canvas &c, int x, int y, bool right) {
    int d = right ? 1 : -1;
    c.fillRectMix(x - 16, y - 4, 34, 11, INK, 90);
    c.fillRect(x - 14, y - 5, 28, 10, WHITE);
    c.fillTri(x + d * 14, y - 5, x + d * 14, y + 5, x + d * 21, y, WHITE);
    c.fillRect(x - 8, y - 3, 14, 6, rgb(70, 90, 140));
    c.fillRect(x - 6, y - 2, 10, 4, rgb(220, 230, 255));
    c.hline(x - 14, x + 14, y + 4, PINK);
  }

  void world(Canvas &c) override {
    int sx = int(fx.sx), sy = int(fx.sy);
    // turquoise bay, deeper to the right
    for (int x = 0; x < 128; ++x) {
      uint16_t col = mix(rgb(40, 210, 210), rgb(10, 100, 170), x * 2);
      c.vline(x, 0, 127, col);
    }
    int off = int(scroll);
    for (int k = 0; k < 40; ++k) {
      uint32_t hh = hash(k, (off / 128) + (k > 19 ? 1 : 0));
      int x = 14 + int(hh % 114);
      int y = int((hh >> 8) % 128) + off % 128 - (k > 19 ? 128 : 0);
      if (y < 0 || y > 127) continue;
      if (sinf(clock * 3 + k) > -0.2f) c.hline(x + sx, x + 3 + sx, y + sy, rgb(190, 250, 250));
    }
    // beach on the left with umbrellas
    for (int y = 0; y < 128; ++y) {
      int wave = int(sinf((y - scroll) * 0.08f + clock * 2.5f) * 2);
      c.hline(0, 12 + wave, y, SAND);
      c.hline(13 + wave, 14 + wave, y, WHITE);
    }
    for (int k = -1; k < 4; ++k) {
      int y = k * 40 + int(scroll) % 40;
      uint16_t uc = ((k - int(scroll) / 40) & 1) ? PINK : TEAL;
      c.fillCircle(5, y, 4, uc); c.pixel(5, y, WHITE);
    }
    for (const auto &t : th) {
      if (!t.on) continue;
      int x = int(t.x) + sx, y = int(t.y) + sy;
      switch (t.kind) {
        case GATE: {
          int l = int(t.x - t.w / 2) + sx, r = int(t.x + t.w / 2) + sx;
          if (!t.done) for (int xx = l + 3; xx < r - 2; xx += 3) c.pixelAdd(xx, y, dim(t.col, 80));
          buoy(c, l, y, t.done ? GREY : t.col); buoy(c, r, y, t.done ? GREY : t.col);
        } break;
        case YACHT: yacht(c, x, y, t.vx > 0); break;
        case RAMP:
          c.fillTri(x - 7, y + 4, x + 7, y + 4, x, y - 6, rgb(255, 140, 40));
          c.fillTri(x - 5, y + 3, x + 5, y + 3, x, y - 3, SUN);
          break;
        case SEAWEED:
          for (int k = 0; k < 10; ++k) { uint32_t hh = hash(int(t.x) + k, 5); c.pixel(x - int(t.w / 2) + int(hh % int(t.w)), y - 3 + int((hh >> 8) % 7), rgb(40, 140, 60)); }
          break;
        default: break;
      }
    }
    fx.drawParticles(c, sx, sy);
    if (!((st == OVER || st == RESULTS) && wasted)) {
      int jx = int(x) + sx, jy = int(PY - z * 0.35f) + sy;
      // shadow on the water while airborne
      if (z > 0) c.fillRectMix(int(x) - 3 + sx, int(PY) + 2 + sy, 7, 3, INK, 120);
      float a = spin + tilt * 0.35f;
      float s = sinf(a), co = cosf(a);
      float sc = 1 + z * 0.006f;
      auto P = [&](float lx, float ly, float &ox, float &oy) { ox = jx + (lx * co - ly * s) * sc; oy = jy + (lx * s + ly * co) * sc; };
      float ax, ay, bx, by, cx, cy, dx, dy;
      P(0, -7, ax, ay); P(-3, 0, bx, by); P(3, 0, cx, cy); P(0, 5, dx, dy);
      bool blink = hurtT > 0 && (int(hurtT * 20) & 1);
      c.fillTri(ax, ay, bx, by, cx, cy, blink ? WHITE : PINK);
      c.fillTri(bx, by, cx, cy, dx, dy, blink ? WHITE : rgb(250, 250, 255));
      float rx, ry; P(0, 1, rx, ry);
      c.fillCircle(int(rx), int(ry), 1, TEAL);
      c.pixel(int(rx), int(ry) - 1, rgb(255, 210, 160));
    }
    fx.drawPopups(c, 0, 0);
    fx.drawFlash(c);
  }

  void hud(Canvas &c) override {
    hudCash(c, 2, 2);
    timer(c, timeLeft);
    hearts(c, 104, 2, lives, 3);
    if (combo > 1) { char b[10]; snprintf(b, sizeof b, "x%d", combo); c.textOutlined(104, 12, b, SUN, INK, 1); }
  }

  void summary() override {
    line("GATES %ld", long(gates));
    line("MISSED %ld", long(missed));
    line("TRICKS %ld", long(tricks));
  }
};

}  // namespace jetski
