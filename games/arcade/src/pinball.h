// NEON PINBALL: climb an endless pinball tower. Each floor is a table; the
// exit holes in its ceiling line up with the drain of the floor above, so a
// good shot sends the ball up between the next floor's flippers. Floors widen
// as you climb and later branch into twin chambers. Every 5th floor is a
// checkpoint: below it, a drain costs a ball.
#pragma once
#include "arcade.h"

namespace pinball {

using namespace arcade;

constexpr float FH = 150;            // floor height
constexpr float BALL_R = 2.5f;           // ball radius
constexpr float FL = 18;             // flipper length
constexpr float HOLE = 18;           // exit / drain opening
constexpr float REST = 0.55f, UPA = -0.5f;
constexpr float MAX_SPEED = 400;
constexpr int MAXSEG = 40, MAXBUMP = 8, RINGF = 6, MAXPLAN = 400, SUB = 8;

enum SegKind : uint8_t { WALL, KICKER };
struct Seg { float x1, y1, x2, y2; uint8_t kind; float flash; };
struct Bumper { float x, y, r, flash; };
struct Roll { float x, y; bool lit; };
struct Flipper { float px, py, th, tx, ty, ptx, pty; int side; };   // side -1 left, +1 right
struct Plan { float cx, W; uint8_t K; };

struct Floor {
  int idx = -999;
  float cx = 64, W = 116, xl = 0, xr = 0, yb = 0, yt = 0;
  Seg seg[MAXSEG]; int ns = 0;
  Bumper b[MAXBUMP]; int nb = 0;
  Roll roll[3]; int nroll = 0;
  Flipper fl[4]; int nf = 0;
  float exitX[2]; int ne = 0;
  float drainX[2]; int nd = 0;
  bool pillar = false;
  uint16_t col = 0;
};

struct Ball { float x, y, vx, vy; float tx[6], ty[6]; };

struct Pinball : Game {
  Fx fx;
  State st = TITLE; float stT = 0, clock = 0;
  Plan plans[MAXPLAN]; int nplans = 0, branchLeft = 0;
  Floor floors[RINGF];
  Ball ball;
  bool held = true; float power = 0; bool charging = false;
  int balls = 3, score = 0, maxFloor = 0, base = 0, charges = 1, bumperHits = 0;
  float camX = 0, camY = -128, boostT = 0, tiltT = 0, nudgeWin = 0; int nudges = 0;
  float aiHoldL = 0, aiHoldR = 0, aiWait = 1;
  float stillT = 0;
  int gateFloor = -1, pendingGate = -1; float gateT = 0;   // ball saver across a floor's drain

  // gentle on the first floors, full weight by floor 15
  float gravity() const { return lerpf(165, 250, clampf(maxFloor / 15.0f, 0, 1)); }
  bool lDown = false, rDown = false;

  const char *prefKey() const override { return "pinBest"; }
  bool atTitle() const override { return st == TITLE; }
  Pinball() { newGame(); }

  // ---------------------------------------------------------------- tower plan
  void genPlans() {
    plans[0] = {64, 116, 1}; nplans = 1; branchLeft = 0;
    while (nplans < MAXPLAN) {
      int i = nplans;
      const Plan &pv = plans[i - 1];
      float W = i < 4 ? 116 : fminf(184, 116 + (i - 4) * 4.0f);
      uint8_t K = 1;
      if (branchLeft > 0) { K = 2; branchLeft--; }
      else if (i >= 8 && W >= 152 && pv.K == 1 && fx.frand() < 0.35f) { K = 2; branchLeft = 1 + int(fx.rnd() % 2); }
      float cx = pv.cx;
      if (K == 1 && pv.K == 1 && i > 1) cx = clampf(cx + fx.frange(-14, 14), 24, 104);
      plans[nplans++] = {cx, W, K};
    }
  }
  static int nDrains(const Plan &p) { return p.K; }
  static float drainAt(const Plan &p, int k) { return p.K == 1 ? p.cx : p.cx + (k ? 1 : -1) * p.W / 4; }

  // ---------------------------------------------------------------- floor build
  void addSeg(Floor &F, float x1, float y1, float x2, float y2, uint8_t kind = WALL) {
    if (F.ns < MAXSEG) F.seg[F.ns++] = {x1, y1, x2, y2, kind, 0};
  }
  void flipperTip(Flipper &f) const {
    float dx = cosf(f.th) * (f.side < 0 ? 1 : -1), dy = sinf(f.th);
    f.tx = f.px + dx * FL; f.ty = f.py + dy * FL;
  }
  void addInlane(Floor &F, float ax, float ay, float bx, float by, bool left, bool kicker) {
    addSeg(F, ax, ay, bx, by);
    if (!kicker) return;
    float dx = bx - ax, dy = by - ay, len = sqrtf(dx * dx + dy * dy);
    float nx = left ? dy / len : -dy / len, ny = left ? -dx / len : dx / len;   // normal into the chamber
    if (ny > 0) { nx = -nx; ny = -ny; }
    // A closed slingshot triangle that starts right on the side wall: kicker
    // face down to a back wall onto the inlane. No gap behind it and no pocket
    // between it and the wall for the ball to settle in.
    float k1 = 0.66f;
    float k1x = ax + dx * k1 + nx * 6, k1y = ay + dy * k1 + ny * 6;
    addSeg(F, ax, ay - 7, k1x, k1y, KICKER);
    addSeg(F, k1x, k1y, ax + dx * (k1 + 0.05f), ay + dy * (k1 + 0.05f));
  }
  void build(Floor &F, int i) {
    const Plan &P = plans[i], &N = plans[i + 1 < MAXPLAN ? i + 1 : i];
    F.idx = i; F.cx = P.cx; F.W = P.W;
    F.xl = P.cx - P.W / 2; F.xr = P.cx + P.W / 2;
    F.yb = -i * FH; F.yt = F.yb - FH;
    F.ns = F.nb = F.nroll = F.nf = 0;
    F.nd = nDrains(P); for (int k = 0; k < F.nd; ++k) F.drainX[k] = drainAt(P, k);
    F.ne = nDrains(N); for (int k = 0; k < F.ne; ++k) F.exitX[k] = drainAt(N, k);
    F.pillar = P.K == 2 && N.K == 2;
    F.col = hue(i * 0.11f + 0.55f);
    float xl = F.xl, xr = F.xr, yb = F.yb, yt = F.yt;
    // side walls and top corner deflectors
    addSeg(F, xl, yt, xl, yb - 46); addSeg(F, xr, yt, xr, yb - 46);
    addSeg(F, xl, yt + 12, xl + 12, yt); addSeg(F, xr, yt + 12, xr - 12, yt);
    // ceiling with exit holes (they line up with the next floor's drains)
    float start = xl;
    for (int k = 0; k < F.ne; ++k) { addSeg(F, start, yt, F.exitX[k] - HOLE / 2, yt); start = F.exitX[k] + HOLE / 2; }
    addSeg(F, start, yt, xr, yt);
    // flippers, inlanes, slingshots and drain channels
    for (int k = 0; k < F.nd; ++k) {
      float d = F.drainX[k];
      float lx = d - 22, rx = d + 22, py = yb - 20;
      Flipper L = {lx, py, REST, 0, 0, 0, 0, -1}, R = {rx, py, REST, 0, 0, 0, 0, 1};
      flipperTip(L); flipperTip(R); L.ptx = L.tx; L.pty = L.ty; R.ptx = R.tx; R.pty = R.ty;
      F.fl[F.nf++] = L; F.fl[F.nf++] = R;
      addSeg(F, lx, py + 2, d - HOLE / 2, yb); addSeg(F, rx, py + 2, d + HOLE / 2, yb);
      bool outerL = k == 0, outerR = k == F.nd - 1;
      if (outerL) addInlane(F, xl, yb - 46, lx - 1, py - 2, true, true);
      else addInlane(F, F.cx, yb - 52, lx - 1, py - 2, true, false);
      if (outerR) addInlane(F, xr, yb - 46, rx + 1, py - 2, false, true);
      else addInlane(F, F.cx, yb - 52, rx + 1, py - 2, false, false);
    }
    if (F.pillar) addSeg(F, F.cx, yt, F.cx, yb - 52);
    // bumpers per chamber, kept clear of the exit columns
    int chambers = F.pillar ? 2 : 1;
    for (int ch = 0; ch < chambers; ++ch) {
      float a = F.pillar ? (ch ? F.cx : xl) : xl, b = F.pillar ? (ch ? xr : F.cx) : xr;
      int want = 2 + int(fx.rnd() % 2) + (b - a > 140 ? 1 : 0);
      for (int tries = 0; tries < 40 && want > 0 && F.nb < MAXBUMP; ++tries) {
        float x = fx.frange(a + 14, b - 14), y = fx.frange(yt + 36, yb - 76), r = fx.frange(4.5f, 6.5f);
        bool ok = true;
        for (int k = 0; k < F.ne; ++k) if (fabsf(x - F.exitX[k]) < 11) ok = false;
        for (int j = 0; j < F.nb; ++j) { float dx = x - F.b[j].x, dy = y - F.b[j].y; if (dx * dx + dy * dy < 20 * 20) ok = false; }
        if (ok) { F.b[F.nb++] = {x, y, r, 0}; want--; }
      }
    }
    // a row of three rollover lights near the top: light them all for a boost
    float a = xl + 18, b = xr - 42;
    for (int tries = 0; tries < 10; ++tries) {
      float x0 = fx.frange(a, fmaxf(a, b));
      bool ok = true;
      for (int k = 0; k < F.ne; ++k) if (F.exitX[k] > x0 - 8 && F.exitX[k] < x0 + 32) ok = false;
      if (F.pillar && F.cx > x0 - 6 && F.cx < x0 + 30) ok = false;
      if (ok) { for (int j = 0; j < 3; ++j) F.roll[j] = {x0 + j * 12, yt + 22, false}; F.nroll = 3; break; }
    }
  }
  Floor &floorAt(int i) {
    if (i < 0) i = 0;
    if (i > MAXPLAN - 2) i = MAXPLAN - 2;
    Floor &F = floors[i % RINGF];
    if (F.idx != i) build(F, i);
    return F;
  }
  int floorOf(float y) const { return int(floorf(-y / FH)); }

  // ---------------------------------------------------------------- flow
  void holdBall() {
    Floor &F = floorAt(base);
    held = true; power = 0; charging = false;
    ball.x = F.drainX[0]; ball.y = F.yb - 36; ball.vx = ball.vy = 0;
    for (int i = 0; i < 6; ++i) { ball.tx[i] = ball.x; ball.ty[i] = ball.y; }
  }
  void newGame() {
    fx.clear();
    genPlans();
    for (auto &F : floors) F.idx = -999;
    balls = 3; score = 0; maxFloor = 0; base = 0; charges = 1; bumperHits = 0;
    boostT = tiltT = nudgeWin = 0; nudges = 0; newBest = false;
    holdBall();
    camX = ball.x - 64; camY = ball.y - 80;
  }
  void start() override { newGame(); st = PLAY; stT = 0; fx.popup("CLIMB THE TOWER", WHITE, 1, 64, 30); }

  void addCharge(const char *why) {
    if (charges < 3) charges++;
    char b[20]; snprintf(b, sizeof b, "%s +BOOST", why);
    fx.popup(b, rgb(255, 214, 64), 1, 64, 40);
    led(255, 200, 0);
  }
  void launch() {
    float a = fx.frange(-0.45f, 0.45f);
    float sp = lerpf(200, 320, power);
    ball.vx = sinf(a) * sp; ball.vy = -cosf(a) * sp;
    held = false; charging = false; power = 0;
    gateFloor = base; gateT = 4;
    fx.kick(1.5f); led(0, 200, 255);
    for (int i = 0; i < 8; ++i) fx.spawn(ball.x, ball.y + 3, fx.frange(-40, 40), fx.frange(10, 60), 0.3f, rgb(0, 240, 255));
  }
  void boost() {
    float sp = sqrtf(ball.vx * ball.vx + ball.vy * ball.vy);
    float ux = sp > 20 ? ball.vx / sp : 0, uy = sp > 20 ? ball.vy / sp : -1;
    ball.vx += ux * 170; ball.vy += uy * 170;
    charges--; boostT = 0.5f;
    fx.popup("BOOST!", rgb(255, 160, 40), 1, 64, 50); fx.kick(2); fx.doFlash(rgb(255, 160, 40), 0.3f); led(255, 120, 0);
    for (int i = 0; i < 14; ++i) fx.spawn(ball.x, ball.y, -ux * fx.frange(40, 120) + fx.frange(-20, 20), -uy * fx.frange(40, 120) + fx.frange(-20, 20), 0.4f, rgb(255, 160, 40));
  }
  void nudge() {
    if (tiltT > 0 || held) return;
    nudges++; nudgeWin = 6;
    if (nudges > 3) { tiltT = 3; nudges = 0; fx.popup("TILT!", rgb(255, 40, 60), 2, 64, 50); fx.doFlash(rgb(255, 40, 60), 0.5f); led(255, 0, 0); return; }
    ball.vx += fx.frange(-45, 45); ball.vy -= 55;
    fx.kick(3); fx.popup("NUDGE", rgb(150, 140, 200), 1, 64, 60);
  }
  void loseBall() {
    fx.kick(5); fx.doFlash(rgb(255, 30, 60), 0.6f); led(255, 0, 30);
    if (st == TITLE) { newGame(); return; }
    balls--;
    if (balls <= 0) { submit(uint32_t(score)); st = OVER; stT = 0; return; }
    fx.popup("DRAIN", rgb(255, 80, 90), 2, 64, 50);
    holdBall();
  }
  void reachFloor(int f) {
    maxFloor = f;
    score += 500 * f;
    char b[20]; snprintf(b, sizeof b, "FLOOR %d", f);
    fx.popup(b, floorAt(f).col, 2, 64, 36);
    fx.doFlash(floorAt(f).col, 0.35f); led(0, 255, 160);
    if (f % 5 == 0) { base = f; fx.popup("CHECKPOINT", WHITE, 1, 64, 54); addCharge("CHECKPOINT"); }
    if (f % 10 == 0 && balls < 5) { balls++; fx.popup("EXTRA BALL", rgb(60, 255, 170), 1, 64, 66); }
  }

  // ---------------------------------------------------------------- physics
  // Ball against a capsule (A..B with radius rs) whose points move at
  // (vax..vbx) linearly along it. Returns the impact speed, or -1 if no contact.
  float capsule(float ax, float ay, float bx, float by, float rs, float e, float vbx = 0, float vby = 0) {
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    float t = l2 > 0 ? clampf(((ball.x - ax) * dx + (ball.y - ay) * dy) / l2, 0, 1) : 0;
    float px = ax + dx * t, py = ay + dy * t;
    float ox = ball.x - px, oy = ball.y - py, d2 = ox * ox + oy * oy, md = BALL_R + rs;
    if (d2 >= md * md || d2 < 1e-6f) return -1;
    float d = sqrtf(d2), nx = ox / d, ny = oy / d;
    ball.x += nx * (md - d); ball.y += ny * (md - d);
    float svx = vbx * t, svy = vby * t;              // surface velocity (flippers move fastest at the tip)
    float rvx = ball.vx - svx, rvy = ball.vy - svy, vn = rvx * nx + rvy * ny;
    if (vn >= 0) return 0;
    ball.vx -= (1 + e) * vn * nx; ball.vy -= (1 + e) * vn * ny;
    // a little rolling friction along the surface
    float tx = -ny, ty = nx, vt = (ball.vx - svx) * tx + (ball.vy - svy) * ty;
    ball.vx -= vt * tx * 0.02f; ball.vy -= vt * ty * 0.02f;
    return -vn;
  }

  void collideFloor(Floor &F, float h) {
    for (int i = 0; i < F.ns; ++i) {
      Seg &s = F.seg[i];
      float hit = capsule(s.x1, s.y1, s.x2, s.y2, s.kind == KICKER ? 1.4f : 1.0f, s.kind == KICKER ? 0.6f : 0.4f);
      if (hit > 0 && s.kind == KICKER && hit > 30) {
        float dx = s.x2 - s.x1, dy = s.y2 - s.y1, len = sqrtf(dx * dx + dy * dy);
        float nx = -dy / len, ny = dx / len;
        if (nx * (ball.x - s.x1) + ny * (ball.y - s.y1) < 0) { nx = -nx; ny = -ny; }
        ball.vx += nx * 95; ball.vy += ny * 95;
        s.flash = 1; score += 10; fx.kick(1); led(255, 0, 200);
        for (int k = 0; k < 5; ++k) fx.spawn(ball.x, ball.y, nx * 60 + fx.frange(-30, 30), ny * 60 + fx.frange(-30, 30), 0.25f, rgb(255, 43, 214));
      }
    }
    for (int i = 0; i < F.nf; ++i) {
      Flipper &f = F.fl[i];
      // one-way: solid from the playfield side, open from below so a ball
      // rising through the drain from the floor underneath isn't knocked back
      float dx = f.tx - f.px, dy = f.ty - f.py;
      float above = f.side * (dx * (ball.y - f.py) - dy * (ball.x - f.px)) / FL;
      if (above < -1) continue;
      float vtx = (f.tx - f.ptx) / h, vty = (f.ty - f.pty) / h;
      capsule(f.px, f.py, f.tx, f.ty, 2.2f, 0.25f, vtx, vty);
    }
    if (F.idx == gateFloor && gateT > 0)
      for (int k = 0; k < F.nd; ++k) {   // a shallow V so a saved ball rolls onto a flipper
        float d = F.drainX[k];
        capsule(d - 12, F.yb - 7, d, F.yb - 10, 1, 0.3f);
        capsule(d, F.yb - 10, d + 12, F.yb - 7, 1, 0.3f);
      }
    for (int i = 0; i < F.nb; ++i) {
      Bumper &b = F.b[i];
      float ox = ball.x - b.x, oy = ball.y - b.y, d2 = ox * ox + oy * oy, md = b.r + BALL_R;
      if (d2 >= md * md || d2 < 1e-6f) continue;
      float d = sqrtf(d2), nx = ox / d, ny = oy / d;
      ball.x = b.x + nx * md; ball.y = b.y + ny * md;
      float vn = ball.vx * nx + ball.vy * ny;
      if (vn < 0) { ball.vx -= 2 * vn * nx; ball.vy -= 2 * vn * ny; }
      float out = ball.vx * nx + ball.vy * ny;
      if (out < 150) { ball.vx += nx * (150 - out); ball.vy += ny * (150 - out); }
      if (b.flash < 0.5f) {
        b.flash = 1; score += 50; bumperHits++;
        fx.kick(1.5f); led(0, 240, 255);
        fx.burst(b.x + nx * b.r, b.y + ny * b.r, 8, F.col, 60, 0.3f);
        if (bumperHits % 12 == 0) addCharge("BUMPERS");
      }
    }
    for (int i = 0; i < F.nroll; ++i) {
      Roll &r = F.roll[i];
      if (r.lit) continue;
      float ox = ball.x - r.x, oy = ball.y - r.y;
      if (ox * ox + oy * oy < 25) {
        r.lit = true; score += 100; led(255, 214, 64);
        bool all = true; for (int j = 0; j < F.nroll; ++j) all = all && F.roll[j].lit;
        if (all) { addCharge("LIGHTS"); score += 500; for (int j = 0; j < F.nroll; ++j) F.roll[j].lit = false; }
      }
    }
  }

  void updateFlippers(float dt, bool L, bool R) {
    for (auto &F : floors) {
      if (F.idx < 0) continue;
      for (int i = 0; i < F.nf; ++i) {
        Flipper &f = F.fl[i];
        bool up = tiltT <= 0 && (f.side < 0 ? L : R);
        float target = up ? UPA : REST;
        float rate = up ? 20 : 12;
        f.ptx = f.tx; f.pty = f.ty;
        if (f.th > target) f.th = fmaxf(target, f.th - rate * dt); else f.th = fminf(target, f.th + rate * dt);
        flipperTip(f);
      }
    }
  }

  void aiInput(bool &L, bool &R, bool &launchNow) {
    launchNow = false;
    if (held) { aiWait -= 1 / 60.0f; if (aiWait <= 0) { launchNow = true; aiWait = 1.2f; power = fx.frange(0.4f, 1); } }
    L = aiHoldL > 0; R = aiHoldR > 0;
    aiHoldL -= 1 / 60.0f; aiHoldR -= 1 / 60.0f;
    if (ball.vy <= 0) return;
    Floor &F = floorAt(floorOf(ball.y));
    for (int i = 0; i < F.nf; ++i) {
      const Flipper &f = F.fl[i];
      float mx = (f.px + f.tx) / 2, my = (f.py + f.ty) / 2;
      float dx = ball.x - mx, dy = ball.y - my;
      if (dx * dx + dy * dy < 13 * 13 && ball.y < f.py + 4) { if (f.side < 0) aiHoldL = 0.18f; else aiHoldR = 0.18f; }
    }
  }

  // ---------------------------------------------------------------- tick
  void update(float dt, const Pad &p) override {
    clock += dt; stT += dt;
    fx.update(dt);
    if (st == PAUSED) { if (p.ok && stT > 0.2f) { st = PLAY; stT = 0; } if (p.quit) { st = TITLE; newGame(); } return; }
    if (st == RESULTS) {
      if (stT > 0.7f && p.ok) start();
      else if (stT > 0.7f && p.menuTap) { st = TITLE; newGame(); }
      return;
    }
    if (st == OVER) { if (stT > 1.4f) { st = RESULTS; stT = 0; } return; }

    bool L, R, launchNow = false;
    if (st == TITLE) aiInput(L, R, launchNow);
    else {
      // Holding both flippers traps the ball, so L+R must not pause here: hold OK instead.
      L = p.leftDown; R = p.rightDown;
      if (held) {
        // hold OK to charge the launch, release to fire
        if (p.okDown) { charging = true; power = fminf(1, power + dt * 1.2f); }
        else if (charging) launchNow = true;
      } else {
        if (p.ok && charges > 0) boost();
        if (p.okLong) { st = PAUSED; stT = 0; return; }
      }
      if (p.flick || p.flickBack) nudge();
    }
    lDown = L; rDown = R;
    tiltT = tiltT > 0 ? tiltT - dt : 0;
    nudgeWin = nudgeWin > 0 ? nudgeWin - dt : 0; if (nudgeWin <= 0) nudges = 0;
    boostT = boostT > 0 ? boostT - dt : 0;

    float h = dt / SUB;
    for (int s = 0; s < SUB; ++s) {
      updateFlippers(h, L, R);
      if (held) continue;
      ball.vy += gravity() * h;
      int fBefore = floorOf(ball.y);
      ball.x += ball.vx * h; ball.y += ball.vy * h;
      int f = floorOf(ball.y);
      if (f > fBefore) {
        // lift ring: passing up through a hole gives the ball enough speed to
        // clear the next floor's flippers, and arms that floor's ball saver
        if (ball.vy > -190) ball.vy = -190;
        Floor &N = floorAt(f);
        float d = N.drainX[0];
        for (int k = 1; k < N.nd; ++k) if (fabsf(N.drainX[k] - ball.x) < fabsf(d - ball.x)) d = N.drainX[k];
        ball.vx = clampf((d - ball.x) * 4, -60, 60);   // steer through the middle of the flipper gap
        pendingGate = f;
        for (int k = 0; k < 10; ++k) { float a = k * 0.628f; fx.spawn(ball.x + cosf(a) * 6, -f * FH, cosf(a) * 30, sinf(a) * 10 - 40, 0.35f, rgb(255, 214, 64)); }
        led(255, 200, 0);
      }
      for (int k = f - 1; k <= f + 1; ++k) if (k >= 0) collideFloor(floorAt(k), h);
      float sp = sqrtf(ball.vx * ball.vx + ball.vy * ball.vy), cap = lerpf(330, MAX_SPEED, clampf(maxFloor / 15.0f, 0, 1));
      if (sp > cap) { ball.vx *= cap / sp; ball.vy *= cap / sp; }
    }
    if (held) {
      Floor &F = floorAt(base);
      ball.x = F.drainX[0]; ball.y = F.yb - 36 + sinf(clock * 4) * 1.5f;
      if (launchNow) launch();
    }
    for (int i = 5; i > 0; --i) { ball.tx[i] = ball.tx[i - 1]; ball.ty[i] = ball.ty[i - 1]; }
    ball.tx[0] = ball.x; ball.ty[0] = ball.y;
    for (auto &F : floors) { for (int i = 0; i < F.ns; ++i) F.seg[i].flash = fmaxf(0, F.seg[i].flash - dt * 5); for (int i = 0; i < F.nb; ++i) F.b[i].flash = fmaxf(0, F.b[i].flash - dt * 4); }

    gateT = gateT > 0 ? gateT - dt : 0;
    if (pendingGate >= 0 && !held && ball.y < floorAt(pendingGate).yb - 22) { gateFloor = pendingGate; gateT = 4; pendingGate = -1; }
    if (!held) {
      int f = floorOf(ball.y);
      if (f > maxFloor) reachFloor(f);
      if (ball.y > floorAt(base).yb + 6) { loseBall(); return; }
      // un-stick a ball that has come to rest somewhere odd
      float sp = fabsf(ball.vx) + fabsf(ball.vy);
      stillT = sp < 8 ? stillT + dt : 0;
      if (stillT > 2.5f) { ball.vy = -120; ball.vx = fx.frange(-60, 60); stillT = 0; }
    }
    if (st == TITLE && maxFloor >= 12) newGame();

    // camera: lead in the direction of travel; pan sideways on wide floors
    Floor &F = floorAt(floorOf(ball.y));
    float ty = ball.y + (ball.vy > 0 ? 18 : -12) - 64;
    camY += (ty - camY) * fminf(1, dt * 6);
    float tx = F.W > 120 ? clampf(ball.x - 64, F.xl - 6, F.xr + 6 - 128) : F.cx - 64;
    camX += (tx - camX) * fminf(1, dt * 5);
    uint16_t c = F.col;
    ar = float(c >> 11) * 1.2f; ag = float((c >> 5) & 63) * 0.6f; ab = float(c & 31) * 1.2f;
    if (boostT > 0) { ar = 255; ag = 120; ab = 0; }
  }

  // ---------------------------------------------------------------- draw
  void neonLine(Canvas &c, float x1, float y1, float x2, float y2, uint16_t col) {
    int a = int(x1 - camX), b = int(y1 - camY), d = int(x2 - camX), e = int(y2 - camY);
    c.line(a, b + 1, d, e + 1, dim(col, 70), true);
    c.line(a, b, d, e, col);
  }
  void drawFloor(Canvas &c, Floor &F, int ox, int oy) {
    float sx0 = F.xl - camX + ox, sy0 = F.yt - camY + oy;
    // playfield tint and a big faint floor number
    int y0 = int(sy0), y1 = int(F.yb - camY) + oy;
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < 128; ++y) c.hline(int(sx0), int(F.xr - camX) + ox, y, mix(rgb(6, 3, 16), dim(F.col, 40), (y - y0) * 256 / (y1 - y0 + 1)));
    char num[8]; snprintf(num, sizeof num, "%d", F.idx);
    c.textCentered(int(F.cx - camX) + ox, int(F.yt + FH * 0.45f - camY) + oy, num, dim(F.col, 45), 4);
    float saveX = camX, saveY = camY; camX -= ox; camY -= oy;
    for (int i = 0; i < F.ns; ++i) {
      const Seg &s = F.seg[i];
      uint16_t col = s.kind == KICKER ? mix(rgb(255, 43, 214), WHITE, int(s.flash * 255)) : F.col;
      neonLine(c, s.x1, s.y1, s.x2, s.y2, col);
      if (s.kind == KICKER) neonLine(c, s.x1, s.y1 + 1, s.x2, s.y2 + 1, col);
    }
    // exit arrows pulse upward
    for (int k = 0; k < F.ne; ++k) {
      int x = int(F.exitX[k] - camX), y = int(F.yt - camY) + 10 - int(fmodf(clock * 10, 6));
      c.fillTri(x, y - 3, x - 3, y + 1, x + 3, y + 1, rgb(255, 214, 64));
      c.glow(x, int(F.yt - camY), 7, rgb(60, 50, 0));
    }
    for (int i = 0; i < F.nb; ++i) {
      const Bumper &b = F.b[i];
      int x = int(b.x - camX), y = int(b.y - camY), r = int(b.r + b.flash * 2);
      c.glow(x, y, r + 5, dim(F.col, 70 + int(b.flash * 150)));
      c.fillCircle(x, y, r, b.flash > 0.3f ? WHITE : dim(F.col, 90));
      c.fillCircle(x, y, r - 2, b.flash > 0.3f ? F.col : rgb(20, 10, 40));
      c.pixel(x - 1, y - 1, WHITE);
    }
    for (int i = 0; i < F.nroll; ++i) {
      const Roll &r = F.roll[i];
      int x = int(r.x - camX), y = int(r.y - camY);
      uint16_t col = r.lit ? rgb(255, 214, 64) : rgb(70, 60, 30);
      c.fillTri(x, y - 3, x - 3, y, x + 3, y, col); c.fillTri(x - 3, y, x + 3, y, x, y + 3, col);
      if (r.lit) c.glow(x, y, 6, rgb(90, 70, 0));
    }
    for (int i = 0; i < F.nf; ++i) {
      const Flipper &f = F.fl[i];
      float dx = f.tx - f.px, dy = f.ty - f.py, len = sqrtf(dx * dx + dy * dy), nx = -dy / len, ny = dx / len;
      float ax = f.px - camX, ay = f.py - camY, bx = f.tx - camX, by = f.ty - camY;
      bool up = f.th < REST - 0.05f;
      uint16_t col = tiltT > 0 ? rgb(90, 90, 100) : (up ? WHITE : rgb(150, 230, 255));
      c.fillTri(ax + nx * 2.5f, ay + ny * 2.5f, ax - nx * 2.5f, ay - ny * 2.5f, bx + nx * 1.2f, by + ny * 1.2f, col);
      c.fillTri(ax - nx * 2.5f, ay - ny * 2.5f, bx - nx * 1.2f, by - ny * 1.2f, bx + nx * 1.2f, by + ny * 1.2f, col);
      c.fillCircle(int(ax), int(ay), 2, rgb(0, 240, 255));
      if (up) c.glow(int((ax + bx) / 2), int((ay + by) / 2), 8, rgb(30, 50, 60));
    }
    // ball saver gate (blinks in its last second) and the lift ring under each exit
    if (F.idx == gateFloor && gateT > 0 && (gateT > 1 || int(clock * 10) & 1))
      for (int k = 0; k < F.nd; ++k) {
        int x = int(F.drainX[k] - camX), y = int(F.yb - camY);
        c.line(x - 12, y - 7, x, y - 10, rgb(0, 240, 255)); c.line(x, y - 10, x + 12, y - 7, rgb(0, 240, 255));
        c.glow(x, y - 9, 9, rgb(0, 50, 60));
      }
    for (int k = 0; k < F.ne; ++k) {
      int x = int(F.exitX[k] - camX), y = int(F.yt - camY);
      c.hlineAdd(x - int(HOLE / 2) + 1, x + int(HOLE / 2) - 1, y, dim(rgb(255, 214, 64), 120 + int(80 * sinf(clock * 6))));
    }
    // base floor: the drain is a hazard, mark it red
    if (F.idx == base) for (int k = 0; k < F.nd; ++k) {
      int x = int(F.drainX[k] - camX), y = int(F.yb - camY);
      c.hlineAdd(x - 8, x + 8, y - 1, rgb(200, 0, 40));
      c.glow(x, y, 8, rgb(100, 0, 20));
    }
    camX = saveX; camY = saveY;
  }

  void draw(Canvas &c) override {
    int ox = int(fx.sx), oy = int(fx.sy);
    c.fillRect(0, 0, 128, 128, rgb(4, 2, 10));
    for (int y = int(fmodf(-camY * 0.3f, 16)); y < 128; y += 16) c.hline(0, 127, y, rgb(10, 6, 22));
    int f = floorOf(camY + 64);
    for (int k = f + 1; k >= f - 1; --k) if (k >= 0) drawFloor(c, floorAt(k), ox, oy);
    // ball: trail, glow, chrome
    uint16_t trail = boostT > 0 ? rgb(255, 160, 40) : rgb(0, 200, 255);
    for (int i = 5; i >= 1; --i) c.fillCircle(int(ball.tx[i] - camX) + ox, int(ball.ty[i] - camY) + oy, 1, dim(trail, 40 + (5 - i) * 30));
    int bx = int(ball.x - camX) + ox, by = int(ball.y - camY) + oy;
    c.glow(bx, by, boostT > 0 ? 10 : 6, dim(trail, 110));
    c.fillCircle(bx, by, 2, rgb(200, 200, 220));
    c.pixel(bx - 1, by - 1, WHITE);
    fx.drawParticles(c, -camX + ox, -camY + oy);
    fx.drawFlash(c);
    char buf[24];
    if (st != TITLE) {
      snprintf(buf, sizeof buf, "F%d", floorOf(ball.y) < 0 ? 0 : floorOf(ball.y));
      c.textOutlined(3, 2, buf, WHITE, INK, 2);
      snprintf(buf, sizeof buf, "%d", score);
      c.textOutlined(125 - Canvas::textWidth(buf, 1), 2, buf, WHITE, INK, 1);
      for (int i = 0; i < balls - (held ? 1 : 0) && i < 5; ++i) c.fillCircle(122 - i * 6, 14, 2, rgb(200, 200, 220));
      for (int i = 0; i < 3; ++i) {           // boost charges as lightning pips
        uint16_t col = i < charges ? rgb(255, 160, 40) : rgb(50, 30, 20);
        int x = 4 + i * 8, y = 117;
        c.fillTri(x + 3, y, x, y + 5, x + 3, y + 5, col); c.fillTri(x + 2, y + 4, x + 5, y + 4, x + 2, y + 9, col);
      }
      if (held) {
        c.fillRect(44, 122, 40, 3, rgb(30, 30, 50));
        c.fillRect(44, 122, int(40 * power), 3, rgb(0, 240, 255));
        if (!charging && int(clock * 2.5f) % 2) c.textCenteredOutlined(64, 108, "HOLD OK, RELEASE", WHITE, INK, 1);
      }
      if (tiltT > 0 && int(clock * 6) % 2) c.textCenteredOutlined(64, 60, "TILT", rgb(255, 40, 60), INK, 2);
      fx.drawPopups(c, 0, 0);
    }
    if (st == PAUSED) pauseScreen(c, rgb(0, 240, 255));
    if (st == RESULTS) {
      char s[16], l1[24], l2[24];
      snprintf(s, sizeof s, "%d", score);
      snprintf(l1, sizeof l1, "HIGHEST FLOOR %d", maxFloor);
      snprintf(l2, sizeof l2, "BUMPERS %d", bumperHits);
      const char *lines[2] = {l1, l2};
      resultsScreen(c, "GAME OVER", rgb(0, 240, 255), s, best, newBest, nullptr, lines, 2, clock, stT);
    }
  }
};

}  // namespace pinball
