// BIG CATCH: fishing off a boat as the sun goes down.
// Hold OK to wind up, release to cast. L/R drift the lure, hold OK to reel it in.
// When a fish bites ("!"), press OK to set the hook. Then hold OK to reel and let
// go when the line goes red, or it snaps. Watch for sharks. The day ends at sunset.
#pragma once
#include "miami.h"

namespace fish {

using namespace miami;

constexpr int WATER = 46, ROD_X = 30, ROD_Y = 22;

struct Species { const char *name; uint16_t col, fin; float len, speed, pull, stamina, minLb, maxLb; int value, dMin, dMax; float rarity; };
const Species SP[] = {
  {"SARDINE", rgb(190, 210, 230), rgb(120, 140, 170), 4, 30, 0.25f, 1.0f, 0.2f, 0.6f, 5, 50, 80, 1.0f},
  {"SNAPPER", rgb(255, 90, 110), rgb(200, 40, 70), 7, 26, 0.5f, 2.0f, 2, 9, 25, 60, 100, 0.8f},
  {"GROUPER", rgb(150, 110, 70), rgb(100, 70, 40), 10, 16, 0.75f, 3.5f, 10, 40, 60, 90, 120, 0.45f},
  {"TARPON", rgb(220, 230, 245), rgb(140, 170, 210), 11, 34, 0.85f, 3.0f, 20, 90, 120, 52, 85, 0.35f},
  {"MAHI", rgb(80, 230, 120), rgb(255, 214, 60), 9, 38, 0.7f, 2.5f, 8, 30, 80, 55, 90, 0.4f},
  {"MARLIN", rgb(40, 90, 200), rgb(80, 200, 255), 15, 44, 1.0f, 5.0f, 150, 500, 300, 90, 122, 0.12f},
  {"OLD BOOT", rgb(110, 80, 60), rgb(70, 50, 40), 5, 0, 0.15f, 0.3f, 1, 2, 1, 115, 122, 0.25f},
};
constexpr int NSP = sizeof(SP) / sizeof(SP[0]);

enum Phase : uint8_t { AIM, FLY, SINK, BITE, FIGHT, LANDED };
struct Fishy { float x, y, vx, t, lb, want; uint8_t sp; bool on, eyeing; };

struct Fish : Base {
  Fishy f[9];
  Phase ph = AIM; float phT = 0;
  float power = 0, lx = 0, ly = 0, lvx = 0, lvy = 0;  // lure
  int hooked = -1;
  float reel = 0, tension = 0, over = 0, surge = 0, surgeT = 0, stam = 0, dayT = 0;
  float sharkX = -40, sharkY = 100, sharkV = 0, sharkT = 8;
  int caught = 0, lost = 0; float bigLb = 0; const char *bigName = "-";
  char landed[24] = {}; char landed2[24] = {};
  float aiWait = 0;
  static constexpr float DAY = 100;

  const char *prefKey() const override { return "fishBest"; }
  Fish() { accent = SUN; reset(); }

  void spawnFish(Fishy &q) {
    float tot = 0; for (int i = 0; i < NSP; ++i) tot += SP[i].rarity;
    float r = fx.frand() * tot; int s = 0;
    for (; s < NSP - 1; ++s) { r -= SP[s].rarity; if (r <= 0) break; }
    const Species &k = SP[s];
    bool left = fx.rnd() & 1;
    q = {left ? -14.f : 142.f, fx.frange(k.dMin, k.dMax), (left ? 1 : -1) * k.speed * fx.frange(0.6f, 1.0f), fx.frand() * 5, 0, 0, uint8_t(s), true, false};
    if (s == NSP - 1) { bool any = false; for (const auto &o : f) if (&o != &q && o.on && o.sp == NSP - 1) any = true; if (any) { s = 1; q.sp = 1; q.y = fx.frange(SP[1].dMin, SP[1].dMax); } else { q.x = fx.frange(40, 120); q.vx = 0; } }   // boots just sit there
  }

  void reset() override {
    fx.clear();
    for (auto &q : f) spawnFish(q);
    for (auto &q : f) q.x = fx.frange(36, 124);
    ph = AIM; phT = 0; power = 0; hooked = -1; reel = tension = over = 0; dayT = 0;
    sharkX = -40; sharkT = 10; caught = lost = 0; bigLb = 0; bigName = "-"; cash = 0;
  }

  void toAim() { ph = AIM; phT = 0; power = 0; hooked = -1; tension = 0; over = 0; }
  void loseFish(const char *why) {
    fx.popup(why, RED, 1, 64, 30); led(255, 0, 0); fx.kick(2);
    if (hooked >= 0) { Fishy &q = f[hooked]; q.vx = (q.x > 70 ? 1 : -1) * 60; q.eyeing = false; }
    ++lost; toAim();
  }

  void sim(float dt, const Pad &p) override {
    phT += dt;
    if (!demo) dayT += dt;
    // fish swim; one that notices a moving lure comes for it
    for (int i = 0; i < 9; ++i) {
      Fishy &q = f[i];
      if (!q.on) { spawnFish(q); continue; }
      q.t += dt;
      if (i == hooked) continue;
      if (q.sp == NSP - 1 && q.t > 25) { q.on = false; continue; }
      const Species &k = SP[q.sp];
      bool lureIn = (ph == SINK) && ly > WATER;
      float dx = lx - q.x, dy = ly - q.y, d = sqrtf(dx * dx + dy * dy);
      if (lureIn && d < 26 && k.speed > 0 && !q.eyeing && fx.frand() < dt * 2.5f) q.eyeing = true;
      if (!lureIn) q.eyeing = false;
      if (q.eyeing) {
        q.x += dx / (d + 0.1f) * k.speed * 0.8f * dt; q.y += dy / (d + 0.1f) * k.speed * 0.8f * dt;
        q.vx = dx > 0 ? fabsf(q.vx) : -fabsf(q.vx);
        if (d < 3 && ph == SINK) { ph = BITE; phT = 0; hooked = i; led(255, 220, 0); fx.popup("!", SUN, 2, lx, ly - 18); }
      } else {
        q.x += q.vx * dt;
        q.y += sinf(q.t * 1.3f) * 3 * dt;
        if (q.x < -20 || q.x > 148) q.on = false;
      }
      if (q.sp == NSP - 1 && lureIn && d < 4) { ph = BITE; phT = 0; hooked = i; }
    }
    // shark patrol
    sharkT -= dt;
    if (sharkT <= 0 && sharkV == 0) { bool l = fx.rnd() & 1; sharkX = l ? -30 : 158; sharkV = l ? 40 : -40; sharkY = fx.frange(70, 110); }
    if (sharkV != 0) {
      if (ph == FIGHT && hooked >= 0) {           // smells the fight
        Fishy &q = f[hooked];
        float dx = q.x - sharkX, dy = q.y - sharkY, d = sqrtf(dx * dx + dy * dy) + 0.1f;
        sharkX += dx / d * 30 * dt; sharkY += dy / d * 30 * dt;
        sharkV = dx > 0 ? fabsf(sharkV) : -fabsf(sharkV);
        if (d < 8) { fx.burst(q.x, q.y, 16, RED, 40, 0.6f); q.on = false; hooked = -1; loseFish("SHARK ATE IT!"); sharkV = sharkV > 0 ? 70 : -70; }
      } else sharkX += sharkV * dt;
      if (sharkX < -60 || sharkX > 190) { sharkV = 0; sharkT = fx.frange(12, 22); }
    }
    switch (ph) {
      case AIM:
        lx = ROD_X; ly = ROD_Y;
        if (p.okDown) { power = fminf(1, power + dt * 0.9f); }
        else if (power > 0.05f) {
          ph = FLY; phT = 0; lx = ROD_X; ly = ROD_Y;
          lvx = 40 + power * 85; lvy = -40 - power * 30; led(0, 200, 255);
        } else power = 0;
        break;
      case FLY:
        lvy += 140 * dt; lx += lvx * dt; ly += lvy * dt;
        if (lx > 124) { lx = 124; lvx = 0; }
        if (ly >= WATER) { ly = WATER; ph = SINK; phT = 0; fx.burst(lx, WATER, 8, rgb(200, 240, 255), 25, 0.4f, 60); }
        break;
      case SINK: {
        if (p.okDown) {                                   // reel the lure back
          float dx = ROD_X - lx, dy = WATER - ly, d = sqrtf(dx * dx + dy * dy) + 0.1f;
          lx += dx / d * 32 * dt; ly += dy / d * 20 * dt;
          if (lx < ROD_X + 6) toAim();
        } else ly = fminf(122, ly + 14 * dt);
        lx = clampf(lx + p.steer() * 22 * dt, ROD_X + 6, 124);
      } break;
      case BITE:
        if (hooked >= 0) { f[hooked].x = lx; f[hooked].y = ly; }
        if (p.ok) {
          Fishy &q = f[hooked];
          const Species &k = SP[q.sp];
          q.lb = fx.frange(k.minLb, k.maxLb);
          stam = k.stamina * (0.7f + 0.3f * q.lb / k.maxLb);
          reel = sqrtf((lx - ROD_X) * (lx - ROD_X) + (ly - ROD_Y) * (ly - ROD_Y));
          ph = FIGHT; phT = 0; tension = 0.3f; surge = 0; surgeT = 0.5f;
          fx.popup("HOOKED!", SUN, 1, 64, 30); led(255, 255, 0); fx.kick(2);
        } else if (phT > 0.75f) { f[hooked].eyeing = false; f[hooked].vx *= -2; hooked = -1; ph = SINK; phT = 0; fx.popup("MISSED", ORANGE, 1, lx, ly - 14); }
        break;
      case FIGHT: {
        Fishy &q = f[hooked];
        const Species &k = SP[q.sp];
        surgeT -= dt;
        if (surgeT <= 0) { surge = surge > 0 ? 0 : fx.frange(0.5f, 1.0f); surgeT = surge > 0 ? fx.frange(0.5f, 1.1f) : fx.frange(0.8f, 2.0f); }
        float tired = clampf(stam / k.stamina, 0.25f, 1);
        float pull = k.pull * (0.35f + 0.65f * surge) * tired;
        float target = p.okDown ? 0.25f + pull * 0.95f : pull * 0.35f;
        tension += (target - tension) * fminf(1, dt * 6);
        if (p.okDown) { reel -= (26 - pull * 14) * dt; stam -= dt * (0.4f + tension); }
        else reel += pull * 22 * dt;
        stam -= dt * 0.1f;
        if (tension > 0.95f) over += dt; else over = fmaxf(0, over - dt * 2);
        // the fish thrashes around the end of the line
        float a = 0.3f + sinf(phT * 2.1f) * 0.5f + (surge > 0 ? sinf(phT * 9) * 0.3f : 0);
        q.x = ROD_X + cosf(a) * reel; q.y = fmaxf(WATER + 2, ROD_Y + sinf(a) * reel + 20);
        if (q.sp == 3 && surge > 0.8f && fmodf(phT, 3) < 0.6f) { q.y = WATER - 10 - sinf(fmodf(phT, 3) / 0.6f * 3.14f) * 14; }   // tarpon jumps
        if (q.y < WATER && q.sp == 3 && (int(clock * 30) & 1)) fx.spawn(q.x, WATER, fx.frange(-20, 20), -30, 0.5f, WHITE, 120);
        if (q.x > 126) q.x = 126;
        lx = q.x; ly = q.y;
        ar = 255 * tension; ag = 255 * (1 - tension); ab = 0;
        if (over > 0.3f) { loseFish("SNAP!"); break; }
        if (reel > 150) { loseFish("IT GOT AWAY"); break; }
        if (reel < 18) {
          ph = LANDED; phT = 0;
          int v = int(k.value * (0.5f + q.lb / k.maxLb));
          cash += v; ++caught;
          if (q.lb > bigLb && q.sp != NSP - 1) { bigLb = q.lb; bigName = k.name; }
          snprintf(landed, sizeof landed, "%s", k.name);
          snprintf(landed2, sizeof landed2, "%.1f LB  +$%d", q.lb, v);
          fx.doFlash(SUN, 0.3f); led(0, 255, 100);
          fx.burst(ROD_X + 8, WATER, 14, rgb(200, 240, 255), 40, 0.5f, 80);
        }
      } break;
      case LANDED:
        if (hooked >= 0) { f[hooked].x = ROD_X + 4; f[hooked].y = ROD_Y + 6 + sinf(phT * 10) * 2; }
        if (phT > 1.8f) { if (hooked >= 0) f[hooked].on = false; toAim(); }
        break;
    }
    if (ph != FIGHT) { float s = 0.5f + 0.5f * sinf(clock * 2); ar = 60 * s; ag = 30 * s; ab = 0; }
    if (dayT >= DAY && ph != FIGHT && ph != LANDED) finish(false, "SUNSET", ORANGE);
  }

  void idle(float dt) override { for (auto &q : f) if (q.on) q.x += q.vx * dt; }

  Pad ai() override {
    Pad p;
    switch (ph) {
      case AIM: aiWait += 1 / 60.f; p.okDown = aiWait < 0.6f + (int(clock) % 3) * 0.3f; if (!p.okDown) aiWait = 0; if (power == 0) aiWait = 0, p.okDown = true; break;
      case SINK: {
        float best = 999, tx = lx;
        for (const auto &q : f) if (q.on && SP[q.sp].speed > 0 && fabsf(q.y - ly) < 30) { float d = fabsf(q.x - lx); if (d < best) { best = d; tx = q.x; } }
        p.tilt = clampf((tx - lx) / 10, -1, 1);
        p.okDown = ly > 118 && phT > 6;
      } break;
      case BITE: p.ok = phT > 0.25f; break;
      case FIGHT: p.okDown = tension < 0.8f; break;
      default: break;
    }
    return p;
  }

  void fishSprite(Canvas &c, float x, float y, const Fishy &q, bool hooked_) {
    const Species &k = SP[q.sp];
    int ix = int(x), iy = int(y);
    int L = int(k.len), dir = q.vx >= 0 ? 1 : -1;
    if (hooked_) dir = (q.x > ROD_X + 30) ? -1 : 1;
    if (q.sp == NSP - 1) {                                   // boot
      c.fillRect(ix - 2, iy - 4, 3, 5, k.col); c.fillRect(ix - 2, iy, 6, 2, k.col); c.hline(ix - 2, ix + 3, iy + 2, k.fin);
      return;
    }
    int hgt = L / 3 + 1;
    for (int dx = -L / 2; dx <= L / 2; ++dx) {
      float t = float(dx) / (L / 2 + 0.5f);
      int hh = int(hgt * sqrtf(fmaxf(0, 1 - t * t)));
      c.vline(ix + dx * dir, iy - hh, iy + hh / 2, k.col);
      c.pixel(ix + dx * dir, iy + hh / 2, k.fin);
    }
    int tx = ix - (L / 2 + 1) * dir;
    float wag = sinf(q.t * 12) * 1.5f;
    c.fillTri(tx, iy, tx - 3 * dir, iy - 3 + wag, tx - 3 * dir, iy + 3 + wag, k.fin);
    c.pixel(ix + (L / 2 - 2) * dir, iy - 1, BLACK);
    if (q.sp == 5) c.line(ix + (L / 2) * dir, iy, ix + (L / 2 + 6) * dir, iy - 1, k.fin);   // marlin bill
    if (q.sp == 5 || q.sp == 4) c.line(ix - 2 * dir, iy - hgt, ix + 2 * dir, iy - hgt - 2, k.fin);
  }

  void world(Canvas &c) override {
    float k = clampf(dayT / DAY, 0, 1);
    // the sky runs from afternoon to dusk over the round
    uint16_t top = mix(rgb(60, 140, 230), rgb(30, 10, 70), int(k * 256));
    uint16_t mid = mix(rgb(150, 200, 250), rgb(220, 60, 140), int(k * 256));
    uint16_t bot = mix(rgb(255, 230, 190), rgb(255, 140, 60), int(k * 256));
    gradient(c, 0, WATER, top, mid, bot);
    int sunY = 6 + int(k * 44);
    if (k > 0.35f) sunDisc(c, 96, sunY, 11, clock); else c.fillCircle(96, sunY, 9, SUN);
    // distant skyline across the bay
    for (int i = 0; i < 9; ++i) { uint32_t hh = hash(i, 4); int bh = 4 + hh % 9; c.fillRect(44 + i * 9, WATER - bh, 7, bh, mix(rgb(90, 110, 150), rgb(60, 20, 80), int(k * 256))); }
    // water
    for (int y = WATER; y < 128; ++y) {
      int d = (y - WATER) * 3;
      uint16_t col = mix(mix(rgb(30, 190, 200), rgb(140, 60, 130), int(k * 200)), rgb(5, 20, 60), d);
      c.hline(0, 127, y, col);
    }
    for (int y = WATER; y < WATER + 4; ++y) for (int x = (int(clock * 10) + y * 7) % 9; x < 128; x += 9) c.pixel(x, y, mix(WHITE, bot, 120));
    // light shafts
    for (int k2 = 0; k2 < 4; ++k2) { int x0 = 50 + k2 * 22 + int(sinf(clock * 0.5f + k2) * 6); for (int y = WATER; y < 110; y += 2) c.pixelAdd(x0 + (y - WATER) / 4, y, rgb(10, 20, 20)); }
    // seagrass
    for (int g = 0; g < 26; ++g) {
      int gx = 4 + g * 5, gh = 6 + hash(g, 2) % 10;
      for (int s = 0; s < gh; ++s) c.pixel(gx + int(sinf(clock * 1.5f + g + s * 0.3f) * s * 0.15f), 127 - s, rgb(30, 110, 70));
    }
    // shark
    if (sharkV != 0) {
      int x = int(sharkX), y = int(sharkY), d = sharkV > 0 ? 1 : -1;
      for (int dx = -11; dx <= 11; ++dx) { int hh = int(4 * sqrtf(fmaxf(0, 1 - dx * dx / 130.f))); c.vline(x + dx * d, y - hh, y + hh / 2, rgb(90, 100, 120)); c.pixel(x + dx * d, y + hh / 2, rgb(200, 200, 210)); }
      c.fillTri(x, y - 4, x - 4 * d, y - 4, x - 2 * d, y - 9, rgb(90, 100, 120));
      c.fillTri(x - 11 * d, y, x - 16 * d, y - 5, x - 16 * d, y + 4, rgb(90, 100, 120));
      c.pixel(x + 8 * d, y - 1, BLACK);
    }
    for (int i = 0; i < 9; ++i) if (f[i].on && i != hooked) fishSprite(c, f[i].x, f[i].y, f[i], false);
    if (hooked >= 0 && f[hooked].on) fishSprite(c, f[hooked].x, f[hooked].y, f[hooked], true);
    // boat + angler
    c.fillTri(2, WATER - 6, 36, WATER - 6, 30, WATER + 2, WHITE);
    c.fillTri(2, WATER - 6, 30, WATER + 2, 6, WATER + 2, WHITE);
    c.hline(4, 34, WATER - 3, PINK);
    c.fillRect(12, WATER - 12, 9, 6, rgb(240, 240, 250));
    c.fillRect(13, WATER - 11, 7, 2, rgb(60, 90, 140));
    c.fillRect(22, WATER - 15, 3, 9, TEAL);                    // angler
    c.fillCircle(23, WATER - 17, 2, rgb(255, 210, 160));
    c.hline(21, 25, WATER - 19, SUN);
    float bend = ph == FIGHT ? tension * 6 : 0;
    c.line(24, WATER - 13, ROD_X, ROD_Y + int(bend), rgb(60, 40, 30));
    // line and lure
    if (ph != AIM) {
      int ex = int(lx), ey = int(ly);
      int mx = (ROD_X + ex) / 2, my = (ROD_Y + ey) / 2 + int((ph == FIGHT ? (1 - tension) : 1) * 8);
      uint16_t lc = ph == FIGHT ? mix(rgb(230, 230, 230), RED, int(tension * 256)) : rgb(230, 230, 230);
      c.line(ROD_X, ROD_Y + int(bend), mx, my, lc); c.line(mx, my, ex, ey, lc);
      if (ph == FLY || ph == SINK || ph == BITE) { c.fillCircle(ex, ey, 1, HOT); c.pixel(ex, ey, SUN); }
    }
    if (ph == AIM) {
      c.fillRect(ROD_X + 4, 38, 30, 4, INK);
      c.fillRect(ROD_X + 4, 38, int(30 * power), 4, mix(GREEN, RED, int(power * 256)));
    }
    if (ph == BITE && (int(clock * 10) & 1)) c.textCenteredOutlined(int(lx), int(ly) - 14, "!", SUN, INK, 2);
    if (ph == LANDED) {
      c.fillRectMix(10, 52, 108, 26, INK, 200);
      c.textCenteredOutlined(64, 55, landed, SUN, INK, 1);
      c.textCenteredOutlined(64, 66, landed2, CASH, INK, 1);
    }
    fx.drawParticles(c, 0, 0);
    fx.drawPopups(c, 0, 0);
    fx.drawFlash(c);
  }

  void hud(Canvas &c) override {
    hudCash(c, 2, 2);
    timer(c, DAY - dayT);
    if (ph == FIGHT) {
      c.fillRect(118, 50, 7, 62, INK);
      int h = int(58 * clampf(tension, 0, 1));
      uint16_t col = tension > 0.9f ? ((int(clock * 12) & 1) ? RED : WHITE) : mix(GREEN, RED, int(tension * 256));
      c.fillRect(119, 110 - h, 5, h, col);
      c.hline(117, 125, 110 - 52, WHITE);
      c.textOutlined(112, 40, "LINE", WHITE, INK, 1);
    }
    const char *hint = ph == AIM ? "HOLD OK, RELEASE" : ph == SINK ? "L/R DRIFT  OK REEL" : ph == FIGHT ? "HOLD OK REEL" : nullptr;
    if (hint && (int(clock * 1.5f) & 1)) c.textCenteredOutlined(64, 118, hint, WHITE, INK, 1);
  }

  void summary() override {
    line("FISH %ld", long(caught));
    if (bigLb > 0) { if (nLines < 3) snprintf(lines[nLines++], 22, "BIG %s %d LB", bigName, int(bigLb)); }
    line("GOT AWAY %ld", long(lost));
  }
};

}  // namespace fish
