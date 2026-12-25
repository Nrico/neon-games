// NEON SPACE menu: pick a game over a live demo of it.
#pragma once
#include "space.h"

namespace menu {

using namespace space;

enum Item { LANDER = 0, BATTLE, BUGGY, HOPPER, COUNT };

struct Card { const char *top, *bottom; uint16_t topC, botC, shadow; const char *tick; };

const Card CARDS[COUNT] = {
  {"LUNAR", "LANDER", CYAN, WHITE, rgb(0, 50, 80),
   "   HOLD OK FOR THRUST.   L/R TILT, LET GO TO LEVEL OUT.   LAND SOFTLY ON A LIT PAD WHILE YOUR SPEED IS GREEN.   SMALL PADS PAY MORE.   "},
  {"STAR", "BATTLE", MAGENTA, GOLD, rgb(90, 0, 60),
   "   L/R FLY.   GUNS FIRE THEMSELVES.   OK LAUNCHES HOMING MISSILES WHEN THE METER IS FULL.   BEWARE THE MOTHERSHIP EVERY 4TH WAVE.   "},
  {"MOON", "BUGGY", GOLD, ORANGE, rgb(90, 40, 0),
   "   L/R STEER.   HOLD OK TO BOOST.   DODGE CRATERS, HIT THE RAMPS, GRAB ENERGY CELLS.   FINISH IN THE TOP 3 TO ADVANCE.   "},
  {"STAR", "HOPPER", LIME, CYAN, rgb(0, 80, 20),
   "   L/R RUN.   OK JUMP, HOLD FOR HIGHER.   OK AGAIN IN THE AIR FOR JETPACK.   STOMP ALIENS, GRAB CRYSTALS, REACH THE ROCKET.   "},
};

struct Menu {
  int sel = 0;
  float selT = 1, clock = 0;
  int slideDir = 1;

  void move(int d) { sel = (sel + d + COUNT) % COUNT; selT = 0; slideDir = d; }
  void update(float dt) { clock += dt; selT += dt; }

  void draw(Canvas &c, const char *bestStr) const {
    // header: gradient letters with a wave
    c.darkenRect(0, 0, 128, 14, 2);
    const char *head = "NEON SPACE";
    int hx = 64 - Canvas::textWidth(head, 1) / 2;
    for (int i = 0; head[i]; ++i) {
      int wave = int(sinf(clock * 4 - i * 0.6f) * 1.5f);
      char ch[2] = {head[i], 0};
      uint16_t col = i < 5 ? mix(MAGENTA, VIOLET, i * 50) : mix(CYAN, BLUE, (i - 5) * 50);
      if (int(clock * 8) % 20 == i) col = WHITE;
      c.text(hx + i * 6, 4 + wave, ch, col, 1);
    }
    float t = selT < 0.28f ? selT / 0.28f : 1;
    float e = 1 - (1 - t) * (1 - t) * (1 - t);
    int cx = 64 + int((1 - e) * 50) * slideDir;
    int wob = int(sinf(clock * 2) * 1.5f);
    c.darkenRect(0, 18, 128, 74, 2);
    const Card &k = CARDS[sel];
    int bs = strlen(k.bottom) > 5 ? 2 : 3;
    int ts = strlen(k.top) > 5 ? 2 : 3;
    c.textCentered(cx + 1, 25, k.top, k.shadow, ts);
    c.textCentered(cx + wob, 24, k.top, k.topC, ts);
    int by = 50 + (bs == 2 ? 4 : 0);
    if (sel == HOPPER) by -= int(fabsf(sinf(clock * 4)) * 3);
    if (sel == LANDER) by += int(sinf(clock * 2) * 1.5f);
    c.textCentered(cx + 1, by + 1, k.bottom, k.shadow, bs);
    c.textCentered(cx - wob, by, k.bottom, k.botC, bs);
    c.textCenteredOutlined(64, 80, bestStr, GOLD, INK, 1);
    bool blink = int(clock * 3) & 1;
    c.text(3, 50, "<", blink ? MAGENTA : rgb(120, 20, 80), 2);
    c.text(115, 50, ">", blink ? MAGENTA : rgb(120, 20, 80), 2);
    for (int i = 0; i < COUNT; ++i) c.fillCircle(52 + i * 8, 96, i == sel ? 2 : 1, i == sel ? MAGENTA : rgb(70, 60, 110));
    if (int(clock * 2.5f) % 2) c.textCenteredOutlined(64, 103, "PRESS OK", WHITE, INK, 1);
    const char *tick = k.tick;
    int len = int(strlen(tick)) * 6;
    int off = int(clock * 30) % len;
    c.darkenRect(0, 114, 128, 10, 2);
    c.clip(0, 114, 127, 123);
    c.text(-off, 115, tick, CYAN, 1);
    c.text(-off + len, 115, tick, CYAN, 1);
    c.noClip();
  }
};

}  // namespace menu
