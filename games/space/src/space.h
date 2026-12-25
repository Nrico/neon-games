// NEON SPACE shared layer: palette, stars, planets, and a game base class that
// handles demo mode, pause, the ending and the results card so each game only
// writes its own gameplay.
#pragma once
#include "arcade.h"

namespace space {

using namespace arcade;

constexpr uint16_t CYAN = rgb(0, 240, 255), MAGENTA = rgb(255, 50, 210), LIME = rgb(120, 255, 90), GOLD = rgb(255, 214, 64);
constexpr uint16_t RED = rgb(255, 50, 60), ORANGE = rgb(255, 140, 40), VIOLET = rgb(150, 80, 255), BLUE = rgb(60, 120, 255);
constexpr uint16_t GREY = rgb(150, 150, 175), BLACK = rgb(0, 0, 0), SUN = GOLD, GREEN = LIME, HOT = rgb(255, 40, 120);

inline uint32_t hash(int32_t x, int32_t y) {
  uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}

// "12,345"
inline void commas(char *out, int n, long v) {
  if (v < 0) v = 0;
  if (v < 1000) snprintf(out, n, "%ld", v);
  else if (v < 1000000) snprintf(out, n, "%ld,%03ld", v / 1000, v % 1000);
  else snprintf(out, n, "%ld,%03ld,%03ld", v / 1000000, v / 1000 % 1000, v % 1000);
}

// Vertical gradient over the rows y0..y1.
inline void gradient(Canvas &c, int y0, int y1, uint16_t top, uint16_t bot) {
  int span = y1 > y0 ? y1 - y0 : 1;
  for (int y = y0; y <= y1; ++y) c.hline(0, 127, y, mix(top, bot, (y - y0) * 256 / span));
}

// Three parallax layers of stars that wrap around the screen.
inline void stars(Canvas &c, float ox, float oy, float clock, int n = 54) {
  for (int i = 0; i < n; ++i) {
    uint32_t h = hash(i, 911);
    int layer = i % 3;
    float par = layer == 0 ? 0.15f : layer == 1 ? 0.35f : 0.7f;
    int x = int((h & 1023) - ox * par) & 127, y = int(((h >> 10) & 1023) - oy * par) & 127;
    int tw = 150 + int(80 * sinf(clock * (1 + (h >> 28) * 0.2f) + i));
    uint16_t col = layer == 2 ? WHITE : (h >> 24) & 1 ? rgb(130, 170, 255) : rgb(255, 170, 230);
    c.pixelAdd(x, y, dim(col, layer == 0 ? tw / 3 : layer == 1 ? tw / 2 : tw));
  }
}

// Shaded planet with bands, lit from the upper left.
inline void planet(Canvas &c, int cx, int cy, int r, uint16_t lit, uint16_t dark, float spin = 0) {
  for (int dy = -r; dy <= r; ++dy) {
    int w = int(sqrtf(float(r * r - dy * dy)));
    int band = int(26 * sinf(dy * 0.55f + spin) + 14 * sinf(dy * 1.3f));
    for (int dx = -w; dx <= w; ++dx) {
      int l = 150 - (dx + dy) * 150 / r + band;
      c.pixel(cx + dx, cy + dy, mix(dark, lit, l < 0 ? 0 : l > 256 ? 256 : l));
    }
  }
}

// Desaturate toward a cold grey with a red cast, t in 0..256.
inline void lostGrade(Canvas &c, int t) {
  for (int i = 0; i < 128 * 128; ++i) {
    uint16_t p = c.px[i];
    int r = p >> 11, g = (p >> 5) & 63, b = p & 31;
    int lum = (r * 2 * 77 + g * 150 + b * 2 * 29) >> 8;  // 0..63
    lum = lum * 3 / 4;
    uint16_t grey = uint16_t(((lum >> 1) << 11) | ((lum * 7 / 8) << 5) | ((lum * 7 / 8) >> 1));
    c.px[i] = mix(p, grey, t);
  }
}

// Base for every NEON SPACE game.
struct Base : Game {
  Fx fx;
  State st = TITLE;
  float stT = 0, clock = 0;
  long score = 0;
  bool demo = true, lost = false;
  const char *endTitle = "SHIP LOST";
  uint16_t endColor = RED, accent = CYAN;
  char lines[3][22] = {};
  int nLines = 0;

  bool atTitle() const override { return st == TITLE; }
  virtual void reset() = 0;                       // fresh world, demo or real
  virtual void sim(float dt, const Pad &p) = 0;   // one gameplay step
  virtual Pad ai() = 0;                           // attract-mode pilot
  virtual void idle(float dt) {}                  // world animation after the run ends
  virtual void world(Canvas &c) = 0;
  virtual void hud(Canvas &c) = 0;
  virtual void summary() { nLines = 0; }          // fill lines[] for the results card

  void start() override { demo = false; reset(); st = PLAY; stT = 0; newBest = false; }
  void line(const char *fmt, long v) { if (nLines < 3) snprintf(lines[nLines++], 22, fmt, v); }

  // End the run. In the attract demo this just restarts the demo.
  void finish(bool isLost, const char *title = nullptr, uint16_t col = SUN) {
    if (demo) { reset(); return; }
    lost = isLost;
    endTitle = title ? title : "SHIP LOST";
    endColor = isLost ? RED : col;
    submit(uint32_t(score > 0 ? score : 0));
    nLines = 0; summary();
    st = OVER; stT = 0;
    led(isLost ? 255 : 255, isLost ? 0 : 180, isLost ? 20 : 0);
  }

  void update(float dt, const Pad &p) override {
    clock += dt; stT += dt;
    fx.update(dt);
    switch (st) {
      case TITLE: demo = true; sim(dt, ai()); break;
      case PLAY:
        if (p.quit) { st = PAUSED; stT = 0; }
        else sim(dt, p);
        break;
      case PAUSED:
        ar = 0; ag = 0; ab = 20;
        if (p.ok) { st = PLAY; stT = 0; }
        else if (p.quit) { st = TITLE; demo = true; reset(); }
        break;
      case OVER:
        idle(dt * 0.35f);
        if (stT > 2.6f || (stT > 1.0f && p.ok)) { st = RESULTS; stT = 0; }
        break;
      case RESULTS:
        idle(dt * 0.35f);
        if (stT > 0.7f && p.ok) start();
        else if (stT > 0.7f && p.menuTap) { st = TITLE; demo = true; reset(); }
        break;
    }
    if (st == OVER || st == RESULTS) {
      float s = 0.5f + 0.5f * sinf(clock * 4);
      if (lost) { ar = 140 * s; ag = 0; ab = 0; } else { ar = 140 * s; ag = 100 * s; ab = 0; }
    }
  }

  void draw(Canvas &c) override {
    world(c);
    if (st == PLAY || st == PAUSED) hud(c);
    if (st == PAUSED) pauseScreen(c, accent);
    if (st == OVER) {
      float k = clampf(stT / 0.9f, 0, 1);
      if (lost) lostGrade(c, int(k * 256));
      else c.tint(INK, int(k * 90));
      if (stT > 0.55f) {
        float a = clampf((stT - 0.55f) / 0.4f, 0, 1);
        int scale = strlen(endTitle) > 7 ? 2 : 3;
        c.fillRectMix(0, 46, 128, 30, INK, int(a * 150));
        c.textCenteredOutlined(64, 61 - 4 * scale, endTitle, mix(INK, endColor, int(a * 256)), INK, scale);
      }
    }
    if (st == RESULTS) {
      if (lost) lostGrade(c, 256);
      endCard(c);
    }
  }

  void endCard(Canvas &c) {
    char sc[20], bb[24], bs[20];
    c.tint(INK, 160);
    c.textCenteredOutlined(64, 6, endTitle, endColor, INK, strlen(endTitle) > 7 ? 2 : 3);
    commas(sc, sizeof sc, score);
    int s = Canvas::textWidth(sc, 3) <= 124 ? 3 : 2;
    c.textCenteredOutlined(64, 34, sc, CYAN, INK, s);
    if (newBest) {
      const uint16_t rb[4] = {CYAN, MAGENTA, SUN, GREEN};
      c.textCenteredOutlined(64, 62, "NEW BEST!", rb[int(clock * 8) & 3], INK, 1);
    } else {
      commas(bs, sizeof bs, long(best));
      snprintf(bb, sizeof bb, "BEST %s", bs);
      c.textCentered(64, 62, bb, SUN, 1);
    }
    for (int i = 0; i < nLines; ++i) c.textCentered(64, 76 + i * 10, lines[i], rgb(220, 200, 240), 1);
    if (stT > 0.7f && int(clock * 2.5f) % 2) c.textCentered(64, 116, "OK RETRY  L/R MENU", WHITE, 1);
  }

  // Shared HUD bits.
  void hudScore(Canvas &c, int x, int y) {
    char b[20]; commas(b, sizeof b, score);
    c.textOutlined(x, y, b, CYAN, INK, 1);
  }
  void hearts(Canvas &c, int x, int y, int n, int max) {
    for (int i = 0; i < max; ++i) {
      uint16_t col = i < n ? HOT : rgb(70, 50, 80);
      int hx = x + i * 8;
      c.fillRect(hx, y + 1, 2, 2, col); c.fillRect(hx + 3, y + 1, 2, 2, col);
      c.fillRect(hx, y + 2, 5, 2, col); c.fillRect(hx + 1, y + 4, 3, 1, col); c.pixel(hx + 2, y + 5, col);
    }
  }
  void bar(Canvas &c, int x, int y, int w, float v, uint16_t col) {
    c.fillRect(x - 1, y - 1, w + 2, 5, INK);
    c.fillRect(x, y, int(w * clampf(v, 0, 1)), 3, col);
  }
  void timer(Canvas &c, float t) {
    char b[8]; snprintf(b, sizeof b, "%d", int(ceilf(fmaxf(t, 0))));
    uint16_t col = t < 10 && (int(clock * 4) & 1) ? RED : WHITE;
    c.textCenteredOutlined(64, 2, b, col, INK, 2);
  }
};

}  // namespace space
