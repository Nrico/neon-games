// Desktop harness: runs the real game + renderer headless and writes PPM frames.
#include <cstdio>
#include <cstdlib>
#include "../src/render.h"
using namespace nr;
static uint16_t fb[128 * 128];
static void save(const char *path) {
  FILE *f = fopen(path, "wb"); fprintf(f, "P6\n128 128\n255\n");
  for (int i = 0; i < 128 * 128; ++i) {
    uint16_t c = fb[i];
    unsigned char rgb3[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
    fwrite(rgb3, 1, 3, f);
  }
  fclose(f);
}
int main(int argc, char **argv) {
  const char *out = argc > 1 ? argv[1] : ".";
  static Game g; static Renderer r; gfx::Canvas c(fb);
  g.imuOK = true; g.best = 4210;
  const float dt = 1.0f / 60;
  struct Shot { float t; const char *name; } shots[] = {
    {1.0f, "calib"}, {2.0f, "title"}, {3.5f, "countdown"}, {9.0f, "play1"}, {14.0f, "play2"}, {20.0f, "play3"}, {27.0f, "play4"}, {35.0f, "play5"}, {45.0f, "play6"}};
  int si = 0; float t = 0; int frames = 0; long hits = 0, flips = 0;
  bool started = false;
  while (si < 9 && t < 400) {
    Input in;
    g.calibText = t < 1.5f ? "TILT >" : nullptr; g.calibSub = "ROLL IT TO THE RIGHT"; g.calibStep = 1; g.calibMeter = 0.6f;
    if (!started && t > 2.4f) { in.ok = true; started = true; }
    else if (g.state == PLAY) {
      in = g.autopilot();          // reuse the attract AI as a test pilot
      in.boost = in.boost || (fmodf(t, 6) < 1.0f);
      if (g.state == PLAY && g.air && g.trick == false && g.flips < 2 && g.vy > -200) in.ok = g.fromRamp;
      if (g.state == PLAY && in.ok && !g.air) {}
    } else if (g.state == RESULTS && g.stateT > 1) in.ok = true;
    g.update(dt, in);
    if (g.events & EV_HIT) hits++;
    if (g.events & EV_TRICK) flips++;
    t += dt; frames++;
    if (t >= shots[si].t) {
      r.draw(c, g);
      char p[512]; snprintf(p, sizeof p, "%s/after_%s.ppm", out, shots[si].name); save(p);
      printf("%-10s t=%5.1f state=%d score=%u speed=%.0f x=%.2f h=%.0f time=%.1f mult=%d energy=%.0f\n", shots[si].name, t, g.state, unsigned(g.score), g.speed, g.x, g.h, g.timeLeft, g.mult, g.energy);
      si++;
    } else if (frames % 3 == 0) r.draw(c, g);
  }
  printf("frames=%d hits=%ld tricks=%ld orbs=%d gems=%d chain=%d\n", frames, hits, flips, g.statOrbs, g.statGems, g.statBestChain);
}
