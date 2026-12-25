// Desktop harness for NEON STACK, ORBIT and SKY DROP plus their menu cards.
#include <cstdio>
#include "../src/stack.h"
#include "../src/orbit.h"
#include "../src/drop.h"
#include "../src/breaker.h"
#include "../src/pinball.h"
#include "../src/menu.h"
static uint16_t fb[128 * 128];
static const char *outDir;
static void save(const char *name) {
  char path[512]; snprintf(path, sizeof path, "%s/arc_%s.ppm", outDir, name);
  FILE *f = fopen(path, "wb"); fprintf(f, "P6\n128 128\n255\n");
  for (int i = 0; i < 128 * 128; ++i) { uint16_t c = fb[i]; unsigned char p[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)}; fwrite(p, 1, 3, f); }
  fclose(f);
}
int main(int argc, char **argv) {
  outDir = argc > 1 ? argv[1] : ".";
  gfx::Canvas c(fb);
  const float dt = 1 / 60.f;
  static stack::Stack st; static orbit::Orbit orb; static drop::Drop dr; static menu::Menu m;
  arcade::Game *games[3] = {&st, &orb, &dr};
  const char *names[3] = {"stack", "orbit", "drop"};
  // menu cards over each attract mode
  for (int g = 0; g < 3; ++g) {
    m.sel = menu::STACK + g; m.selT = 1;
    for (int i = 0; i < 150; ++i) { games[g]->update(dt, arcade::Pad()); m.update(dt); }
    games[g]->draw(c); m.draw(c, "BEST 42", true, true, true);
    char n[32]; snprintf(n, sizeof n, "menu_%s", names[g]); save(n);
  }
  // STACK: a slightly sloppy player
  st.start(); float t = 0; int shot = 0; float err = 3;
  while (t < 400) {
    arcade::Pad p;
    if (st.st == arcade::PLAY && fabsf(st.mx - st.L[st.n - 1].x) < err) { p.ok = true; err = st.fx.frange(0.5f, 9); }
    st.update(dt, p); t += dt;
    if ((shot == 0 && st.n > 8) || (shot == 1 && st.n > 14 && st.landT > 0.5f) || (shot == 2 && st.st == arcade::RESULTS && st.stT > 1)) {
      st.draw(c); char n[32]; snprintf(n, sizeof n, "stack%d", shot); save(n); shot++;
    }
    if (shot == 3) break;
  }
  printf("stack: layers=%d score=%d perfectRun=%d\n", st.n - 1, st.score, st.bestRun);
  // ORBIT: steered by its own attract pilot
  orb.start(); t = 0; shot = 0;
  while (t < 120) {
    arcade::Pad p; p.tilt = orb.aiSteer(); p.okDown = (int(t) % 9) == 0;
    orb.update(dt, p); t += dt;
    if ((shot == 0 && orb.t > 5) || (shot == 1 && orb.t > 14) || (shot == 2 && orb.t > 24) || (shot < 3 && orb.st == arcade::RESULTS && orb.stT > 1)) {
      orb.draw(c); char n[32]; snprintf(n, sizeof n, "orbit%d", shot); save(n); shot++;
    }
    if (orb.st == arcade::RESULTS && orb.stT > 1.2f) { orb.draw(c); save("orbit_results"); break; }
  }
  printf("orbit: survived %.2fs level %d\n", orb.t, orb.level);
  // SKY DROP: its pilot steers and shoots
  dr.start(); t = 0; shot = 0;
  while (t < 120) {
    arcade::Pad p; bool f, j; p.tilt = dr.aiSteer(f, j); p.okDown = f; p.ok = f && (int(t * 10) % 3 == 0);
    dr.update(dt, p); t += dt;
    if ((shot == 0 && t > 3) || (shot == 1 && t > 9) || (shot == 2 && t > 16)) {
      dr.draw(c); char n[32]; snprintf(n, sizeof n, "drop%d", shot); save(n); shot++;
    }
    if (dr.st == arcade::RESULTS && dr.stT > 1) { dr.draw(c); save("drop_results"); break; }
  }
  printf("drop: depth=%d gems=%d hp=%d state=%d t=%.1f\n", dr.depth(), dr.gems, dr.hp, dr.st, t);
  // NEON BREAKER: menu card, then its pilot plays with SMASH presses
  static breaker::Breaker bk;
  m.sel = menu::BREAK; m.selT = 1;
  for (int i = 0; i < 150; ++i) { bk.update(dt, arcade::Pad()); m.update(dt); }
  bk.draw(c); m.draw(c, "BEST 42", true, true, true); save("menu_breaker");
  bk.start(); t = 0; shot = 0;
  while (t < 240) {
    arcade::Pad p; bool f; p.tilt = bk.aiInput(f); p.ok = f && (int(t * 60) % 20 == 0);
    for (auto &b : bk.balls) if (b.on && b.vy > 0 && b.y > breaker::PADDLE_Y - 14 && (int(t) % 3 == 0)) p.ok = true;
    bk.update(dt, p); t += dt;
    if ((shot == 0 && t > 4) || (shot == 1 && t > 20) || (shot == 2 && t > 45)) { bk.draw(c); char n[32]; snprintf(n, sizeof n, "breaker%d", shot); save(n); shot++; }
    if (bk.st == arcade::RESULTS && bk.stT > 1) { bk.draw(c); save("breaker_results"); break; }
  }
  printf("breaker: level=%d score=%d lives=%d bestCombo=%d t=%.1f\n", bk.level, bk.score, bk.lives, bk.bestCombo, t);
  // NEON PINBALL: the attract pilot flips and launches; we capture a few frames
  static pinball::Pinball pb;
  m.sel = menu::PINBALL; m.selT = 1;
  for (int i = 0; i < 150; ++i) { pb.update(dt, arcade::Pad()); m.update(dt); }
  pb.draw(c); m.draw(c, "BEST 42", true, true, true); save("menu_pinball");
  // play: pilot inputs fed through the pad; charge-and-release launches
  pb.start(); t = 0; shot = 0; int launches = 0; float holdOk = 0;
  while (t < 300) {
    arcade::Pad p; bool L, R, ln;
    pb.aiInput(L, R, ln);
    p.leftDown = L; p.rightDown = R;
    if (pb.held) { holdOk += dt; p.okDown = holdOk < 0.6f; if (!p.okDown) holdOk = 0, launches++; }
    else if (pb.charges > 0 && pb.ball.vy < -150 && (int(t * 10) % 37 == 0)) p.ok = true;
    pb.update(dt, p); t += dt;
    if ((shot == 0 && t > 2) || (shot == 1 && pb.maxFloor >= 3) || (shot == 2 && pb.maxFloor >= 9) || (shot == 3 && pb.maxFloor >= 14)) {
      pb.draw(c); char n[32]; snprintf(n, sizeof n, "pinball%d", shot); save(n); shot++;
    }
    if (pb.st == arcade::RESULTS && pb.stT > 1) { pb.draw(c); save("pinball_results"); break; }
  }
  printf("pinball: maxFloor=%d score=%d balls=%d launches=%d t=%.1f\n", pb.maxFloor, pb.score, pb.balls, launches, t);
}
