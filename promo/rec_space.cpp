// Records NEON SPACE gameplay. Usage: rec OUTDIR [every]
#include <cstdio>
#include <string>
#include "../games/space/src/lander.h"
#include "../games/space/src/battle.h"
#include "../games/space/src/buggy.h"
#include "../games/space/src/hopper.h"
static int every = 3;   // keep every 3rd frame (20 a second); 1 keeps all 60
static uint16_t fb[128*128];
template <class G> static void rec(const char *dir, const char *n, G &g) {
  gfx::Canvas c(fb); FILE *f = fopen((std::string(dir) + "/" + n + ".raw").c_str(), "wb"); g.start();
  for (int i = 0; i < 2400; ++i) { arcade::Pad p = g.ai(); g.update(1 / 60.f, p); g.demo = false; if (g.st != arcade::PLAY) { printf("%s ended at %.0fs\n", n, i / 60.); break; } if (i % every == 0) { g.draw(c); fwrite(fb, 2, 128*128, f); } }
  fclose(f);
}
int main(int n, char **v) { if (n > 2) every = std::stoi(v[2]);
  static lander::Lander a; static battle::Battle b; static buggy::Buggy d; static hopper::Hopper e;
  rec(v[1], "lander", a); rec(v[1], "battle", b); rec(v[1], "buggy", d); rec(v[1], "hopper", e); }
