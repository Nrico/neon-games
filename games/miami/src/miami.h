// NEON MIAMI shared layer: palette, sunset sky, palms, wanted stars, police
// LED, and a game base class that handles demo mode, pause, the WASTED
// screen and the results card so each game only writes its own gameplay.
#pragma once
#include "arcade.h"

namespace miami {

using namespace arcade;

constexpr uint16_t PINK = rgb(255, 60, 170), HOT = rgb(255, 30, 110), TEAL = rgb(0, 230, 210), AQUA = rgb(60, 200, 255);
constexpr uint16_t ORANGE = rgb(255, 140, 40), SUN = rgb(255, 214, 80), PURPLE = rgb(110, 40, 170), DEEP = rgb(28, 8, 56);
constexpr uint16_t SAND = rgb(245, 214, 160), NIGHT = rgb(16, 4, 34), RED = rgb(255, 40, 50), COPBLUE = rgb(40, 100, 255);
constexpr uint16_t GREEN = rgb(60, 230, 120), CASH = rgb(110, 255, 120), GREY = rgb(150, 150, 165), BLACK = rgb(0, 0, 0);

inline uint32_t hash(int32_t x, int32_t y) {
  uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}

// "$12,345"
inline void money(char *out, int n, long v) {
  char t[16]; snprintf(t, sizeof t, "%ld", v < 0 ? -v : v);
  int L = int(strlen(t)), k = 0;
  char o[24];
  if (v < 0) o[k++] = '-';
  o[k++] = '$';
  for (int i = 0; i < L; ++i) { o[k++] = t[i]; int rem = L - 1 - i; if (rem > 0 && rem % 3 == 0) o[k++] = ','; }
  o[k] = 0;
  snprintf(out, n, "%s", o);
}

// Three-stop vertical gradient.
inline void gradient(Canvas &c, int y0, int y1, uint16_t top, uint16_t mid, uint16_t bot) {
  int span = y1 - y0; if (span < 1) span = 1;
  for (int y = y0; y <= y1; ++y) {
    int t = (y - y0) * 512 / span;
    c.hline(0, 127, y, t < 256 ? mix(top, mid, t) : mix(mid, bot, t - 256));
  }
}

// Striped sunset sun; the stripes cut in from the middle down.
inline void sunDisc(Canvas &c, int cx, int cy, int r, float clock) {
  int scroll = int(clock * 6);
  for (int dy = -r; dy <= r; ++dy) {
    if (dy > -r / 5) {
      int gap = 1 + (dy + r) * 3 / (2 * r);
      if (((dy + scroll) & 7) < gap) continue;
    }
    int w = int(sqrtf(float(r * r - dy * dy)));
    c.hline(cx - w, cx + w, cy + dy, mix(SUN, HOT, (dy + r) * 256 / (2 * r)));
  }
}

// Side-view palm silhouette rooted at (x, y), h tall.
inline void palm(Canvas &c, int x, int y, int h, uint16_t col, float sway) {
  float tx = x, ty = y;
  for (int i = 0; i <= h; ++i) {
    float k = float(i) / h;
    tx = x + sway * k * k * h * 0.35f;
    ty = y - i;
    c.hline(int(tx) - (i < h / 3 ? 1 : 0), int(tx) + 1, int(ty), col);
  }
  for (int f = 0; f < 6; ++f) {
    float a = -2.9f + f * 0.55f + sway * 0.2f;
    for (int s = 0; s < h * 0.55f; ++s) {
      int fx = int(tx + cosf(a) * s), fy = int(ty + sinf(a) * s * 0.6f + s * s * 0.035f);
      c.pixel(fx, fy, col); c.pixel(fx, fy + 1, col);
    }
  }
}

// Top-down palm: a starburst of fronds.
inline void palmTop(Canvas &c, int x, int y, int r, uint16_t col, uint16_t dark) {
  for (int f = 0; f < 7; ++f) {
    float a = f * 0.8976f + (x & 3);
    c.line(x, y, x + int(cosf(a) * r), y + int(sinf(a) * r), col);
    c.line(x + 1, y, x + 1 + int(cosf(a) * (r - 1)), y + int(sinf(a) * (r - 1)), dim(col, 190));
  }
  c.fillCircle(x, y, 1, dark);
}

// A 5x5 star icon.
inline void starIcon(Canvas &c, int x, int y, uint16_t col) {
  static const uint8_t S[5] = {0x04, 0x1F, 0x0E, 0x0A, 0x11};
  for (int r = 0; r < 5; ++r)
    for (int k = 0; k < 5; ++k)
      if (S[r] & (0x10 >> k)) c.pixel(x + k, y + r, col);
}
// Wanted level, right aligned at x1.
inline void wantedStars(Canvas &c, int x1, int y, int n, bool blink) {
  for (int i = 0; i < 5; ++i) {
    int x = x1 - 5 - (4 - i) * 6;
    bool on = i < n;
    starIcon(c, x + 1, y + 1, INK);
    starIcon(c, x, y, on ? (blink ? WHITE : SUN) : rgb(70, 60, 90));
  }
}

// Red/blue police strobe for the LED (and an optional on-screen edge glow).
inline void policeLights(Game &g, float clock) {
  int ph = int(clock * 9) & 3;
  bool red = ph < 2, on = (ph & 1) == 0;
  g.ar = red && on ? 255 : 0; g.ag = 0; g.ab = !red && on ? 255 : 0;
}
inline void policeEdge(Canvas &c, float clock) {
  int ph = int(clock * 9) & 3;
  if (ph & 1) return;
  if (ph < 2) c.glow(0, 0, 16, rgb(160, 0, 0)); else c.glow(127, 0, 16, rgb(0, 30, 170));
}

// Desaturate toward a cold grey with a red cast, t in 0..256.
inline void wastedGrade(Canvas &c, int t) {
  for (int i = 0; i < 128 * 128; ++i) {
    uint16_t p = c.px[i];
    int r = p >> 11, g = (p >> 5) & 63, b = p & 31;
    int lum = (r * 2 * 77 + g * 150 + b * 2 * 29) >> 8;  // 0..63
    lum = lum * 3 / 4;
    uint16_t grey = uint16_t(((lum >> 1) << 11) | ((lum * 7 / 8) << 5) | ((lum * 7 / 8) >> 1));
    c.px[i] = mix(p, grey, t);
  }
}

// Base for every NEON MIAMI game.
struct Base : Game {
  Fx fx;
  State st = TITLE;
  float stT = 0, clock = 0;
  long cash = 0;
  bool demo = true, wasted = false;
  const char *endTitle = "WASTED";
  uint16_t endColor = RED, accent = PINK;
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
  void finish(bool isWasted, const char *title = nullptr, uint16_t col = SUN) {
    if (demo) { reset(); return; }
    wasted = isWasted;
    endTitle = title ? title : "WASTED";
    endColor = isWasted ? RED : col;
    submit(uint32_t(cash > 0 ? cash : 0));
    nLines = 0; summary();
    st = OVER; stT = 0;
    led(isWasted ? 255 : 255, isWasted ? 0 : 180, isWasted ? 20 : 0);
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
      if (wasted) { ar = 140 * s; ag = 0; ab = 0; } else { ar = 140 * s; ag = 100 * s; ab = 0; }
    }
  }

  void draw(Canvas &c) override {
    world(c);
    if (st == PLAY || st == PAUSED) hud(c);
    if (st == PAUSED) pauseScreen(c, accent);
    if (st == OVER) {
      float k = clampf(stT / 0.9f, 0, 1);
      if (wasted) wastedGrade(c, int(k * 256));
      else c.tint(INK, int(k * 90));
      if (stT > 0.55f) {
        float a = clampf((stT - 0.55f) / 0.4f, 0, 1);
        int scale = strlen(endTitle) > 7 ? 2 : 3;
        c.fillRectMix(0, 46, 128, 30, INK, int(a * 150));
        c.textCenteredOutlined(64, 61 - 4 * scale, endTitle, mix(INK, endColor, int(a * 256)), INK, scale);
      }
    }
    if (st == RESULTS) {
      if (wasted) wastedGrade(c, 256);
      endCard(c);
    }
  }

  void endCard(Canvas &c) {
    char sc[20], bb[24], bs[20];
    c.tint(INK, 160);
    c.textCenteredOutlined(64, 6, endTitle, endColor, INK, strlen(endTitle) > 7 ? 2 : 3);
    money(sc, sizeof sc, cash);
    int s = Canvas::textWidth(sc, 3) <= 124 ? 3 : 2;
    c.textCenteredOutlined(64, 34, sc, CASH, INK, s);
    if (newBest) {
      const uint16_t rb[4] = {TEAL, PINK, SUN, GREEN};
      c.textCenteredOutlined(64, 62, "NEW BEST!", rb[int(clock * 8) & 3], INK, 1);
    } else {
      money(bs, sizeof bs, long(best));
      snprintf(bb, sizeof bb, "BEST %s", bs);
      c.textCentered(64, 62, bb, SUN, 1);
    }
    for (int i = 0; i < nLines; ++i) c.textCentered(64, 76 + i * 10, lines[i], rgb(220, 200, 240), 1);
    if (stT > 0.7f && int(clock * 2.5f) % 2) c.textCentered(64, 116, "OK RETRY  L/R MENU", WHITE, 1);
  }

  // Shared HUD bits.
  void hudCash(Canvas &c, int x, int y) {
    char b[20]; money(b, sizeof b, cash);
    c.textOutlined(x, y, b, CASH, INK, 1);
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

}  // namespace miami
