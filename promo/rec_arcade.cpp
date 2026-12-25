// Records NEON ARCADE gameplay: 128x128 RGB565 frames, 20 a second. Usage: rec OUTDIR [every]
#include <cstdio>
#include <string>
#include "../games/arcade/src/render.h"
#include "../games/arcade/src/hop_render.h"
#include "../games/arcade/src/stack.h"
#include "../games/arcade/src/orbit.h"
#include "../games/arcade/src/drop.h"
#include "../games/arcade/src/breaker.h"
#include "../games/arcade/src/pinball.h"
static int every = 3;   // keep every 3rd frame (20 a second); 1 keeps all 60
static uint16_t fb[128 * 128]; static std::string out; static const float dt = 1 / 60.f;
template <class F, class D> static void rec(const char *n, float secs, F step, D draw) {
  FILE *f = fopen((out + "/" + n + ".raw").c_str(), "wb");
  for (int i = 0; i < secs * 60; ++i) { step(i * dt); if (i % every == 0) { draw(); fwrite(fb, 2, 128 * 128, f); } }
  fclose(f);
}
int main(int n, char **v) {
  out = v[1]; if (n > 2) every = std::stoi(v[2]); gfx::Canvas c(fb);
  { static nr::Game g; static nr::Renderer r; g.imuOK = true; g.best = 4210; bool go = false;
    rec("run", 45, [&](float t) { nr::Input in; if (!go && t > .5f) { in.ok = true; go = true; } else if (g.state == nr::PLAY) { in = g.autopilot(); in.boost = in.boost || fmodf(t, 6) < 1; if (g.air && !g.trick && g.flips < 2 && g.vy > -200) in.ok = g.fromRamp; } g.update(dt, in); }, [&] { r.draw(c, g); }); }
  { static hop::Game g; static hop::Renderer r; g.start(); rec("hop", 40, [&](float) { g.autopilot(dt); g.update(dt, hop::NONE, false, false, false, false); if (g.state == hop::RESULTS && g.stateT > 1) g.start(); }, [&] { r.draw(c, g); }); }
  { static stack::Stack g; g.start(); float e = 3; rec("stack", 40, [&](float) { arcade::Pad p; if (g.st == arcade::PLAY && fabsf(g.mx - g.L[g.n - 1].x) < e) { p.ok = true; e = g.fx.frange(.4f, 4); } g.update(dt, p); }, [&] { g.draw(c); }); }
  { static orbit::Orbit g; g.start(); rec("orbit", 40, [&](float t) { arcade::Pad p; p.tilt = g.aiSteer(); p.okDown = int(t) % 9 == 0; g.update(dt, p); }, [&] { g.draw(c); }); }
  { static drop::Drop g; g.start(); rec("drop", 40, [&](float t) { arcade::Pad p; bool f, j; p.tilt = g.aiSteer(f, j); p.okDown = f; p.ok = f && int(t * 10) % 3 == 0; g.update(dt, p); }, [&] { g.draw(c); }); }
  { static breaker::Breaker g; g.start(); rec("breaker", 40, [&](float t) { arcade::Pad p; bool f; p.tilt = g.aiInput(f); p.ok = f && int(t * 60) % 20 == 0; g.update(dt, p); }, [&] { g.draw(c); }); }
  { static pinball::Pinball g; g.start(); float h = 0; rec("pinball", 40, [&](float) { arcade::Pad p; bool L, R, n; g.aiInput(L, R, n); p.leftDown = L; p.rightDown = R; if (g.held) { h += dt; p.okDown = h < .6f; if (!p.okDown) h = 0; } g.update(dt, p); }, [&] { g.draw(c); }); }
}
