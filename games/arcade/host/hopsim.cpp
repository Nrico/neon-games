// Desktop harness for NEON HOP and the console menu: plays with the attract
// pilot and writes PPM frames.
#include <cstdio>
#include "../src/render.h"
#include "../src/hop_render.h"
#include "../src/menu.h"
static uint16_t fb[128 * 128];
static void save(const char *dir, const char *name) {
  char path[512]; snprintf(path, sizeof path, "%s/hop_%s.ppm", dir, name);
  FILE *f = fopen(path, "wb"); fprintf(f, "P6\n128 128\n255\n");
  for (int i = 0; i < 128 * 128; ++i) { uint16_t c = fb[i]; unsigned char p[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)}; fwrite(p, 1, 3, f); }
  fclose(f);
}
int main(int argc, char **argv) {
  const char *out = argc > 1 ? argv[1] : ".";
  static hop::Game g; static hop::Renderer r; static nr::Game run; static nr::Renderer rr; static menu::Menu m;
  gfx::Canvas c(fb); rr.showTitle = false; run.imuOK = true; run.tiltOn = true; g.best = 87; run.best = 31932;
  const float dt = 1 / 60.f;
  for (int i = 0; i < 120; ++i) { run.update(dt, nr::Input()); m.update(dt); }
  rr.draw(c, run); m.draw(c, "BEST 87", true, true, true); save(out, "menu_run");
  m.move(1); for (int i = 0; i < 90; ++i) { g.update(dt, hop::NONE, false, false, false, false); m.update(dt); }
  r.draw(c, g); m.draw(c, "BEST 87", true, true, true); save(out, "menu_hop");
  g.start();
  float t = 0; int shots = 0, deaths = 0, maxRow = 0; float shotAt[] = {0.3f, 6, 14, 24, 36, 50};
  while (t < 240 && shots < 6) {
    g.autopilot(dt);
    g.update(dt, hop::NONE, false, false, false, false);
    t += dt;
    if (g.state == hop::RESULTS && g.stateT > 1.0f) {
      r.draw(c, g); if (deaths == 0) save(out, "results");
      printf("death %d at row %d coins %d (t=%.1f) cause=%d\n", deaths, g.maxRow, g.coins, t, g.death);
      if (g.maxRow > maxRow) maxRow = g.maxRow;
      deaths++; g.start();
    }
    if (shots < 6 && t >= shotAt[shots]) { r.draw(c, g); char n[16]; snprintf(n, sizeof n, "play%d", shots); save(out, n); shots++; }
  }
  printf("deaths=%d bestRow=%d\n", deaths, maxRow);
}
