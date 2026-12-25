// DIRT BIKE: side-view trail through the sunset. R = gas, L = brake, OK hops.
// In the air a fresh press of L/R rotates the bike (gas held from the ground
// does not); let go and it levels itself for the landing. The camera pulls back
// to keep the landing in view, and a marker shows where and how you'll land:
// white = good, orange = rough, red = crash or water.
// Jump the canals, flip for cash, and reach checkpoints before time runs out.
#pragma once
#include "miami.h"

namespace dirt {

using namespace miami;

constexpr int SEG = 8, RING = 160;          // ground sample every 8 px, 1280 px of track kept
constexpr float GRAV = 330, BIKE_X = 32, CP_EVERY = 900;
constexpr float GAS = 145, LAUNCH_MAX = 165, HOP_MAX = 190;   // top speed ~207 px/s, about 1 s of air
constexpr float SPIN = 7.5f, ROUGH = 0.8f, CRASH = 1.5f;      // landing angle limits, radians
constexpr float ZMIN = 0.38f, GROUND_Y = 98;

struct Dirt : Base {
  float h[RING]; uint8_t water[RING]; int genI = 0;   // heights by segment index (mod RING)
  float hcur = 0, base = 0;
  float x = 0, y = 0, vx = 0, vy = 0, ang = 0, w = 0, lastX = 0;
  float zoom = 1, focus = 0;                 // camera: scale, and the world height drawn at GROUND_Y
  bool air = false; float airT = 0, spin = 0;
  bool latchL = false, latchR = false;       // buttons still held from before takeoff
  float landX = 0, landY = 0, landT = 0;     // predicted touchdown
  float timeLeft = 35, nextCp = CP_EVERY, wheelie = 0;
  int flips = 0, cps = 0, bestFlip = 0;
  struct Bag { float x, y; bool on; } bags[6];
  float aiHop = 0; bool aiFlip = false;

  int X(float wx) const { return int(floorf(BIKE_X + (wx - x) * zoom)); }
  int Y(float wy) const { return int(floorf(GROUND_Y + (wy - focus) * zoom)); }

  const char *prefKey() const override { return "dirtBest"; }
  Dirt() { accent = ORANGE; reset(); }

  // ---- track generation ----
  void push(float v, bool wet = false) { h[genI % RING] = v; water[genI % RING] = wet; ++genI; }
  void bag(float wx, float wy) { for (auto &b : bags) if (!b.on) { b = {wx, wy, true}; return; } }
  void feature() {
    float r = fx.frand();
    int start = genI;
    if (genI < 30) { for (int i = 0; i < 6; ++i) push(hcur); return; }
    if (r < 0.22f) {                                     // rolling hills
      int n = 10 + fx.rnd() % 10; float a = fx.frange(4, 9);
      for (int i = 0; i < n; ++i) push(hcur + sinf(i * 0.45f) * a);
      hcur = h[(genI - 1) % RING];
    } else if (r < 0.48f) {                               // kicker ramp onto a downslope landing
      int up = 4 + fx.rnd() % 3; float rise = fx.frange(20, 34);
      for (int i = 1; i <= up; ++i) push(hcur - rise * i / up);
      float top = hcur - rise;
      for (int i = 1; i <= 3; ++i) push(top + rise * 0.15f * i);          // short drop off the lip
      int down = 14 + fx.rnd() % 5;                       // long enough to catch a full-speed jump
      for (int i = 1; i <= down; ++i) push(top + rise * 0.45f + (rise * 0.55f + 6) * i / down);
      hcur = top + rise + 6;
      for (int i = 0; i < 6; ++i) push(hcur);
      bag((start + up + 4) * float(SEG), top - 30);
    } else if (r < 0.70f) {                               // canal gap: ramp, water, landing
      for (int i = 0; i < 12; ++i) push(hcur);            // run-up, so a jump before it can't land in the water
      start = genI;
      int up = 5; float rise = fx.frange(24, 30);
      for (int i = 1; i <= up; ++i) push(hcur - rise * i / up);
      int gap = 4 + fx.rnd() % 2;
      push(hcur + 10, true);
      for (int i = 0; i < gap; ++i) push(hcur + 14, true);
      push(hcur + 8);                                     // rideable bank, no wall to hit
      push(hcur);
      for (int i = 0; i < 16; ++i) push(hcur);            // clear landing strip
      bag((start + up + 3) * float(SEG), hcur - rise - 26);
    } else if (r < 0.84f) {                               // whoops
      int n = 6 + fx.rnd() % 6;
      for (int i = 0; i < n; ++i) push(hcur - ((i & 1) ? 4 : 0));
    } else {                                              // long drift down or up, then flat
      float d = fx.frange(-28, 28);
      if (hcur + d > 40 || hcur + d < -40) d = -d;
      int n = 8;
      for (int i = 1; i <= n; ++i) push(hcur + d * i / n);
      hcur += d;
      for (int i = 0; i < 3; ++i) push(hcur);
    }
  }
  void ensure(float wx) { while (genI * SEG < wx + 560) feature(); }
  float ground(float wx) const {
    float f = wx / SEG; int i = int(floorf(f)); float t = f - i;
    float a = h[((i % RING) + RING) % RING], b = h[(((i + 1) % RING) + RING) % RING];
    return a + (b - a) * t;
  }
  bool wet(float wx) const { int i = int(floorf(wx / SEG)); return water[((i % RING) + RING) % RING]; }
  float slope(float wx) const { return (ground(wx + 3) - ground(wx - 3)) / 6; }

  static float wrap(float d) { while (d > 3.14159f) d -= 6.28318f; while (d < -3.14159f) d += 6.28318f; return d; }
  void predict() {
    float lx = x, ly = y, lvy = vy, tl = 0;
    while (tl < 2.2f && (ly < ground(lx) || tl == 0)) { lvy += GRAV / 60; lx += vx / 60; ly += lvy / 60; tl += 1 / 60.f; }
    landX = lx; landY = ground(lx); landT = tl;
  }
  // How far off a landing is: matching the slope or simply being level both count.
  float landError(float wx) const { return fminf(fabsf(wrap(ang - atanf(slope(wx)))), fabsf(wrap(ang))); }
  void takeoff(const Pad &p) {
    air = true; airT = 0; spin = 0; w = 0;
    latchL = p.leftDown || p.tilt < -0.3f; latchR = p.rightDown || p.tilt > 0.3f;
    predict(); aiFlip = landT > 0.95f;
  }
  void camera(float dt) {
    float tz = 1 - 0.25f * clampf(vx / 200, 0, 1), tf = ground(x + 30);
    if (air && airT + landT > 0.35f) {                    // fit the bike and its landing on screen
      tz = fminf(tz, (116 - BIKE_X) / fmaxf(landX - x, 1));
      tz = fminf(tz, 66 / fmaxf(landY - y, 1));
      tz = fminf(clampf(tz, ZMIN, 1), zoom);              // never zoom in mid-jump
      tf = fmaxf(landY, y);
    }
    zoom += (tz - zoom) * fminf(1, dt * (tz < zoom ? 9 : 2));
    focus += (tf - focus) * fminf(1, dt * 5);
    focus = fminf(focus, y + (GROUND_Y - 26) / zoom);     // the bike stays below the HUD
    focus = fmaxf(focus, y - 14 / zoom);                  // and above the bottom edge
  }

  void reset() override {
    fx.clear();
    genI = 0; hcur = 0;
    for (auto &b : bags) b.on = false;
    ensure(0);
    x = 20; y = ground(x); vx = 30; vy = 0; ang = 0; w = 0; air = false; zoom = 1; focus = y; latchL = latchR = false; airT = 0; spin = 0;
    timeLeft = 35; nextCp = CP_EVERY; flips = cps = bestFlip = 0; cash = 0; lastX = x;
  }

  void crash(bool splash) {
#ifdef MIAMI_HOST
    if (!demo) printf("  dirt crash splash=%d x=%.0f vx=%.0f ang=%.2f slope=%.2f air=%.2f\n", splash, x, vx, ang, atanf(slope(x)), airT);
#endif
    if (splash) fx.burst(BIKE_X, Y(y), 30, AQUA, 70, 0.8f, 200, 2);
    else fx.burst(BIKE_X, Y(y) - 4, 24, ORANGE, 70, 0.8f, 200, 2);
    fx.kick(5); fx.doFlash(splash ? AQUA : WHITE, 0.6f);
    finish(true);
  }

  void sim(float dt, const Pad &p) override {
    ensure(x);
    bool gas = p.rightDown || p.tilt > 0.3f, brake = p.leftDown || p.tilt < -0.3f;
    if (!air) {
      float s = slope(x);
      float a = (gas ? GAS : 0) - (brake ? 220 : 0) - 0.7f * vx;
      a -= GRAV * 0.55f * s / sqrtf(1 + s * s);           // hills pull you back
      vx += a * dt;
      if (vx < 0) vx = brake ? 0 : fmaxf(vx, -40);
      float nx = x + vx * dt, ny = ground(nx);
      float gvy = (ny - y) / dt;
      if (gvy > vy + GRAV * dt * 1.5f && vx > 60) {       // ground falls away faster than gravity: launch
        vy = fmaxf(vy, -LAUNCH_MAX);
        takeoff(p);
      } else { vy = gvy; y = ny; }
      x = nx;
      float target = atanf(slope(x));
      ang += (target - ang) * fminf(1, dt * 14);
      if (p.ok) { vy = fmaxf(fminf(vy, 0) * 0.5f - 125, -HOP_MAX); y -= 1; takeoff(p); led(255, 140, 0); }
      if (wet(x) && !air) { crash(true); return; }
      if (gas && (int(clock * 30) & 1)) fx.spawn(BIKE_X - 6, Y(y) - 1, -vx * 0.3f - 20, -fx.frange(10, 40), 0.4f, rgb(170, 110, 70), 200);
    }
    if (air) {
      airT += dt;
      vy += GRAV * dt;
      if (!gas) latchR = false;
      if (!brake) latchL = false;
      predict();
      float target = (gas && !latchR ? SPIN : 0) - (brake && !latchL ? SPIN : 0);
      if (target == 0) {                                  // hands off: level for the landing
        float d = wrap(ang - atanf(slope(landX)));
        if (fabsf(d) > 1.6f && fabsf(w) > 3 && fabsf(spin) > 2) target = w > 0 ? SPIN : -SPIN;   // finish the flip
        else target = clampf(-7 * d, -SPIN, SPIN);
      }
      w += (target - w) * fminf(1, dt * 12);
      ang += w * dt; spin += w * dt;
      x += vx * dt; y += vy * dt;
      vx *= 1 - dt * 0.05f;
      float gy = ground(x);
      if (y >= gy) {
        float s = atanf(slope(x)), d = landError(x);
        y = gy; air = false;
        if (wet(x)) { crash(true); return; }
        if (d > CRASH && airT > 0.3f) { crash(false); return; }
        int f = int(fabsf(spin) / 6.28318f + 0.35f);
        if (f > 0) {
          flips += f; if (f > bestFlip) bestFlip = f;
          long b = 150L * f * f;
          cash += b; timeLeft += 3 * f;
          fx.popup("+TIME", TEAL, 1, 64, 44);
          char t[20];
          if (f == 1) snprintf(t, sizeof t, "%s +$%ld", spin < 0 ? "BACKFLIP" : "FRONTFLIP", b);
          else snprintf(t, sizeof t, "%dx FLIP +$%ld", f, b);
          fx.popup(t, SUN, 1, 64, 30); fx.doFlash(SUN, 0.3f); led(255, 200, 0);
        } else if (airT > 0.7f) { cash += 25; fx.popup("BIG AIR +$25", WHITE, 1, 64, 30); }
        ang = s; w = 0;
        bool rough = d > ROUGH;
        vx *= rough ? 0.55f : 0.95f + 0.05f * cosf(d);
        vy = (gy - ground(x - 3)) / 3 * vx;                             // follow the ground instead of bouncing off it
        fx.burst(BIKE_X, Y(gy), rough ? 16 : 8, rgb(190, 130, 80), 40, 0.4f, 150);
        fx.kick(rough ? 3 : 1);
      }
    }
    // distance pays, checkpoints add time
    if (x > lastX) { cash += long(x / 40) - long(lastX / 40); lastX = x; }
    if (x >= nextCp) {
      nextCp += CP_EVERY; ++cps;
      int bonus = cps < 7 ? 10 - cps : 3;                 // shrinks, so flips are what keep a long run alive
      timeLeft += bonus;
      char t[20]; snprintf(t, sizeof t, "CHECKPOINT +%ds", bonus);
      fx.popup(t, TEAL, 1, 64, 40); fx.doFlash(TEAL, 0.3f); led(0, 255, 200);
      cash += 100;
    }
    for (auto &b : bags) if (b.on) {
      if (fabsf(b.x - x) < 9 && fabsf(b.y - (y - 6)) < 11) { b.on = false; cash += 75; fx.popup("+$75", CASH, 1, BIKE_X, Y(y) - 20); fx.burst(BIKE_X, Y(y) - 8, 10, CASH, 40, 0.5f); led(0, 255, 60); }
      else if (b.x < x - 80) b.on = false;
    }
    camera(dt);
    timeLeft -= demo ? 0 : dt;
    ar = 40; ag = 10; ab = 0;
    if (gas) { ar = 120; ag = 40; }
    if (timeLeft <= 0) { timeLeft = 0; finish(false, "TIME UP", SUN); }
  }

  Pad ai() override {
    Pad p;
    if (!air) {
      p.rightDown = true;
      // hop over water just before the edge if the ramp didn't launch us
      for (int k = 8; k < 26; k += 4) if (wet(x + k) && vx < 120) p.ok = (aiHop <= 0);
      aiHop -= 1 / 60.f;
      if (p.ok) aiHop = 1;
    } else {
      // long jumps: let go of the gas, flip, then let the bike level itself
      p.rightDown = aiFlip && airT > 0.05f && spin < 3.9f;
    }
    return p;
  }

  void bike(Canvas &c, int bx, int by) {
    float k = fmaxf(zoom, 0.7f), ca = cosf(ang) * k, sa = sinf(ang) * k;
    int wr = k > 0.85f ? 3 : 2;
    auto pt = [&](float lx, float ly, int &ox, int &oy) { ox = bx + int(lx * ca - ly * sa); oy = by + int(lx * sa + ly * ca); };
    int rx, ry, fx2, fy2, sx, sy, hx, hy, hdx, hdy, kx, ky;
    pt(-5, -3, rx, ry); pt(5, -3, fx2, fy2);
    pt(-1, -6, sx, sy); pt(4, -8, hx, hy);
    pt(0, -12, hdx, hdy); pt(2, -6, kx, ky);
    for (int ox = -1; ox <= 1; ++ox) {
      c.fillCircle(rx, ry, wr, rgb(20, 10, 30));
      c.fillCircle(fx2, fy2, wr, rgb(20, 10, 30));
    }
    c.pixel(rx, ry, GREY); c.pixel(fx2, fy2, GREY);
    c.line(rx, ry, sx, sy, PINK); c.line(sx, sy, fx2, fy2, PINK); c.line(sx, sy, hx, hy, PINK);
    c.line(sx - 1, sy, sx + 3, sy, HOT);
    int bdx, bdy; pt(-1, -10, bdx, bdy);
    c.line(sx, sy - 1, bdx, bdy, TEAL); c.line(bdx, bdy, hx, hy, TEAL);
    c.line(sx, sy, kx, ky, rgb(40, 40, 80));
    c.fillCircle(hdx, hdy, wr - 1, SUN);
    c.pixel(hdx + 1, hdy, rgb(30, 30, 60));
  }

  // Dotted flight path and a pad on the ground at the touchdown point.
  void landing(Canvas &c, int sx, int sy) {
    if (!air || airT + landT < 0.35f) return;
    float d = landError(landX);
    uint16_t col = wet(landX) || d > CRASH ? RED : d > ROUGH ? ORANGE : WHITE;
    float px = x, py = y, pvy = vy;
    for (int i = 1; i < int(landT * 60); ++i) {
      pvy += GRAV / 60; px += vx / 60; py += pvy / 60;
      if (i % 7 == 0) c.fillRect(X(px) + sx, Y(py) - 3 + sy, 2, 2, col);
    }
    int lx = X(landX) + sx, ly = Y(landY) + sy;
    float s = slope(landX);
    for (int k = -7; k <= 7; ++k) for (int j = 0; j < 3; ++j) c.pixel(lx + k, ly + int(s * k) + j - 1, col);
    int b = ly - 9 - (int(clock * 6) & 1);
    for (int j = -1; j < 7; ++j) c.hline(lx - 6 + j, lx + 6 - j, b - 3 + j, INK);
    for (int j = 0; j < 5; ++j) c.hline(lx - 4 + j, lx + 4 - j, b - 2 + j, col);
  }

  void world(Canvas &c) override {
    float camX = x - BIKE_X;
    int sx = int(fx.sx), sy = int(fx.sy);
    gradient(c, 0, 90, rgb(40, 10, 80), rgb(200, 50, 140), rgb(255, 150, 70));
    c.fillRect(0, 91, 128, 37, rgb(90, 30, 100));          // haze behind the hills
    sunDisc(c, 92, 70, 20, clock);
    // distant skyline
    for (int k = 0; k < 12; ++k) {
      float bx = k * 22 - fmodf(camX * 0.15f, 22);
      uint32_t hh = hash(k + int(camX * 0.15f / 22), 7);
      int bh = 8 + hh % 18, bw = 10 + hh % 8;
      int top = 96 - bh;
      c.fillRect(int(bx), top, bw, 128 - top, rgb(90, 30, 100));
      for (int wy = top + 3; wy < 92; wy += 4) for (int wx = int(bx) + 2; wx < int(bx) + bw - 1; wx += 3) if (hash(wx + int(camX * 0.15f), wy) % 5 == 0) c.pixel(wx, wy, rgb(255, 200, 120));
    }
    // palms, planted in the terrain (drawn first, so the ground covers their roots)
    int p0 = int(floorf((x - (BIKE_X + 20) / zoom) / 72)), p1 = int((x + (148 - BIKE_X) / zoom) / 72);
    for (int k = p0 < 0 ? 0 : p0; k <= p1; ++k) {
      float px = k * 72 + 12 + hash(k, 3) % 48;
      if (wet(px) || wet(px - 8) || wet(px + 8)) continue;
      palm(c, X(px) + sx, Y(ground(px)) + 2 + sy, int((26 + hash(k, 5) % 12) * zoom), rgb(50, 10, 60), sinf(clock + k) * 0.3f);
    }
    // ground
    for (int col = 0; col < 128; ++col) {
      float wx = x + (col - BIKE_X) / zoom;
      int gy = Y(ground(wx)) + sy;
      if (gy > 127) continue;
      if (wet(wx)) {
        int wl = gy - 3 + int(sinf(wx * 0.3f + clock * 4));
        for (int yy = wl < 0 ? 0 : wl; yy < 128; ++yy) c.pixel(col + sx, yy, yy == wl ? rgb(180, 255, 250) : mix(rgb(0, 170, 190), rgb(0, 40, 80), (yy - wl) * 6));
        continue;
      }
      int y0 = gy < 0 ? 0 : gy;
      for (int yy = y0; yy < 128; ++yy) {
        int d = yy - gy;
        uint16_t colr = d < 2 ? GREEN : (d < 4 ? rgb(30, 150, 90) : mix(rgb(190, 100, 50), rgb(70, 20, 40), d * 5));
        if (d > 4 && (hash(int(wx), yy) & 15) == 0) colr = rgb(220, 140, 80);
        c.pixel(col + sx, yy, colr);
      }
    }
    // checkpoint arch
    int cpx = X(nextCp);
    if (cpx > -14 && cpx < 128) {
      int gy = Y(ground(nextCp));
      c.vline(int(cpx), gy - 30, gy, WHITE); c.vline(int(cpx) + 1, gy - 30, gy, WHITE);
      for (int k = 0; k < 4; ++k) c.fillRect(int(cpx) + 2, gy - 30 + k * 3, 10, 3, (k & 1) ? TEAL : PINK);
    }
    for (const auto &b : bags) if (b.on) {
      int bx = X(b.x), by = Y(b.y) + int(sinf(clock * 5 + b.x) * 2);
      c.glow(bx, by, 7, rgb(0, 90, 30));
      c.textOutlined(bx - 2, by - 3, "$", CASH, INK, 1);
    }
    if (!(st == OVER || st == RESULTS)) { landing(c, sx, sy); bike(c, int(BIKE_X) + sx, Y(y) + sy); }
    fx.drawParticles(c, sx, sy);
    fx.drawPopups(c, 0, 0);
    fx.drawFlash(c);
  }

  void hud(Canvas &c) override {
    hudCash(c, 2, 2);
    timer(c, timeLeft);
    char b[12]; snprintf(b, sizeof b, "%dm", int(x / 8));
    c.textOutlined(126 - Canvas::textWidth(b, 1), 2, b, WHITE, INK, 1);
  }

  void summary() override {
    line("DISTANCE %ldm", long(x / 8));
    line("FLIPS %ld", long(flips));
    line("CHECKPOINTS %ld", long(cps));
  }
};

}  // namespace dirt
