// FAN BOAT: an airboat run up a winding Everglades channel at dusk.
// L/R turn (it slides like it's on ice), hold OK to rev the big fan.
// Gators bite, mangroves smash, sawgrass slows you. Three bites: WASTED.
#pragma once
#include "miami.h"

namespace fanboat {

using namespace miami;

enum Kind : uint8_t { NONE, GATOR, STUMP, BAG, LOG };
struct Thing { float x, y, vx, a, t; uint8_t kind; bool on; };

struct FanBoat : Base {
  Thing th[24];
  float x = 64, y = 0, vx = 0, vy = 0, hd = 0, camY = 0, fan = 0, boost = 1, hurtT = 0, nextY = 0, prog = 0, startY = 0, paid = 0, nextHeart = 2000;
  int lives = 3, bags = 0, dodged = 0;
  float aiBoost = 0;

  const char *prefKey() const override { return "fanBest"; }
  FanBoat() { accent = GREEN; reset(); }

  // Channel shape in world coordinates (y decreases going forward).
  static float center(float wy) { return 64 + 26 * sinf(wy * 0.011f) + 12 * sinf(wy * 0.029f + 1.3f); }
  static float halfW(float wy) { return 31 + 7 * sinf(wy * 0.006f + 0.5f); }

  void reset() override {
    fx.clear();
    for (auto &t : th) t.on = false;
    y = 0; x = center(y); vx = 0; vy = -30; hd = 0; camY = y - 96; fan = 0; boost = 1; hurtT = 0;
    nextY = y - 90; lives = 3; bags = 0; dodged = 0; cash = 0; prog = 0; paid = 0; nextHeart = 2000; startY = y;
  }

  Thing *slot() { for (auto &t : th) if (!t.on) return &t; return nullptr; }
  void populate() {
    while (nextY > camY - 40) {
      float wy = nextY, cx = center(wy), hw = halfW(wy);
      float diff = fminf(1, prog / 6000);
      float r = fx.frand();
      Thing *t = slot();
      if (t) {
        if (r < 0.28f + diff * 0.25f) *t = {cx + fx.frange(-hw + 6, hw - 6), wy, fx.frange(-8, 8), fx.frange(-0.4f, 0.4f), fx.frand() * 5, GATOR, true};
        else if (r < 0.60f) *t = {cx + fx.frange(-hw + 4, hw - 4), wy, 0, 0, 0, STUMP, true};
        else if (r < 0.75f) *t = {cx + fx.frange(-hw + 10, hw - 10), wy, 0, fx.frange(-0.5f, 0.5f), 0, LOG, true};
        else *t = {cx + fx.frange(-hw + 6, hw - 6), wy, 0, 0, fx.frand() * 6, BAG, true};
      }
      nextY -= fx.frange(34, 56) * (1 - diff * 0.35f);
    }
  }

  void bite(const char *why) {
    if (hurtT > 0) return;
#ifdef MIAMI_HOST
    if (!demo) printf("  fan hit: %s at %.0fm\n", why, prog / 8);
#endif
    --lives; hurtT = 1.2f;
    fx.kick(4); fx.doFlash(RED, 0.4f); led(255, 0, 0);
    fx.popup(why, RED, 1, 64, 40);
    if (lives <= 0) { fx.burst(x, y - camY, 30, ORANGE, 70, 0.8f, 0, 2); finish(true); }
  }

  void sim(float dt, const Pad &p) override {
    populate();
    float steer = p.steer();
    hd += steer * 3.0f * dt;
    bool rev = p.okDown && boost > 0.05f;
    if (rev) boost -= dt * 0.45f; else boost = fminf(1, boost + dt * 0.12f);
    float thrust = rev ? 190 : 105;
    float fxh = sinf(hd), fyh = -cosf(hd);
    vx += fxh * thrust * dt; vy += fyh * thrust * dt;
    // drag: light along the heading, heavier sideways (it still slides)
    float along = vx * fxh + vy * fyh, side = vx * -fyh + vy * fxh;
    along *= 1 - dt * 1.1f; side *= 1 - dt * 3.6f;
    float cx = center(y), hw = halfW(y), off = fabsf(x - cx);
    bool grass = off > hw, trees = off > hw + 22;
    if (grass) { along *= 1 - dt * 2.5f; side *= 1 - dt * 2; if (int(clock * 30) & 1) fx.spawn(x, y - camY, fx.frange(-20, 20), fx.frange(-20, 20), 0.5f, rgb(120, 160, 60)); }
    vx = along * fxh + side * -fyh; vy = along * fyh + side * fxh;
    x += vx * dt; y += vy * dt;
    if (trees) {
      float dir = x > cx ? 1 : -1;
      x = cx + dir * (hw + 22);
      float sp = sqrtf(vx * vx + vy * vy);
      vx = -dir * 40; vy *= 0.3f;
      if (sp > 60) bite("MANGROVES!");
      fx.burst(x, y - camY, 10, rgb(40, 120, 60), 40, 0.5f);
    }
    if (y - startY < -prog) prog = startY - y;
    if (prog >= nextHeart) { nextHeart += 2000; if (lives < 3) { ++lives; fx.popup("+1 HEART", HOT, 1, 64, 50); led(255, 0, 120); } }
    fan += dt * (rev ? 60 : 30);
    if (hurtT > 0) hurtT -= dt;
    // things
    for (auto &t : th) {
      if (!t.on) continue;
      t.t += dt;
      if (t.y > camY + 150) { t.on = false; if (t.kind == GATOR) ++dodged; continue; }
      float dx = t.x - x, dy = t.y - y;
      if (t.kind == GATOR) {
        // gators drift, then lunge when you're close
        float d = sqrtf(dx * dx + dy * dy);
        if (d < 30 && dy < 0) { t.vx += (x - t.x) * dt * 1.2f; t.a += clampf(atan2f(x - t.x, -(y - t.y)) - t.a, -dt * 2, dt * 2); }
        t.vx = clampf(t.vx, -16, 16);
        t.x += t.vx * dt; t.vx *= 1 - dt * 0.5f;
        float tc = center(t.y), th2 = halfW(t.y);
        if (t.x < tc - th2 + 4 || t.x > tc + th2 - 4) t.vx = -t.vx;
        if (fabsf(dx) < 6 && fabsf(dy) < 7) { bite("GATOR BITE!"); t.vx = dx > 0 ? 30 : -30; vx -= dx * 6; }
      } else if (t.kind == STUMP) {
        if (fabsf(dx) < 5 && fabsf(dy) < 5) { bite("STUMP!"); vx = -dx * 10; vy = 20; }
      } else if (t.kind == LOG) {
        if (fabsf(dx) < 10 && fabsf(dy) < 4) { vy *= 0.4f; vx += (dx > 0 ? -30 : 30); fx.burst(x, y - camY, 6, rgb(120, 80, 50), 30, 0.4f); fx.kick(1.5f); }
      } else if (t.kind == BAG) {
        if (fabsf(dx) < 7 && fabsf(dy) < 7) { t.on = false; ++bags; cash += 60; fx.popup("+$60", CASH, 1, t.x, t.y - camY - 8); fx.burst(t.x, t.y - camY, 10, CASH, 40, 0.5f); led(0, 255, 60); }
      }
    }
    // camera: player near the bottom third
    float target = y - 92;
    camY += (target - camY) * fminf(1, dt * 5);
    // wake behind the boat
    if (int(clock * 40) & 1) fx.spawn(x - fxh * 7, y - fyh * 7 - camY, fx.frange(-8, 8), fx.frange(4, 12), 0.6f, rgb(150, 200, 190));
    // distance pays: $1 per 10 px of progress
    if (prog - paid >= 10) { cash += long((prog - paid) / 10); paid = prog - fmodf(prog, 10); }
    ar = rev ? 120 : 20; ag = rev ? 100 : 60; ab = rev ? 0 : 20;
  }

  Pad ai() override {
    Pad p;
    // aim at the channel center a little ahead, dodge the nearest hazard
    float ly = y - 40, tx = center(ly);
    float nearest = 99;
    for (const auto &t : th) {
      if (!t.on || t.kind == BAG) continue;
      float dy = y - t.y;
      if (dy > -4 && dy < 55 && fabsf(t.x - x) < 13 && dy < nearest) {
        nearest = dy;
        float side = (t.x > center(t.y)) ? -1 : 1;
        tx = t.x + side * 16; ly = t.y;
      }
    }
    float want = atan2f(tx - x - vx * 0.45f, -(ly - y));
    float da = want - hd;
    p.tilt = clampf(da * 3, -1, 1);
    aiBoost -= 1 / 60.f;
    p.okDown = boost > 0.7f || (aiBoost > 0 && boost > 0.1f);
    if (boost > 0.95f) aiBoost = 1.5f;
    return p;
  }

  void gator(Canvas &c, const Thing &t, int ox, int oy) {
    float s = sinf(t.a), co = cosf(t.a);
    int x = int(t.x) + ox, y = int(t.y - camY) + oy;
    uint16_t body = rgb(40, 90, 50), dark = rgb(20, 55, 30);
    for (int k = -7; k <= 7; ++k) {
      int w = k < -4 ? 1 : (k > 4 ? 1 : 2);
      float wig = sinf(t.t * 4 + k * 0.5f) * (k > 2 ? 1.2f : 0.3f);
      int px = x + int(s * -k + co * wig), py = y + int(co * k + s * wig);
      c.fillRect(px - w, py - w / 2, w * 2 + 1, 1 + w / 2, (k & 1) ? body : dark);
    }
    int hx = x + int(s * 7), hy = y - int(co * 7);
    bool open = sinf(t.t * 3) > 0.6f;
    if (open) c.pixel(hx, hy, rgb(255, 120, 140));
    c.pixelAdd(hx - 1 + int(co), hy + int(s), rgb(200, 200, 0));
    c.pixelAdd(hx + 1 - int(co), hy - int(s), rgb(200, 200, 0));
  }

  void boatSprite(Canvas &c, int x, int y, bool blink) {
    float s = sinf(hd), co = cosf(hd);
    auto P = [&](float lx, float ly, float &ox, float &oy) { ox = x + lx * co - ly * s; oy = y + lx * s + ly * co; };
    float a[2], b[2], d[2], e[2], f[2];
    P(-4, -7, a[0], a[1]); P(4, -7, b[0], b[1]); P(-4, 6, d[0], d[1]); P(4, 6, e[0], e[1]); P(0, -9, f[0], f[1]);
    uint16_t hull = blink ? WHITE : rgb(230, 230, 210);
    c.fillTri(a[0], a[1], b[0], b[1], d[0], d[1], hull);
    c.fillTri(b[0], b[1], d[0], d[1], e[0], e[1], hull);
    c.fillTri(a[0], a[1], b[0], b[1], f[0], f[1], hull);
    float sx, sy; P(0, 0, sx, sy);
    c.fillCircle(int(sx), int(sy), 1, PINK);                       // driver seat
    float fx2, fy2; P(0, 6, fx2, fy2);                             // the fan cage
    int cx = int(fx2), cy = int(fy2);
    for (int k = 0; k < 16; ++k) { float aa = k * 0.3927f; c.pixel(cx + int(cosf(aa) * 5), cy + int(sinf(aa) * 5 * 0.5f + sinf(aa) * 0), rgb(160, 160, 180)); }
    for (int k = 0; k < 2; ++k) {
      float aa = fan + k * 3.14159f;
      c.line(cx, cy, cx + int(cosf(aa) * 4 * co), cy + int(cosf(aa) * 4 * s), rgb(220, 220, 240));
    }
    c.pixel(cx, cy, TEAL);
  }

  void world(Canvas &c) override {
    int sx = int(fx.sx), sy = int(fx.sy);
    for (int yy = 0; yy < 128; ++yy) {
      float wy = camY + yy;
      float cx = center(wy) + sx, hw = halfW(wy);
      int l = int(cx - hw), r = int(cx + hw);
      // dusk water picks up the sunset from top to bottom
      uint16_t water = mix(rgb(120, 40, 110), rgb(20, 70, 90), yy * 2);
      if (((int(wy) + int(clock * 8)) & 15) == 0) water = mix(water, rgb(255, 140, 120), 70);
      c.hline(l, r, yy + sy, water);
      uint16_t grass = rgb(90, 120, 50), grassD = rgb(60, 90, 40);
      c.hline(l - 22, l - 1, yy + sy, (int(wy) & 3) ? grass : grassD);
      c.hline(r + 1, r + 22, yy + sy, (int(wy) & 3) ? grass : grassD);
      c.hline(0, l - 23, yy + sy, rgb(20, 50, 30));
      c.hline(r + 23, 127, yy + sy, rgb(20, 50, 30));
      uint32_t hh = hash(int(wy), 3);
      if ((hh & 7) == 0) c.pixel(l - 2 - int(hh >> 8) % 18, yy + sy, rgb(170, 190, 90));
      if ((hh & 7) == 1) c.pixel(r + 2 + int(hh >> 8) % 18, yy + sy, rgb(170, 190, 90));
      // shoreline foam
      c.pixel(l, yy + sy, rgb(200, 220, 200)); c.pixel(r, yy + sy, rgb(200, 220, 200));
    }
    // mangrove canopy blobs on the dark banks
    int g0 = int(floorf(camY / 14));
    for (int g = g0; g < g0 + 11; ++g) {
      float wy = g * 14.0f;
      int y = int(wy - camY) + sy;
      float cx = center(wy) + sx, hw = halfW(wy);
      uint32_t hh = hash(g, 11);
      c.fillCircle(int(cx - hw - 30 - (hh & 7)), y, 7, rgb(30, 80, 45));
      c.fillCircle(int(cx + hw + 30 + ((hh >> 3) & 7)), y + 7, 7, rgb(30, 80, 45));
      c.fillCircle(int(cx - hw - 32 - (hh & 7)), y - 2, 4, rgb(50, 110, 60));
      c.fillCircle(int(cx + hw + 32 + ((hh >> 3) & 7)), y + 5, 4, rgb(50, 110, 60));
    }
    for (const auto &t : th) {
      if (!t.on) continue;
      int x = int(t.x) + sx, y = int(t.y - camY) + sy;
      switch (t.kind) {
        case GATOR: gator(c, t, sx, sy); break;
        case STUMP: c.fillCircle(x, y, 3, rgb(90, 60, 40)); c.fillCircle(x, y, 1, rgb(140, 100, 60)); break;
        case LOG: {
          float s = sinf(t.a), co = cosf(t.a);
          for (int k = -9; k <= 9; ++k) c.fillRect(x + int(co * k), y + int(s * k) - 1, 1, 3, (k & 3) ? rgb(110, 75, 45) : rgb(80, 50, 30));
        } break;
        case BAG: {
          c.fillCircle(x, y, 4, rgb(50, 140, 60));                 // lily pad
          int b = int(sinf(clock * 5 + t.t) * 1.2f);
          c.textOutlined(x - 2, y - 4 + b, "$", CASH, INK, 1);
        } break;
        default: break;
      }
    }
    fx.drawParticles(c, sx, sy);
    bool blink = hurtT > 0 && (int(hurtT * 20) & 1);
    if (!(st == OVER || st == RESULTS) || !wasted) boatSprite(c, int(x) + sx, int(y - camY) + sy, blink);
    // fireflies
    for (int k = 0; k < 10; ++k) {
      uint32_t hh = hash(k, 99);
      float fxp = fmodf((hh & 127) + sinf(clock * 0.7f + k) * 10 + 128, 128);
      float fyp = fmodf(((hh >> 7) & 127) + cosf(clock * 0.5f + k) * 8 + 128, 128);
      if (sinf(clock * 3 + k * 1.7f) > 0.3f) c.glow(int(fxp), int(fyp), 3, rgb(120, 140, 20));
    }
    fx.drawPopups(c, 0, 0);
    fx.drawFlash(c);
  }

  void hud(Canvas &c) override {
    hudCash(c, 2, 2);
    hearts(c, 104, 2, lives, 3);
    c.text(3, 117, "FAN", rgb(200, 200, 220), 1);
    bar(c, 23, 119, 30, boost, boost > 0.25f ? SUN : ORANGE);
    char b[12]; snprintf(b, sizeof b, "%dm", int(prog / 8));
    c.textOutlined(126 - Canvas::textWidth(b, 1), 117, b, WHITE, INK, 1);
  }

  void summary() override {
    line("DISTANCE %ldm", long(prog / 8));
    line("GATORS PASSED %ld", long(dodged));
    line("CASH BAGS %ld", long(bags));
  }
};

}  // namespace fanboat
