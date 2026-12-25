// NEON MIAMI menu: pick a game over a live demo of it.
#pragma once
#include "miami.h"

namespace menu {

using namespace miami;

enum Item { DRIVE = 0, DIRT, BOAT, FAN, JET, FISH, COUNT };

struct Card { const char *top, *bottom; uint16_t topC, botC, shadow; const char *tick; };

const Card CARDS[COUNT] = {
  {"OCEAN", "DRIVE", PINK, TEAL, rgb(90, 0, 60),
   "   CRUISE THE BOULEVARD.   L/R STEER   OK SHOOT.   HIT SOMEONE OR SHOOT AND THE COPS COME.   SHAKE THEM TO COOL OFF.   HOLD L+R PAUSE   "},
  {"DIRT", "BIKE", ORANGE, SUN, rgb(90, 30, 0),
   "   R GAS   L BRAKE   OK HOP.   IN THE AIR L/R FLIP THE BIKE.   LAND ON YOUR WHEELS.   JUMP THE CANALS.   BEAT THE CLOCK TO EACH CHECKPOINT.   "},
  {"SPEED", "BOAT", AQUA, PINK, rgb(0, 50, 90),
   "   L/R STEER.   OK SWITCHES FORWARD / REVERSE.   GRAB THE PACKAGE AND RUN IT TO THE MARINA.   POLICE BOATS WILL CHASE YOU.   "},
  {"FAN", "BOAT", GREEN, SUN, rgb(0, 70, 30),
   "   AIRBOAT UP THE SWAMP.   L/R TURN   HOLD OK REV THE FAN.   GATORS BITE, MANGROVES SMASH, SAWGRASS SLOWS.   GRAB THE CASH ON THE LILY PADS.   "},
  {"JET", "SKI", TEAL, HOT, rgb(0, 70, 80),
   "   L/R CARVE   OK HOPS.   PASS BETWEEN THE BUOYS FOR CASH AND TIME.   HIT A RAMP AND TAP OK IN THE AIR TO SPIN.   DODGE THE YACHTS.   "},
  {"BIG", "CATCH", SUN, AQUA, rgb(90, 60, 0),
   "   HOLD OK AND RELEASE TO CAST.   L/R DRIFT THE LURE.   WHEN YOU SEE ! PRESS OK.   HOLD OK TO REEL, LET GO WHEN THE LINE GOES RED.   BEWARE OF SHARKS.   "},
};

struct Menu {
  int sel = 0;
  float selT = 1, clock = 0;
  int slideDir = 1;

  void move(int d) { sel = (sel + d + COUNT) % COUNT; selT = 0; slideDir = d; }
  void update(float dt) { clock += dt; selT += dt; }

  void draw(Canvas &c, const char *bestStr) const {
    // header: sunset gradient letters with a wave
    c.darkenRect(0, 0, 128, 14, 2);
    const char *head = "NEON MIAMI";
    int hx = 64 - Canvas::textWidth(head, 1) / 2;
    for (int i = 0; head[i]; ++i) {
      int wave = int(sinf(clock * 4 - i * 0.6f) * 1.5f);
      char ch[2] = {head[i], 0};
      uint16_t col = i < 5 ? mix(PINK, ORANGE, i * 50) : mix(TEAL, AQUA, (i - 5) * 50);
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
    if (sel == DIRT) by -= int(fabsf(sinf(clock * 4)) * 3);
    if (sel == JET || sel == BOAT || sel == FAN) by += int(sinf(clock * 3) * 1.5f);
    c.textCentered(cx + 1, by + 1, k.bottom, k.shadow, bs);
    c.textCentered(cx - wob, by, k.bottom, k.botC, bs);
    if (sel == DRIVE) {                                      // police lights on the title
      bool ph = int(clock * 9) & 1;
      c.glow(cx - 40, 44, 6, ph ? rgb(160, 0, 0) : rgb(0, 0, 0));
      c.glow(cx + 40, 44, 6, ph ? rgb(0, 0, 0) : rgb(0, 30, 170));
    }
    c.textCenteredOutlined(64, 80, bestStr, SUN, INK, 1);
    bool blink = int(clock * 3) & 1;
    c.text(3, 50, "<", blink ? PINK : rgb(120, 20, 80), 2);
    c.text(115, 50, ">", blink ? PINK : rgb(120, 20, 80), 2);
    for (int i = 0; i < COUNT; ++i) c.fillCircle(44 + i * 8, 96, i == sel ? 2 : 1, i == sel ? PINK : rgb(70, 60, 110));
    if (int(clock * 2.5f) % 2) c.textCenteredOutlined(64, 103, "PRESS OK", WHITE, INK, 1);
    const char *tick = k.tick;
    int len = int(strlen(tick)) * 6;
    int off = int(clock * 30) % len;
    c.darkenRect(0, 114, 128, 10, 2);
    c.clip(0, 114, 127, 123);
    c.text(-off, 115, tick, TEAL, 1);
    c.text(-off + len, 115, tick, TEAL, 1);
    c.noClip();
  }
};

}  // namespace menu
