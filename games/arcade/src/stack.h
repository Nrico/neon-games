// NEON STACK: drop sliding slabs onto a tower; overhang gets sliced off.
// Perfect drops chain, and three in a row grow the slab back.
#pragma once
#include "arcade.h"

namespace stack {

using namespace arcade;

constexpr int SLAB_H = 7, MAXL = 220, GROUND = 120;
constexpr float START_W = 60, MAX_W = 64;

struct Layer { float x, w; uint16_t c; };
struct Chip { float x, y, w, vx, vy, rot, vr; uint16_t c; bool on; };

struct Stack : Game {
  Fx fx;
  State st = TITLE; float stT = 0, clock = 0;
  Layer L[MAXL]; int n = 0;                 // layers placed, L[0] is the base
  float mx = 0, mw = START_W, dir = 1, speed = 50;
  float camY = 0, zoom = 1, landT = 0, ringT = 0;
  int perfect = 0, score = 0, bestRun = 0;
  float hueBase = 0;
  Chip chips[8];
  float aiErr = 2;

  const char *prefKey() const override { return "stkBest"; }
  bool atTitle() const override { return st == TITLE; }

  Stack() { reset(); }

  uint16_t colorFor(int i) const { return hue(hueBase + i * 0.025f); }
  float topY() const { return float(n) * SLAB_H; }   // world y of the moving slab's bottom

  void reset() {
    fx.clear();
    hueBase = fx.frand();
    n = 1; L[0] = {34, START_W, colorFor(0)};
    mw = START_W; dir = 1; mx = -mw; speed = 52;
    camY = 0; zoom = 1; landT = ringT = 0;
    perfect = 0; score = 0; bestRun = 0; newBest = false;
    for (auto &c : chips) c.on = false;
  }
  void start() override { reset(); st = PLAY; stT = 0; fx.popup("TAP TO DROP", WHITE, 1, 64, 20); }

  void addChip(float x, float y, float w, uint16_t c, float side) {
    for (auto &ch : chips) if (!ch.on) {
      ch = {x, y, w, side * fx.frange(15, 35), fx.frange(-20, 10), 0, side * fx.frange(2, 5), c, true};
      return;
    }
  }

  void drop() {
    Layer &top = L[n - 1];
    float l = fmaxf(mx, top.x), r = fminf(mx + mw, top.x + top.w);
    float y = topY();
    uint16_t c = colorFor(n);
    if (r - l <= 0.5f) {                          // missed the tower completely
      addChip(mx, y, mw, c, dir);
      if (st == PLAY) submit(uint32_t(score));
      st = OVER; stT = 0;
      fx.kick(5); fx.doFlash(rgb(255, 40, 80), 0.6f); led(255, 0, 40);
      return;
    }
    landT = 1;
    if (fabsf(mx - top.x) < 2.2f) {               // perfect: snap and maybe grow
      mx = top.x; perfect++;
      score += 2;
      ringT = 1;
      if (perfect >= 3 && mw < MAX_W) { float g = fminf(4, MAX_W - mw); mx -= g / 2; mw += g; fx.popup("GROW!", rgb(60, 255, 170), 1, 64, 24); }
      char b[18]; snprintf(b, sizeof b, perfect > 1 ? "PERFECT x%d" : "PERFECT", perfect);
      fx.popup(b, WHITE, 1, 64, 36);
      fx.doFlash(WHITE, 0.25f); led(255, 255, 255);
      if (perfect > bestRun) bestRun = perfect;
    } else {                                      // slice the overhang
      if (mx < l) addChip(mx, y, l - mx, c, -1);
      if (mx + mw > r) addChip(r, y, mx + mw - r, c, 1);
      mx = l; mw = r - l; perfect = 0; score += 1;
      fx.kick(1.5f); led(80, 80, 160);
    }
    L[n] = {mx, mw, c};
    if (n < MAXL - 1) n++;
    else { for (int i = 0; i < MAXL - 40; ++i) L[i] = L[i + 40]; n -= 40; camY -= 40 * SLAB_H; }   // very tall towers scroll their base away
    // dust from the contact edge
    float sy = GROUND - (y - camY);
    for (int i = 0; i < 8; ++i) fx.spawn(mx + fx.frand() * mw, sy, fx.frange(-20, 20), fx.frange(-25, -5), 0.4f, colorFor(n - 1), 50);
    // next slab enters from alternating sides and moves a little faster
    dir = -dir;
    mx = dir > 0 ? -mw : 128;
    speed = fminf(150, speed + 2.6f);
  }

  void update(float dt, const Pad &p) override {
    clock += dt; stT += dt;
    fx.update(dt);
    landT = landT > 0 ? landT - dt * 4 : 0;
    ringT = ringT > 0 ? ringT - dt * 2.5f : 0;
    for (auto &ch : chips) if (ch.on) { ch.vy += 220 * dt; ch.x += ch.vx * dt; ch.y -= ch.vy * dt; ch.rot += ch.vr * dt; if (ch.y < camY - 200) ch.on = false; }

    if (st == PAUSED) { if (p.ok && stT > 0.2f) { st = PLAY; stT = 0; } if (p.quit) { st = TITLE; reset(); } return; }
    if (st == RESULTS) {
      if (stT > 0.7f && p.ok) start();
      else if (stT > 0.7f && p.menuTap) { st = TITLE; reset(); }
      return;
    }
    if (st == OVER) {
      // pull the camera back until the whole tower fits on screen
      float h = topY() + SLAB_H;
      float target = fminf(1, 100.0f / h);
      zoom += (target - zoom) * fminf(1, dt * 3);
      camY += (0 - camY) * fminf(1, dt * 3);
      if (stT > 1.8f) { st = RESULTS; stT = 0; }
      return;
    }
    if (st == PLAY && p.quit) { st = PAUSED; stT = 0; return; }

    mx += dir * speed * dt;
    if (mx < -mw * 0.6f) { mx = -mw * 0.6f; dir = 1; }
    if (mx + mw > 128 + mw * 0.6f) { mx = 128 + mw * 0.6f - mw; dir = -1; }

    bool press = p.ok || p.left || p.right || p.flick;
    if (st == TITLE) {
      // attract: drop when roughly lined up, with a little human error
      if (fabsf(mx - L[n - 1].x) < aiErr) { drop(); aiErr = fx.frange(0.5f, 5.5f); }
      if (st == OVER || n > 40) { reset(); st = TITLE; }
    } else if (press) drop();

    float target = fmaxf(0, topY() - 66);
    camY += (target - camY) * fminf(1, dt * 6);
    uint16_t c = colorFor(n);
    ar = float(c >> 11) * 2; ag = float((c >> 5) & 63); ab = float(c & 31) * 2;
  }

  // world -> screen with the results zoom applied around the screen centre
  float sx(float x) const { return 64 + (x - 64) * zoom; }
  float sy(float y) const { return GROUND - (y - camY) * zoom; }

  void slab(Canvas &c, float x, float y, float w, uint16_t col, bool fresh) {
    int x0 = int(sx(x) + fx.sx), x1 = int(sx(x + w) + fx.sx) - 1;
    int yb = int(sy(y) + fx.sy), yt = int(sy(y + SLAB_H) + fx.sy);
    if (yb < -2 || yt > 130 || x1 < x0) return;
    int h = yb - yt; if (h < 1) h = 1;
    c.fillRect(x0, yt, x1 - x0 + 1, h, dim(col, 170));                    // front
    if (h > 2) c.fillRect(x0, yt, x1 - x0 + 1, 2, mix(col, WHITE, 70));   // top face
    else c.hline(x0, x1, yt, col);
    c.vline(x0, yt, yb - 1, dim(col, 110));
    c.vline(x1, yt, yb - 1, dim(col, 110));
    if (fresh) c.fillRectMix(x0, yt, x1 - x0 + 1, h, WHITE, int(landT * 200));
  }

  void draw(Canvas &c) override {
    // sky drifts through the tower's hues as it climbs
    float alt = topY() / 600.0f;
    uint16_t top = dim(hue(hueBase + 0.6f + alt * 0.3f), 40), bot = dim(hue(hueBase + 0.75f + alt * 0.3f), 90);
    for (int y = 0; y < 128; ++y) c.hline(0, 127, y, mix(top, bot, y * 2));
    for (int i = 0; i < 40; ++i) {    // stars, parallax with height
      uint32_t h = (i * 2654435761u) ^ 0x9e37;
      int x = h % 128, y = int((h >> 8) % 400 + camY * 0.25f * zoom) % 400 - 140;
      if (y >= 0 && y < 128) c.pixelAdd(x, y, dim(WHITE, 60 + int(60 * sinf(clock * 2 + i))));
    }
    // ground city silhouette while near the bottom
    int gy = int(sy(0));
    if (gy < 140) {
      for (int x = 0; x < 128; x += 6) { int bh = 6 + (x * 7 % 13); c.fillRect(x, gy - bh, 5, bh + 20, rgb(14, 4, 30)); }
      c.fillRect(0, gy, 128, 128 - gy, rgb(10, 3, 22));
      c.hline(0, 127, gy, rgb(255, 43, 214));
    }
    int first = 0;
    if (zoom > 0.99f) { first = int((camY - 20) / SLAB_H); if (first < 0) first = 0; }
    for (int i = first; i < n; ++i) slab(c, L[i].x, i * SLAB_H, L[i].w, L[i].c, i == n - 1 && landT > 0);
    // glow on the top edge of the tower
    if (n > 0) {
      int x0 = int(sx(L[n - 1].x)), x1 = int(sx(L[n - 1].x + L[n - 1].w));
      c.hlineAdd(x0, x1, int(sy(topY())) - 1, dim(L[n - 1].c, 90));
    }
    // perfect ring
    if (ringT > 0) {
      int grow = int((1 - ringT) * 10);
      int x0 = int(sx(L[n - 1].x)) - grow, x1 = int(sx(L[n - 1].x + L[n - 1].w)) + grow;
      int yb = int(sy((n - 1) * SLAB_H)) + grow / 2, yt = int(sy(n * SLAB_H)) - grow / 2;
      uint16_t rc = dim(WHITE, int(ringT * 220));
      c.hlineAdd(x0, x1, yt, rc); c.hlineAdd(x0, x1, yb, rc);
      for (int y = yt; y <= yb; ++y) { c.pixelAdd(x0, y, rc); c.pixelAdd(x1, y, rc); }
    }
    // moving slab
    if (st == PLAY || st == TITLE) {
      slab(c, mx, topY(), mw, colorFor(n), false);
      // guide line: where the tower edge is
      int gx0 = int(sx(L[n - 1].x)), gx1 = int(sx(L[n - 1].x + L[n - 1].w));
      for (int y = int(sy(topY() + SLAB_H)) - 6; y < int(sy(topY() + SLAB_H)) - 1; y += 2) { c.pixelAdd(gx0, y, rgb(60, 60, 80)); c.pixelAdd(gx1 - 1, y, rgb(60, 60, 80)); }
    }
    // falling chips
    for (const auto &ch : chips) {
      if (!ch.on) continue;
      float cx = sx(ch.x + ch.w / 2), cy = sy(ch.y + SLAB_H / 2.0f);
      float hw = ch.w * zoom / 2, hh = SLAB_H * zoom / 2, ca = cosf(ch.rot), sa = sinf(ch.rot);
      float px[4] = {-hw, hw, hw, -hw}, py[4] = {-hh, -hh, hh, hh}, qx[4], qy[4];
      for (int k = 0; k < 4; ++k) { qx[k] = cx + px[k] * ca - py[k] * sa; qy[k] = cy + px[k] * sa + py[k] * ca; }
      c.fillTri(qx[0], qy[0], qx[1], qy[1], qx[2], qy[2], dim(ch.c, 190));
      c.fillTri(qx[0], qy[0], qx[2], qy[2], qx[3], qy[3], dim(ch.c, 190));
    }
    fx.drawParticles(c, fx.sx, fx.sy);
    fx.drawFlash(c);
    char buf[24];
    if (st == PLAY || st == PAUSED || st == OVER) {
      snprintf(buf, sizeof buf, "%d", score);
      c.textCenteredOutlined(64, 4, buf, WHITE, INK, 3);
      fx.drawPopups(c, 0, 0);
    }
    if (st == PAUSED) pauseScreen(c, colorFor(n));
    if (st == RESULTS) {
      char s[12], l1[24], l2[24];
      snprintf(s, sizeof s, "%d", score);
      snprintf(l1, sizeof l1, "LAYERS %d", n - 1);
      snprintf(l2, sizeof l2, "PERFECT RUN %d", bestRun);
      const char *lines[2] = {l1, l2};
      resultsScreen(c, "TOPPLED", colorFor(n), s, best, newBest, nullptr, lines, 2, clock, stT);
    }
  }
};

}  // namespace stack
