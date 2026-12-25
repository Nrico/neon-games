// Console menu: pick a game (or the tilt setting) over a live attract-mode
// background of the highlighted game.
#pragma once
#include "gfx.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace menu {

using gfx::rgb;
using gfx::Canvas;

enum Item { RUN = 0, HOP, STACK, ORBIT, DROP, BREAK, PINBALL, TILT, COUNT };

struct Card { const char *top, *bottom; uint16_t topC, botC, shadowTop, shadowBot; const char *tick; };

constexpr uint16_t CYAN = rgb(0, 240, 255), MAG = rgb(255, 43, 214), YEL = rgb(255, 214, 64), FROG = rgb(60, 255, 170), RED = rgb(255, 34, 60);
const Card CARDS[TILT] = {
  {"NEON", "RUN", CYAN, MAG, rgb(120, 0, 90), rgb(0, 60, 90),
   "   RACE THE CLOCK. GATHER ORBS AND GEMS.   TILT OR L/R STEER   L+R BOOST   FLICK OR OK HOP   HOLD OK PAUSE   "},
  {"NEON", "HOP", FROG, YEL, rgb(0, 80, 60), rgb(90, 70, 0),
   "   CROSS THE NEON CITY. DON'T LET THE GLITCH CATCH YOU.   OK OR FLICK HOP   L/R OR TILT SIDESTEP   L+R BACK   "},
  {"NEON", "STACK", rgb(255, 120, 40), CYAN, rgb(90, 30, 0), rgb(0, 60, 90),
   "   ANY BUTTON OR A FLICK DROPS THE SLAB.   LINE IT UP FOR A PERFECT.   3 PERFECTS GROW IT BACK.   HOLD L+R PAUSE   "},
  {"", "ORBIT", MAG, MAG, 0, rgb(90, 0, 70),
   "   L/R OR TILT TO CIRCLE THE HEXAGON.   HOLD OK TO SLOW TIME.   SURVIVE TO REACH HEXAGON.   HOLD L+R PAUSE   "},
  {"SKY", "DROP", rgb(232, 230, 240), RED, rgb(60, 60, 70), rgb(90, 0, 20),
   "   FALL. L/R OR TILT STEER.   OK JUMPS, OK IN THE AIR FIRES YOUR GUNBOOTS.   STOMP TO RELOAD.   HOLD L+R PAUSE   "},
  {"NEON", "BREAKER", rgb(255, 43, 214), rgb(255, 214, 64), rgb(90, 0, 70), rgb(90, 70, 0),
   "   L/R OR TILT SLIDE THE PADDLE.   OK LAUNCHES AND FIRES LASERS.   OK OR FLICK AS THE BALL ARRIVES TO SMASH.   HOLD L+R PAUSE   "},
  {"NEON", "PINBALL", rgb(0, 240, 255), rgb(255, 160, 40), rgb(0, 60, 90), rgb(90, 50, 0),
   "   CLIMB THE TOWER.   L AND R FLIP.   HOLD OK AND RELEASE TO LAUNCH.   EARN BOOSTS, THEN OK FIRES THE BALL ONWARD.   FLICK TO NUDGE.   HOLD OK PAUSE   "},
};

struct Menu {
  int sel = 0, prevSel = 0;
  float selT = 1, clock = 0;   // selT: seconds since the selection changed
  int slideDir = 1;
  const char *toastText = nullptr; float toastT = 0;

  void toast(const char *t) { toastText = t; toastT = 1.6f; }
  void move(int d) { prevSel = sel; sel = (sel + d + COUNT) % COUNT; selT = 0; slideDir = d; }
  void update(float dt) { clock += dt; selT += dt; if (toastT > 0) toastT -= dt; }

  void draw(Canvas &c, const char *bestStr, bool tiltOn, bool imuOK, bool calibrated) const {
    const uint16_t INK = rgb(8, 2, 22);
    // header with a travelling sparkle
    c.darkenRect(0, 0, 128, 13, 2);
    const char *head = "NEON ARCADE";
    int hx = 64 - Canvas::textWidth(head, 1) / 2;
    for (int i = 0; head[i]; ++i) {
      int wave = int(sinf(clock * 5 - i * 0.6f) * 1.5f);
      bool hot = int(clock * 8) % 16 == i;
      char ch[2] = {head[i], 0};
      c.text(hx + i * 6, 3 + wave, ch, hot ? rgb(255, 255, 255) : CYAN, 1);
    }
    // card slides in from the side it came from
    float t = selT < 0.28f ? selT / 0.28f : 1;
    float e = 1 - (1 - t) * (1 - t) * (1 - t);
    int cx = 64 + int((1 - e) * 50) * slideDir;
    int wob = int(sinf(clock * 2) * 1.5f);
    c.darkenRect(0, 18, 128, 74, 2);
    if (sel < TILT) {
      const Card &k = CARDS[sel];
      int bottomY = 48;
      if (sel == HOP) bottomY -= int(fabsf(sinf(clock * 4)) * 4);            // the title hops
      if (sel == DROP) bottomY += int(fmodf(clock * 12, 5));                  // and this one keeps falling
      if (k.top[0]) {
        c.textCentered(cx + 1, 25, k.top, k.shadowTop, 3);
        c.textCentered(cx + wob, 24, k.top, k.topC, 3);
      } else bottomY = 37;
      if (sel == ORBIT) {                                                   // sparks circle the title
        for (int i = 0; i < 6; ++i) {
          float a = clock * 2.2f + i * 1.047f;
          c.fillCircle(cx + int(cosf(a) * 52), 47 + int(sinf(a) * 20), 1, (i & 1) ? MAG : CYAN);
        }
      }
      int bs = strlen(k.bottom) > 5 ? 2 : 3;               // long words drop a size to clear the arrows
      if (bs == 2) bottomY += 4;
      c.textCentered(cx + 1, bottomY + 1, k.bottom, k.shadowBot, bs);
      c.textCentered(cx - wob, bottomY, k.bottom, k.botC, bs);
      c.textCenteredOutlined(64, 80, bestStr, YEL, INK, 1);
    } else {
      c.textCentered(cx, 28, "TILT", CYAN, 3);
      const char *state = !imuOK ? "N/A" : (!calibrated ? "SETUP" : (tiltOn ? "ON" : "OFF"));
      c.textCentered(cx, 54, state, tiltOn && calibrated ? FROG : rgb(170, 160, 230), 2);
      c.textCentered(64, 80, calibrated ? "HOLD OK: FLIP STEER" : "OK: START SETUP", rgb(150, 140, 200), 1);
    }
    // arrows + page dots
    bool blink = int(clock * 3) & 1;
    c.text(3, 50, "<", blink ? CYAN : rgb(0, 120, 140), 2);
    c.text(115, 50, ">", blink ? CYAN : rgb(0, 120, 140), 2);
    for (int i = 0; i < COUNT; ++i) c.fillCircle(36 + i * 8, 96, i == sel ? 2 : 1, i == sel ? CYAN : rgb(70, 60, 110));
    if (toastT > 0 && toastText) {
      c.fillRectMix(0, 62, 128, 14, MAG, 200);
      c.textCenteredOutlined(64, 65, toastText, rgb(255, 255, 255), INK, 1);
    }
    // prompt + ticker
    const char *prompt = sel == TILT ? (calibrated ? "TAP OK: ON/OFF" : "PRESS OK") : "PRESS OK";
    if (int(clock * 2.5f) % 2) c.textCenteredOutlined(64, 103, prompt, rgb(255, 255, 255), INK, 1);
    const char *tick = sel < TILT ? CARDS[sel].tick
      : "   TILT STEERS AND FLICKS ACT IN EVERY GAME.   STEERING BACKWARDS? HOLD OK HERE TO FLIP IT.   HOLD L+R TO RE-RUN MOTION SETUP   ";
    int len = int(strlen(tick)) * 6;
    int off = int(clock * 30) % len;
    c.darkenRect(0, 114, 128, 10, 2);
    c.clip(0, 114, 127, 123);
    c.text(-off, 115, tick, rgb(0, 200, 230), 1);
    c.text(-off + len, 115, tick, rgb(0, 200, 230), 1);
    c.noClip();
  }
};

}  // namespace menu
