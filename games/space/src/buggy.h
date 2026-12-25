// MOON BUGGY: a behind-the-wheel race across low-gravity worlds. The buggy
// drives itself forward: L/R steer, hold OK for boost. Ramps send you flying
// over craters and rivals. Finish in the top three to reach the next circuit.
#pragma once
#include "space.h"

namespace buggy {

using namespace space;

constexpr int LEN = 760, DRAW = 58, RIVALS = 5;     // one lap in segments, view distance
constexpr float HALF = 2.0f, FOCAL = 90, CAMH = 2.1f, CARD = 4;   // road half width, camera, buggy distance
constexpr int HORIZON = 54;
constexpr float VMAX = 46, VBOOST = 64, VOFF = 22;

enum Obj : uint8_t { NONE, CRATER, RAMP, CELL, ROCK };

struct Circuit { const char *name; uint16_t skyTop, skyLow, landA, landB, roadA, roadB, edge, hill, orb; };
const Circuit CIRC[4] = {
  {"TRANQUILITY", rgb(4, 2, 18), rgb(60, 20, 110), rgb(60, 50, 100), rgb(48, 38, 86), rgb(30, 24, 56), rgb(36, 30, 66), CYAN, rgb(36, 22, 76), rgb(90, 170, 255)},
  {"RED CANYON", rgb(20, 2, 16), rgb(190, 60, 50), rgb(130, 44, 40), rgb(108, 34, 36), rgb(50, 16, 30), rgb(58, 20, 34), GOLD, rgb(90, 20, 40), rgb(255, 190, 120)},
  {"ICE RIFT", rgb(2, 6, 30), rgb(30, 120, 170), rgb(60, 130, 170), rgb(44, 108, 150), rgb(14, 34, 70), rgb(18, 42, 82), MAGENTA, rgb(16, 60, 110), rgb(255, 160, 100)},
  {"TITAN DUNES", rgb(20, 10, 8), rgb(190, 130, 40), rgb(130, 100, 40), rgb(112, 84, 34), rgb(44, 32, 26), rgb(52, 38, 30), LIME, rgb(80, 54, 24), rgb(230, 220, 160)},
};

struct Buggy : Base {
  float curve[LEN], hy[LEN]; uint8_t obj[LEN]; float ox[LEN];
  struct Rival { float pos, x, base, want, bump; uint16_t col; bool done; } rv[RIVALS];
  float pos = 0, x = 0, v = 0, z = 0, vz = 0, boost = 0.5f, count = 3, heading = 0, camY = 0, lean = 0, shakeT = 0, airT = 0, endT = 0, bannerT = 0, safeT = 0;
  int circuit = 0, laps = 2, place = 6, lastPlace = 6, cells = 0, wins = 0, finalPlace = 0;
  bool boosting = false, done = false;

  const char *prefKey() const override { return "bugBest"; }
  Buggy() { accent = GOLD; endTitle = "ELIMINATED"; reset(); }
  const Circuit &cir() const { return CIRC[circuit % 4]; }
  static int wrap(int i) { i %= LEN; return i < 0 ? i + LEN : i; }
  float height(float p) const { int i = int(floorf(p)); float f = p - i; return hy[wrap(i)] + (hy[wrap(i + 1)] - hy[wrap(i)]) * f; }
  float total() const { return float(LEN * laps); }

  void build() {
    for (int i = 0; i < LEN; ++i) { curve[i] = 0; obj[i] = NONE; ox[i] = 0; }
    float hard = fminf(1, circuit / 6.f);
    // curves: eased in and out so the road never kinks
    for (int i = 50; i < LEN - 70;) {
      int n = 40 + fx.rnd() % 45; float k = fx.frange(0.010f, 0.020f + 0.014f * hard) * ((fx.rnd() & 1) ? 1 : -1);
      for (int j = 0; j < n && i + j < LEN - 20; ++j) curve[i + j] = k * sinf(3.14159f * j / n);
      i += n + 10 + fx.rnd() % 30;
    }
    float a = fx.frand() * 6, b = fx.frand() * 6;       // whole waves per lap, so the ends meet
    for (int i = 0; i < LEN; ++i) { float t = 6.28318f * i / LEN; hy[i] = 2.6f * sinf(t * 7 + a) + 1.3f * sinf(t * 13 + b); }
    for (int i = 40; i < LEN - 12;) {
      float r = fx.frand();
      if (r < 0.42f) { obj[i] = CRATER; ox[i] = fx.frange(-0.75f, 0.75f); if (hard > 0.4f && fx.frand() < 0.4f) { obj[i + 6] = CRATER; ox[i + 6] = ox[i] > 0 ? ox[i] - 0.9f : ox[i] + 0.9f; } }
      else if (r < 0.62f) { obj[i] = RAMP; ox[i] = fx.frange(-0.5f, 0.5f); for (int k = 14; k <= 24; k += 5) if (i + k < LEN) { obj[i + k] = k == 14 ? CRATER : NONE; ox[i + k] = ox[i]; } i += 14; }
      else if (r < 0.88f) { float cx = fx.frange(-0.7f, 0.7f); for (int k = 0; k < 4 && i + k * 3 < LEN; ++k) { obj[i + k * 3] = CELL; ox[i + k * 3] = cx; } i += 10; }
      else { obj[i] = ROCK; ox[i] = (fx.rnd() & 1) ? 0.85f : -0.85f; }
      i += 20 - int(5 * hard) + fx.rnd() % 12;
    }
  }
  void grid() {
    static const uint16_t cols[RIVALS] = {MAGENTA, LIME, ORANGE, VIOLET, RED};
    for (int i = 0; i < RIVALS; ++i) {
      rv[i] = {6.f + i * 5, (i & 1) ? 0.45f : -0.45f, 38.5f + i * 1.5f + fminf(circuit, 8) * 0.75f, 0, 0, cols[i], false};
      rv[i].want = rv[i].x;
    }
    pos = 0; x = 0; v = 0; z = vz = 0; count = 3.4f; boost = 0.5f; done = false; place = lastPlace = 6; endT = 0; bannerT = 3; airT = 0; shakeT = 0; safeT = 0;
    camY = height(2);
  }
  void reset() override { fx.clear(); circuit = 0; cells = wins = 0; score = 0; finalPlace = 0; build(); grid(); }

  void crossLine() {
    done = true; endT = 0; finalPlace = place;
    static const char *const names[6] = {"1ST PLACE!", "2ND PLACE", "3RD PLACE", "4TH PLACE", "5TH PLACE", "6TH PLACE"};
    static const int pts[6] = {1000, 600, 300, 100, 50, 0};
    score += pts[place - 1]; if (place == 1) ++wins;
    fx.popup(names[place - 1], place <= 3 ? GOLD : RED, 2, 64, 50);
    if (place <= 3) { led(255, 200, 0); fx.doFlash(GOLD, 0.4f); for (int k = 0; k < 5; ++k) fx.burst(20 + k * 22, 40, 10, hue(k * 0.2f), 50, 1.2f, 40); }
  }

  void sim(float dt, const Pad &p) override {
    ar = 30; ag = 10; ab = 50;
    if (bannerT > 0) bannerT -= dt;
    if (count > 0) { int was = int(ceilf(count)); count -= dt; if (count <= 0) { fx.popup("GO!", LIME, 3, 64, 50); led(0, 255, 0); } else if (int(ceilf(count)) != was) led(255, 0, 0); return; }
    int seg = wrap(int(pos + CARD)), prev = seg;
    float hill = height(pos + CARD + 1) - height(pos + CARD);
    boosting = p.okDown && boost > 0 && !done;
    if (boosting) { boost = fmaxf(0, boost - dt * 0.36f); ar = 200; ag = 90; ab = 0; }
    bool off = fabsf(x) > 1.05f && z <= 0;
    float top = done ? 30 : off ? VOFF : boosting ? VBOOST : VMAX;
    top -= hill * 14;
    v += clampf(top - v, -46, boosting ? 46 : 24) * fminf(1, dt * (top < v ? 1.6f : 1.3f));
    float grip = z > 0 ? 0.45f : 1, frac = v / VMAX;
    float s = done ? clampf(-x * 2, -1, 1) : p.steer();
    lean += (s - lean) * fminf(1, dt * 9);
    x += (lean * 1.75f * fminf(1, frac * 1.3f) * grip - curve[seg] * v * 0.62f * (z > 0 ? 0.3f : 1)) * dt;
    x = clampf(x, -1.6f, 1.6f);
    heading += curve[seg] * v * dt * 26;
    pos += v * dt;
    camY += (height(pos + 2) - camY) * fminf(1, dt * 12);
    if (shakeT > 0) shakeT -= dt;
    if (safeT > 0) safeT -= dt;
    if (z > 0 || vz > 0) {
      vz -= 5.2f * dt; z += vz * dt; airT += dt;
      if (z <= 0) {
        z = vz = 0; fx.kick(1.5f);
        fx.burst(64 + x * 8, 106, 12, cir().landA, 40, 0.5f, 60);
        if (airT > 1.1f && !done) { score += 50; fx.popup("AIR TIME +50", CYAN, 1, 64, 40); }
        if (airT > 0.6f) safeT = 0.45f;                    // no blind landings: craters can't hurt right after a jump
        airT = 0;
      }
    }
    // things on the road under the wheels
    int now = wrap(int(pos + CARD));
    for (int i = prev; i != now; ) {
      i = wrap(i + 1);
      if (obj[i] == NONE) continue;
      float d = fabsf(ox[i] - x);
      if (obj[i] == CELL) {
        if (d < 0.36f && z < 1.6f) { obj[i] = NONE; ++cells; boost = fminf(1, boost + 0.13f); score += 10; led(0, 255, 200); fx.burst(64 + x * 8, 96, 8, CYAN, 40, 0.4f); }
      } else if (z > 0.12f || done) continue;
      else if (obj[i] == RAMP && d < 0.42f) { vz = 3.1f + 0.8f * frac; z = 0.01f; airT = 0; led(255, 140, 0); fx.popup("LIFTOFF", ORANGE, 1, 64, 44); }
      else if (obj[i] == CRATER && d < 0.40f && safeT <= 0) { v *= 0.55f; vz = 1.0f; z = 0.01f; airT = 0; fx.kick(4); shakeT = 0.4f; led(255, 0, 0); fx.popup("CRATER!", RED, 1, 64, 44); }
      else if (obj[i] == ROCK && d < 0.30f && safeT <= 0) { v *= 0.35f; fx.kick(5); led(255, 0, 0); x += x < ox[i] ? -0.25f : 0.25f; fx.popup("ROCK!", RED, 1, 64, 44); fx.burst(64, 100, 14, GREY, 60, 0.5f, 60); }
    }
    // rivals: steer round craters, keep within reach but beatable
    float me = pos + CARD;
    place = 1;
    for (auto &r : rv) {
      float gap = r.pos - me;
      float want = r.base + clampf(-gap * 0.05f, -4.0f, 3.0f);
      if (done || r.done) want = r.base * 0.8f;
      int rs = wrap(int(r.pos));
      for (int k = 2; k < 12; ++k) { int i = wrap(rs + k); if ((obj[i] == CRATER || obj[i] == ROCK) && fabsf(ox[i] - r.x) < 0.45f) r.want = ox[i] > 0 ? ox[i] - 0.65f : ox[i] + 0.65f; }
      if (int(fx.rnd() % 240) == 0) r.want = fx.frange(-0.7f, 0.7f);
      r.x += clampf(clampf(r.want, -0.85f, 0.85f) - r.x, -0.9f * dt, 0.9f * dt);
      if (r.bump > 0) { r.bump -= dt; want *= 0.7f; }
      r.pos += want * dt;
      if (!done && z < 0.7f && fabsf(r.pos - me) < 1.6f && fabsf(r.x - x) < 0.34f) {
        if (r.pos > me) { v = fminf(v, want * 0.86f); r.pos = me + 1.7f; r.bump = 0.1f; } else { r.pos = me - 1.7f; r.bump = 0.5f; v += 2; }
        x += x < r.x ? -0.12f : 0.12f; fx.kick(2); led(255, 120, 0);
      }
      if (r.pos > me) ++place;
    }
    if (place < lastPlace && !done && pos > 20) { score += 25; char t[16]; snprintf(t, sizeof t, "OVERTAKE +25"); fx.popup(t, LIME, 1, 64, 32); }
    lastPlace = place;
    if (z <= 0 && v > 12 && (int(clock * 50) & 1)) { float q = off ? 2 : 1; fx.spawn(58 + x * 6, 110, fx.frange(-20, 0), -fx.frange(10, 26) * q, 0.35f, cir().landA, 60); fx.spawn(70 + x * 6, 110, fx.frange(0, 20), -fx.frange(10, 26) * q, 0.35f, cir().landA, 60); }
    if (boosting) for (int k = -1; k <= 1; k += 2) fx.spawn(64 + x * 8 + k * 4, 104, fx.frange(-8, 8), 40, 0.25f, ORANGE, 0, 2);
    if (!done && me >= total()) crossLine();
    if (done) {
      endT += dt;
      if (endT > 2.6f) {
        if (finalPlace > 3) { finish(true, "TOO SLOW"); return; }
        ++circuit; build(); grid();
      }
    }
  }

  Pad ai() override {
    Pad p;
    float best = 1e9f, tx = 0;
    for (int k = -3; k <= 3; ++k) {
      float lx = k * 0.27f, cost = fabsf(lx - x) * 1.2f + fabsf(lx) * 0.3f;
      for (int j = 2; j < 24; ++j) {
        int i = wrap(int(pos + CARD) + j); float d = fabsf(ox[i] - lx);
        if ((obj[i] == CRATER || obj[i] == ROCK) && d < 0.5f) cost += 6;
        if (obj[i] == RAMP && d < 0.3f) cost -= 1.5f;
        if (obj[i] == CELL && d < 0.3f) cost -= 0.8f;
      }
      for (auto &r : rv) { float g = r.pos - pos - CARD; if (g > 0 && g < 9 && fabsf(r.x - lx) < 0.42f) cost += 4; }
      if (cost < best) { best = cost; tx = lx; }
    }
    float e = tx + curve[wrap(int(pos + CARD + 3))] * v * 0.3f - x;
    p.leftDown = e < -0.06f; p.rightDown = e > 0.06f;
    p.okDown = boost > (boosting ? 0.02f : 0.35f);
    return p;
  }

  // ---- drawing ----
  void car(Canvas &c, float cx, float by, float s, uint16_t col, float ln) {     // s: half width in pixels
    if (s < 1) return;
    auto R = [&](float ax, float ay, float w, float h, uint16_t q) { int x0 = int(cx + ax * s), y0 = int(by + ay * s); int iw = int(w * s + 0.5f), ih = int(h * s + 0.5f); c.fillRect(x0, y0, iw < 1 ? 1 : iw, ih < 1 ? 1 : ih, q); };
    float t = ln * 0.08f;
    R(-1.0f, -0.62f + t, 0.42f, 0.62f, rgb(16, 12, 28)); R(0.58f, -0.62f - t, 0.42f, 0.62f, rgb(16, 12, 28));      // tyres
    if (s > 5) { R(-0.94f, -0.40f + t, 0.30f, 0.12f, GREY); R(0.64f, -0.40f - t, 0.30f, 0.12f, GREY); }
    R(-0.62f, -0.72f, 1.24f, 0.36f, dim(col, 150)); R(-0.62f, -0.78f, 1.24f, 0.13f, col);                          // chassis
    if (s > 3) {
      R(-0.58f, -0.62f, 0.2f, 0.12f, RED); R(0.38f, -0.62f, 0.2f, 0.12f, RED);
      R(-0.46f, -1.32f, 0.09f, 0.56f, col); R(0.38f, -1.32f, 0.09f, 0.56f, col); R(-0.46f, -1.40f, 0.93f, 0.1f, col);   // roll cage
    }
    R(-0.2f + ln * 0.05f, -1.22f, 0.4f, 0.42f, WHITE);                                                            // helmet
    if (s > 6) { R(-0.16f + ln * 0.05f, -0.86f, 0.32f, 0.14f, rgb(120, 120, 160)); int dx = int(cx + s * 0.75f), dy = int(by - s * 1.45f); c.line(int(cx + s * 0.55f), int(by - s * 0.75f), dx, dy, GREY); c.fillCircle(dx, dy, int(s * 0.14f), GOLD); }
  }
  void sprite(Canvas &c, int kind, float sx, float sy, float k) {                // k: pixels per world unit
    int X = int(sx), Y = int(sy);
    if (kind == CRATER) {
      int w = int(k * 0.72f), h = int(k * 0.17f) + 1;
      if (w > 60) w = 60;
      for (int d = -h; d <= h; ++d) { int q = int(w * sqrtf(fmaxf(0, 1 - float(d * d) / (h * h + 0.1f)))); c.hline(X - q, X + q, Y + d, rgb(6, 2, 14)); if (q) { c.pixel(X - q, Y + d, RED); c.pixel(X + q, Y + d, RED); } }
      c.hline(X - w / 3, X + w / 3, Y + h, ORANGE); c.hline(X - w / 3, X + w / 3, Y - h, RED);
    } else if (kind == RAMP) {
      int w = int(k * 0.72f), h = int(k * 0.42f) + 1;
      for (int d = 0; d < h; ++d) c.hline(X - w, X + w, Y - d, ((d * 5 / h + int(clock * 8)) & 1) ? ORANGE : rgb(120, 40, 0));
      c.hline(X - w, X + w, Y - h, WHITE);
    } else if (kind == CELL) {
      int r = int(k * 0.2f) + 1, by = Y - int(k * 0.42f) - int(sinf(clock * 5 + sx) * k * 0.06f);
      c.glow(X, by, r * 2 + 2, rgb(0, 90, 100)); c.fillTri(X - r, by, X + r, by, X, by - r * 1.5f, CYAN); c.fillTri(X - r, by, X + r, by, X, by + r * 1.5f, dim(CYAN, 170)); c.pixel(X, by - r / 2, WHITE);
    } else if (kind == ROCK) {
      int r = int(k * 0.42f) + 1;
      c.fillTri(X - r, Y, X + r, Y, X - r / 4, Y - r * 1.5f, GREY); c.fillTri(X, Y, X + r, Y, X - r / 4, Y - r * 1.5f, rgb(80, 76, 110)); c.line(X - r, Y, X - r / 4, Y - int(r * 1.5f), WHITE);
    }
  }
  void world(Canvas &c) override {
    const Circuit &q = cir();
    int hz = HORIZON;
    gradient(c, 0, 80, q.skyTop, q.skyLow);
    stars(c, heading * 0.5f, 0, clock, 40);
    planet(c, 30 + (int(-heading * 0.12f) & 255) - 60, 24, 12, q.orb, dim(q.orb, 40), 2);
    float seen = hz + 10 + camY;
    for (int col = 0; col < 128; ++col) {
      float w = col + heading * 0.7f;
      int hh = int(9 + 5 * sinf(w * 0.05f) + 4 * sinf(w * 0.13f + 1) + 2 * sinf(w * 0.31f));
      c.vline(col, hz - hh, hz + 14, q.hill); c.pixel(col, hz - hh, mix(q.hill, q.edge, 110));
    }
    (void)seen;
    c.fillRect(0, hz + 14, 128, 114 - hz, q.landB);
    // project the road near to far, clipping each strip against what's in front
    struct P { float x, y, k; int clip; } pr[DRAW + 1];
    int base = int(floorf(pos)); float f = pos - base, cx = 0, dx = 0, cy = camY + CAMH;
    float camX = x * HALF * 0.85f; int maxY = 128;
    for (int n = 0; n <= DRAW; ++n) {
      float d = n - f + 0.0001f; if (d < 1.1f) d = 1.1f;
      int i = wrap(base + n);
      float k = FOCAL / d;
      pr[n] = {64 + (cx - camX) * k, hz + (cy - hy[i]) * k, k, maxY};
      dx += curve[i] * (n == 0 ? 1 - f : 1); cx += dx;
      if (n == 0) continue;
      const P &a = pr[n - 1], &b = pr[n];
      int y1 = int(a.y), y2 = int(ceilf(b.y));
      if (y1 > maxY - 1) y1 = maxY - 1;
      if (y2 < 0) y2 = 0;
      int si = base + n; bool alt = (si / 4) & 1;
      int fog = n > 34 ? (n - 34) * 8 : 0;
      uint16_t land = mix(alt ? q.landA : q.landB, q.hill, fog), road = mix(alt ? q.roadA : q.roadB, q.hill, fog), edge = mix(alt ? q.edge : WHITE, q.hill, fog);
      bool line = wrap(si) < 3;
      for (int yy = y1; yy >= y2; --yy) {
        float t = a.y - b.y > 0.01f ? clampf((a.y - yy) / (a.y - b.y), 0, 1) : 0;
        float mx = a.x + (b.x - a.x) * t, hw = (a.k + (b.k - a.k) * t) * HALF, ew = hw * 0.07f + 0.6f;
        c.hline(0, 127, yy, land);
        if (mx + hw + ew < 0 || mx - hw - ew > 127) continue;
        c.hline(int(mx - hw - ew), int(mx + hw + ew), yy, edge);
        c.hline(int(mx - hw), int(mx + hw), yy, line ? (((int(hw) + yy) >> 2) & 1 ? WHITE : INK) : road);
        if (alt && !line) { int lw = int(hw * 0.02f); for (int s = -1; s <= 1; s += 2) { int lx = int(mx + s * hw * 0.33f); c.hline(lx - lw, lx + lw, yy, mix(road, q.edge, 120)); } }
      }
      if (y2 < maxY) maxY = y2;
    }
    // sprites and rivals far to near
    for (int n = DRAW - 1; n >= 1; --n) {
      const P &a = pr[n];
      int i = wrap(base + n);
      if (n * 1.f - f < 1.3f) continue;
      c.clip(0, 0, 127, pr[n].clip < 127 ? pr[n].clip : 127);
      if (obj[i] != NONE) sprite(c, obj[i], a.x + ox[i] * HALF * a.k, a.y, a.k);
      for (const auto &r : rv) if (int(floorf(r.pos)) == base + n) {
        float t = r.pos - floorf(r.pos); const P &b = pr[n + 1];
        float k = a.k + (b.k - a.k) * t;
        car(c, a.x + (b.x - a.x) * t + r.x * HALF * k, a.y + (b.y - a.y) * t, k * 0.42f, r.col, 0);
      }
      c.noClip();
      if (n == int(CARD) && !(st == OVER || st == RESULTS)) player(c);
    }
    c.noClip();
    if (boosting) for (int k = 0; k < 10; ++k) { uint32_t hh = hash(k, int(clock * 24)); float an = (hh & 255) * 0.0245f; int r0 = 46 + (hh >> 8) % 14; c.line(64 + int(cosf(an) * r0), 60 + int(sinf(an) * r0), 64 + int(cosf(an) * (r0 + 14)), 60 + int(sinf(an) * (r0 + 14)), rgb(120, 200, 255), true); }
    fx.drawParticles(c, 0, 0); if (!demo) fx.drawPopups(c, 0, 0); fx.drawFlash(c);
  }
  void player(Canvas &c) {
    float k = FOCAL / CARD, gy = HORIZON + (camY + CAMH - height(pos + CARD)) * k;
    gy = clampf(gy, 88, 118);
    float px = 64 + x * HALF * 0.15f * k + fx.sx, py = gy - z * k * 0.62f + fx.sy;
    if (z > 0.05f) for (int d = -1; d <= 1; ++d) c.hlineMix(int(px) - 9 + abs(d) * 3, int(px) + 9 - abs(d) * 3, int(gy) + d, BLACK, 150);
    if (boosting) { int l = 5 + (int(clock * 30) & 3); c.fillTri(px - 6, py - 4, px - 2, py - 4, px - 4, py + l, ORANGE); c.fillTri(px + 2, py - 4, px + 6, py - 4, px + 4, py + l, ORANGE); }
    car(c, px, py + (z <= 0 && v > 10 ? int(clock * 22) & 1 : 0), 11, CYAN, lean);
  }
  void hud(Canvas &c) override {
    static const char *const suf[6] = {"ST", "ND", "RD", "TH", "TH", "TH"};
    char b[24];
    snprintf(b, sizeof b, "%d", place);
    c.textOutlined(3, 2, b, place <= 3 ? GOLD : WHITE, INK, 2); c.textOutlined(15, 2, suf[place - 1], place <= 3 ? GOLD : WHITE, INK, 1);
    commas(b, sizeof b, score); c.textCenteredOutlined(66, 2, b, CYAN, INK, 1);
    int lap = int((pos + CARD) / LEN) + 1; if (lap > laps) lap = laps;
    snprintf(b, sizeof b, "L%d/%d", lap, laps); c.textOutlined(97, 2, b, WHITE, INK, 1);
    c.fillRect(24, 13, 80, 1, GREY);                         // race progress, every buggy as a dot
    for (const auto &r : rv) c.fillRect(23 + int(80 * clampf(r.pos / total(), 0, 1)), 12, 2, 3, r.col);
    c.fillRect(23 + int(80 * clampf((pos + CARD) / total(), 0, 1)), 11, 3, 5, WHITE);
    bar(c, 3, 122, 34, boost, boosting ? WHITE : ORANGE);
    snprintf(b, sizeof b, "%dKM/H", int(v * 3)); c.textOutlined(126 - Canvas::textWidth(b, 1), 118, b, WHITE, INK, 1);
    if (count > 0) { snprintf(b, sizeof b, "%d", int(ceilf(count)) > 3 ? 3 : int(ceilf(count))); c.textCenteredOutlined(64, 58, b, RED, INK, 3); c.textCenteredOutlined(64, 28, cir().name, cir().edge, INK, 1); c.textCenteredOutlined(64, 40, "TOP 3 ADVANCE", WHITE, INK, 1); }
    else for (int j = 14; j < 34 && !done; ++j) {            // bend warning
      float k = curve[wrap(int(pos) + j)];
      if (fabsf(k) > 0.019f) { c.textOutlined(k > 0 ? 112 : 6, 34, k > 0 ? ">>" : "<<", int(clock * 6) & 1 ? GOLD : ORANGE, INK, 1); break; }
    }
  }
  void summary() override { line("CIRCUIT %ld", circuit + 1); line("WINS %ld", wins); line("ENERGY CELLS %ld", cells); }
};

}  // namespace buggy
