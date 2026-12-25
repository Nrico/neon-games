// Desktop harness: plays each NEON MIAMI game with its own autopilot and saves
// PPM screenshots. Build: host/build.sh   Run: host/sim OUTDIR [game]
#include <cstdio>
#include <cstring>
#include <string>
#include "../src/drive.h"
#if __has_include("../src/dirt.h")
#include "../src/dirt.h"
#define HAS_DIRT 1
#endif
#if __has_include("../src/boat.h")
#include "../src/boat.h"
#define HAS_BOAT 1
#endif
#if __has_include("../src/fanboat.h")
#include "../src/fanboat.h"
#define HAS_FAN 1
#endif
#if __has_include("../src/jetski.h")
#include "../src/jetski.h"
#define HAS_JET 1
#endif
#if __has_include("../src/fish.h")
#include "../src/fish.h"
#define HAS_FISH 1
#endif
#if __has_include("../src/menu.h")
#include "../src/menu.h"
#define HAS_MENU 1
#endif

static uint16_t fb[128 * 128];
static const char *outDir;
static void save(const std::string &name) {
  std::string path = std::string(outDir) + "/" + name + ".ppm";
  FILE *f = fopen(path.c_str(), "wb"); fprintf(f, "P6\n128 128\n255\n");
  for (int i = 0; i < 128 * 128; ++i) {
    uint16_t c = fb[i];
    unsigned char p[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
    fwrite(p, 1, 3, f);
  }
  fclose(f);
}

// Play a game with its autopilot: demo shot, play shots at given times, then
// force the ending and capture the end screens.
static void run(miami::Base &g, const char *name, float playSecs) {
  gfx::Canvas c(fb);
  const float dt = 1 / 60.f;
  for (int i = 0; i < 240; ++i) g.update(dt, arcade::Pad());
  g.draw(c); save(std::string(name) + "_demo");
  g.start();
  float t = 0; int shot = 0;
  float shots[3] = {playSecs * 0.15f, playSecs * 0.5f, playSecs * 0.9f};
  bool ended = false;
  while (t < playSecs) {
    arcade::Pad p = g.ai();
    g.demo = false;
    g.update(dt, p); t += dt;
    if (shot < 3 && t >= shots[shot]) { g.draw(c); save(std::string(name) + "_play" + std::to_string(shot)); shot++; }
    if (g.st != arcade::PLAY) { ended = true; break; }
  }
  printf("%-8s t=%.1fs cash=%ld ended=%d (%s)\n", name, t, g.cash, ended, ended ? g.endTitle : "-");
  if (!ended) g.finish(true);
  for (int i = 0; i < 60; ++i) g.update(dt, arcade::Pad());
  g.draw(c); save(std::string(name) + "_over");
  for (int i = 0; i < 200; ++i) g.update(dt, arcade::Pad());
  g.draw(c); save(std::string(name) + "_results");
}

int main(int argc, char **argv) {
  outDir = argc > 1 ? argv[1] : ".";
  const char *only = argc > 2 ? argv[2] : nullptr;
  auto want = [&](const char *n) { return !only || !strcmp(only, n); };
  static drive::Drive dr; if (want("drive")) run(dr, "drive", 90);
#ifdef HAS_DIRT
  static dirt::Dirt di; if (want("dirt")) run(di, "dirt", 90);
#endif
#ifdef HAS_BOAT
  static boat::Boat bo; if (want("boat")) run(bo, "boat", 90);
#endif
#ifdef HAS_FAN
  static fanboat::FanBoat fa; if (want("fan")) run(fa, "fan", 90);
#endif
#ifdef HAS_JET
  static jetski::JetSki js; if (want("jet")) run(js, "jet", 90);
#endif
#ifdef HAS_FISH
  static fish::Fish fi; if (want("fish")) run(fi, "fish", 110);
#endif
#ifdef HAS_MENU
  if (want("menu")) {
    gfx::Canvas c(fb);
    static menu::Menu m;
    miami::Base *gs[6] = {&dr
#ifdef HAS_DIRT
      , &di
#endif
#ifdef HAS_BOAT
      , &bo
#endif
#ifdef HAS_FAN
      , &fa
#endif
#ifdef HAS_JET
      , &js
#endif
#ifdef HAS_FISH
      , &fi
#endif
    };
    for (int k = 0; k < menu::COUNT; ++k) {
      if (!gs[k]) continue;
      gs[k]->st = arcade::TITLE; gs[k]->reset();
      m.sel = k; m.selT = 1;
      for (int i = 0; i < 200; ++i) { gs[k]->update(1 / 60.f, arcade::Pad()); m.update(1 / 60.f); }
      gs[k]->draw(c); m.draw(c, "BEST $4,200");
      save("menu" + std::to_string(k));
    }
  }
#endif
}
