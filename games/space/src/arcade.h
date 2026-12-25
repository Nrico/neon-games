// Shared plumbing for the console's newer games: one input snapshot, a
// particle/popup/shake/flash kit, LED hooks, and common pause/results screens.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"

namespace arcade {

using gfx::rgb;
using gfx::Canvas;
using gfx::mix;
using gfx::dim;

constexpr uint16_t INK = rgb(8, 2, 22);
constexpr uint16_t WHITE = rgb(255, 255, 255);

inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

// Hue 0..1 to a saturated neon colour.
inline uint16_t hue(float h, float v = 1) {
  h -= floorf(h);
  float r = clampf(fabsf(h * 6 - 3) - 1, 0, 1), g = clampf(2 - fabsf(h * 6 - 2), 0, 1), b = clampf(2 - fabsf(h * 6 - 4), 0, 1);
  return rgb(uint8_t(r * 255 * v), uint8_t(g * 255 * v), uint8_t(b * 255 * v));
}

// One frame of input, already debounced by the firmware.
struct Pad {
  bool ok = false, okLong = false, okDown = false;  // OK edge / long press (once) / held
  bool left = false, right = false;                 // L / R press edges
  bool leftDown = false, rightDown = false;
  bool menuTap = false;                             // a clean L or R tap (results -> menu)
  bool quit = false;                                // L+R held ~1 s (once)
  float tilt = 0;                                   // -1..1 when tilt steering is on
  bool flick = false, flickBack = false;
  float steer() const { float s = float(rightDown) - float(leftDown) + tilt; return clampf(s, -1, 1); }
};

enum State : uint8_t { TITLE, PLAY, PAUSED, OVER, RESULTS };

struct Fx {
  struct P { float x, y, vx, vy, life, max, grav; uint16_t c; uint8_t size; };
  struct Pop { float x, y, life; char t[18]; uint16_t c; uint8_t s; };
  P p[120]; int ph = 0;
  Pop pop[5]; int pp = 0;
  float shake = 0, sx = 0, sy = 0, flash = 0; uint16_t flashC = WHITE;
  uint32_t rng = 0x2545F491u;

  uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
  float frand() { return (rnd() & 0xFFFFFF) / 16777216.0f; }
  float frange(float a, float b) { return a + (b - a) * frand(); }

  void clear() { for (auto &q : p) q.life = 0; for (auto &q : pop) q.life = 0; shake = flash = 0; }
  void spawn(float x, float y, float vx, float vy, float life, uint16_t c, float grav = 0, uint8_t size = 1) {
    P &q = p[ph]; ph = (ph + 1) % 120;
    q.x = x; q.y = y; q.vx = vx; q.vy = vy; q.life = q.max = life; q.c = c; q.grav = grav; q.size = size;
  }
  void burst(float x, float y, int n, uint16_t c, float spd, float life, float grav = 0, uint8_t size = 1) {
    for (int i = 0; i < n; ++i) {
      float a = frand() * 6.2831853f, s = spd * (0.3f + 0.7f * frand());
      spawn(x, y, cosf(a) * s, sinf(a) * s, life * (0.6f + 0.4f * frand()), c, grav, size);
    }
  }
  void popup(const char *t, uint16_t c, uint8_t s, float x, float y) {
    Pop &q = pop[pp]; pp = (pp + 1) % 5;
    strncpy(q.t, t, sizeof(q.t) - 1); q.t[sizeof(q.t) - 1] = 0;
    q.x = x; q.y = y; q.life = 1; q.c = c; q.s = s;
    for (const auto &o : pop) if (&o != &q && o.life > 0.5f && fabsf(o.y - q.y) < 9 * o.s) q.y = o.y - 9 * s - 1;
  }
  void kick(float s) { if (s > shake) shake = s; }
  void doFlash(uint16_t c, float s) { flashC = c; if (s > flash) flash = s; }

  void update(float dt) {
    shake *= expf(-dt * 7); if (shake < 0.1f) shake = 0;
    sx = (frand() * 2 - 1) * shake; sy = (frand() * 2 - 1) * shake;
    flash = flash > 0 ? flash - dt * 3.2f : 0;
    for (auto &q : p) if (q.life > 0) { q.life -= dt; q.vy += q.grav * dt; q.x += q.vx * dt; q.y += q.vy * dt; }
    for (auto &q : pop) if (q.life > 0) { q.life -= dt * 0.9f; q.y -= dt * 18; }
  }
  // offX/offY convert the stored coordinates to screen space (e.g. minus a camera).
  void drawParticles(Canvas &c, float offX, float offY) const {
    for (const auto &q : p) {
      if (q.life <= 0) continue;
      uint16_t col = dim(q.c, int(256 * q.life / q.max));
      int x = int(q.x + offX), y = int(q.y + offY);
      c.pixelAdd(x, y, col);
      if (q.size > 1) { c.pixelAdd(x + 1, y, col); c.pixelAdd(x, y + 1, col); c.pixelAdd(x + 1, y + 1, col); }
    }
  }
  void drawPopups(Canvas &c, float offX, float offY) const {
    for (const auto &q : pop) {
      if (q.life <= 0 || q.y + offY < 10) continue;       // never over the HUD line
      int s = q.s + ((1 - q.life) < 0.1f && q.s > 1 ? 1 : 0);
      uint16_t col = q.life < 0.3f ? dim(q.c, int(q.life / 0.3f * 256)) : q.c;
      int w = Canvas::textWidth(q.t, s), x = int(q.x + offX);
      if (x - w / 2 < 1) x = w / 2 + 1;
      if (x + w / 2 > 126) x = 126 - w / 2;
      c.textCenteredOutlined(x, int(q.y + offY), q.t, col, INK, s);
    }
  }
  void drawFlash(Canvas &c) const { if (flash > 0) c.tint(flashC, int(clampf(flash, 0, 1) * 140)); }
};

// Every newer game implements this so the firmware can host it generically.
struct Game {
  uint32_t best = 0;
  bool newBest = false;
  float kr = 0, kg = 0, kb = 0;     // one-shot LED flash, read and cleared by the firmware
  float ar = 0, ag = 0, ab = 0;     // LED ambient colour
  void led(float r, float g, float b) { kr = fmaxf(kr, r); kg = fmaxf(kg, g); kb = fmaxf(kb, b); }
  void submit(uint32_t score) { newBest = score > best; if (newBest) best = score; }
  virtual ~Game() {}
  virtual const char *prefKey() const = 0;
  virtual void start() = 0;                        // begin a run (from the menu or retry)
  virtual void update(float dt, const Pad &p) = 0; // also drives the attract mode at TITLE
  virtual void draw(Canvas &c) = 0;
  virtual bool atTitle() const = 0;                // true -> the firmware shows the menu
};

inline void pauseScreen(Canvas &c, uint16_t accent) {
  c.tint(INK, 150);
  c.textCenteredOutlined(64, 44, "PAUSED", accent, INK, 2);
  c.textCentered(64, 70, "OK  RESUME", WHITE, 1);
  c.textCentered(64, 82, "HOLD L+R  QUIT", rgb(170, 160, 230), 1);
}

// Shared results card. lines: up to 4 "LABEL  value" strings.
inline void resultsScreen(Canvas &c, const char *title, uint16_t accent, const char *score, uint32_t best,
                          bool newBest, const char *bestText, const char *const *lines, int nLines, float clock, float stateT) {
  char buf[24];
  c.tint(INK, 170);
  c.textCenteredOutlined(64, 8, title, accent, INK, 2);
  c.textCenteredOutlined(64, 30, score, WHITE, INK, 3);
  if (newBest) {
    const uint16_t rb[4] = {rgb(0, 240, 255), rgb(255, 43, 214), rgb(255, 214, 64), rgb(60, 255, 170)};
    c.textCenteredOutlined(64, 58, "NEW BEST!", rb[int(clock * 8) & 3], INK, 1);
  } else {
    if (bestText) snprintf(buf, sizeof buf, "BEST %s", bestText); else snprintf(buf, sizeof buf, "BEST %u", unsigned(best));
    c.textCentered(64, 58, buf, rgb(255, 214, 64), 1);
  }
  for (int i = 0; i < nLines && i < 4; ++i) c.text(24, 72 + i * 10, lines[i], rgb(200, 190, 240), 1);
  if (stateT > 0.7f && int(clock * 2.5f) % 2) c.textCentered(64, 116, "OK RETRY  L/R MENU", WHITE, 1);
}

}  // namespace arcade
