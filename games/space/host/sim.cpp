// Desktop harness: plays each NEON SPACE game with its own autopilot.
//   host/build.sh [lander|battle|buggy|hopper|menu]  screenshots into host/out
//   host/sim stats [game]                            many runs, summary numbers
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../src/lander.h"
#include "../src/battle.h"
#include "../src/buggy.h"
#include "../src/hopper.h"
#include "../src/menu.h"
static uint16_t fb[128 * 128];
static const char *outDir;
static void save(const std::string &name) {
  FILE *f = fopen((std::string(outDir) + "/" + name + ".ppm").c_str(), "wb"); fprintf(f, "P6\n128 128\n255\n");
  for (uint16_t c : fb) { unsigned char p[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)}; fwrite(p, 1, 3, f); }
  fclose(f);
}
static void run(space::Base &g, const char *name) {
  gfx::Canvas c(fb); const float dt = 1 / 60.f;
  g.start(); float t = 0; int shot = 0;
  while (t < 90 && g.st == arcade::PLAY) {
    arcade::Pad p = g.ai(); g.update(dt, p); t += dt;
    if (int(t / 5.3f) > shot || (shot == 0 && t > 1)) { ++shot; g.draw(c); save(std::string(name) + (shot < 10 ? "_0" : "_") + std::to_string(shot)); }
  }
  if (g.st == arcade::PLAY) g.finish(true);
  for (int i = 0; i < 300; ++i) g.update(dt, arcade::Pad());
  g.draw(c); save(std::string(name) + "_results");
}
// The autopilot with a slow brain: acts on what it saw `lag` frames ago, and
// now and then freezes or presses the wrong thing for a third of a second.
static void casual(space::Base &g, const char *name, int lag, int slip) {
  int n = 40, over60 = 0; double secs = 0; long sc = 0; std::string info; unsigned r = 99;
  for (int k = 0; k < n; ++k) {
    arcade::Pad q[64]; int i = 0, bad = 0, kind = 0; g.start();
    for (; i < 60 * 300 && g.st == arcade::PLAY; ++i) {
      q[i & 63] = g.ai(); arcade::Pad p = i >= lag ? q[(i - lag) & 63] : arcade::Pad();
      r = r * 1664525u + 1013904223u;
      if (bad == 0 && int((r >> 8) % 1000) < slip) { bad = 20; kind = (r >> 20) & 3; }
      if (bad > 0) { --bad; p = arcade::Pad(); p.leftDown = kind == 1; p.rightDown = kind == 2; p.okDown = kind == 3; }
      g.update(1 / 60.f, p);
    }
    if (g.st == arcade::PLAY) g.finish(true);
    secs += i / 60.; sc += g.score; over60 += i > 3600; if (k < 10) info += " " + std::string(g.lines[0]);
  }
  printf("%-7s casual lag %dms: avg %.0fs, over a minute %d/%d, score %ld |%s\n", name, lag * 1000 / 60, secs / n, over60, n, sc / n, info.c_str());
}
static void stats(space::Base &g, const char *name) {
  long n = 30, sc = 0, best = 0; double secs = 0; std::string info;
  for (int k = 0; k < n; ++k) { g.start(); int i = 0; for (; i < 60 * 400 && g.st == arcade::PLAY; ++i) g.update(1 / 60.f, g.ai()); if (g.st == arcade::PLAY) g.finish(true); secs += i / 60.; sc += g.score; if (g.score > best) best = g.score; if (k < 8) { info += " ["; for (int j = 0; j < 2; ++j) info += std::string(g.lines[j]) + (j ? "]" : ", "); } }
  printf("%-7s autopilot avg %.0fs score avg %ld best %ld\n   %s\n", name, secs / n, sc / n, best, info.c_str());
}
int main(int argc, char **argv) {
  static lander::Lander a; static battle::Battle b; static buggy::Buggy d; static hopper::Hopper h;
  space::Base *gs[4] = {&a, &b, &d, &h}; const char *nm[4] = {"lander", "battle", "buggy", "hopper"};
  outDir = argc > 1 ? argv[1] : "."; const char *only = argc > 2 ? argv[2] : nullptr;
  bool st = !strcmp(outDir, "stats");
  for (int k = 0; k < 4; ++k) if (!only || !strcmp(only, nm[k])) { gs[k]->fx.rng ^= 0x1357 * (k + 1); if (st) { stats(*gs[k], nm[k]); casual(*gs[k], nm[k], 9, 6); casual(*gs[k], nm[k], 15, 10); } else run(*gs[k], nm[k]); }
  if (!st && (!only || !strcmp(only, "menu"))) {
    gfx::Canvas c(fb); static menu::Menu m;
    for (int k = 0; k < 4; ++k) { gs[k]->st = arcade::TITLE; gs[k]->demo = true; gs[k]->reset(); m.sel = k; m.selT = 1; for (int i = 0; i < 420; ++i) { gs[k]->update(1 / 60.f, arcade::Pad()); m.update(1 / 60.f); } gs[k]->draw(c); m.draw(c, "BEST 4,200"); save("menu" + std::to_string(k)); }
  }
}
