// NEON BREAKER: Breakout with power-ups, bomb bricks, combos and a SMASH
// return (press OK or flick just as the ball reaches the paddle).
#pragma once
#include "arcade.h"

namespace breaker {

using namespace arcade;

constexpr int BCOLS = 10, BROWS = 8, BW = 12, BH = 5, BX0 = 4, BY0 = 18;
constexpr float PADDLE_Y = 116, BALL_R = 2;
constexpr int MAX_BALLS = 3;

enum Brick : uint8_t { NONE, NORMAL, TOUGH, TOUGH_HIT, STEEL, BOMB };
enum Power : uint8_t { P_WIDE, P_MULTI, P_LASER, P_SLOW, P_LIFE, P_COUNT };
constexpr char POWER_CH[P_COUNT] = {'W', 'M', 'L', 'S', '+'};
constexpr uint16_t POWER_C[P_COUNT] = {rgb(0, 240, 255), rgb(255, 43, 214), rgb(255, 60, 60), rgb(120, 255, 120), rgb(255, 214, 64)};

struct Ball { bool on, stuck; float x, y, vx, vy; float tx[4], ty[4]; };
struct Capsule { bool on; float x, y; uint8_t type; };
struct Shot { bool on; float x, y; };

struct Breaker : Game {
  Fx fx;
  State st = TITLE; float stT = 0, clock = 0;
  uint8_t grid[BROWS][BCOLS];
  float flashB[BROWS][BCOLS];
  Ball balls[MAX_BALLS];
  Capsule caps[6];
  Shot shots[8];
  float px = 64, pvx = 0, pw = 22, wideT = 0, laserT = 0, slowT = 0, squash = 0;
  float baseSpeed = 78, smashArm = 0, pierceT = 0, bannerT = 0, laserCd = 0;
  int lives = 3, level = 1, score = 0, combo = 0, bestCombo = 0, bricksLeft = 0;

  const char *prefKey() const override { return "brkBest"; }
  bool atTitle() const override { return st == TITLE; }
  Breaker() { newGame(); }

  uint16_t rowColor(int r) const { return hue(0.92f - r * 0.085f + level * 0.13f); }

  // ---------------------------------------------------------------- levels
  void buildLevel() {
    int layout = (level - 1) % 6;
    for (int r = 0; r < BROWS; ++r)
      for (int c = 0; c < BCOLS; ++c) {
        uint8_t b = NONE;
        int mc = c < BCOLS / 2 ? c : BCOLS - 1 - c;            // mirrored column
        switch (layout) {
          case 0: b = r >= 1 && r < 6 ? NORMAL : NONE; break;                                    // stripes
          case 1: b = r < 7 && mc >= r - 2 ? NORMAL : NONE; if (b && r == 0) b = TOUGH; break;   // pyramid (inverted)
          case 2: b = ((r + c) & 1) && r < 7 ? NORMAL : NONE; if (b && r < 2) b = TOUGH; break;   // checker
          case 3: { int d = abs(r - 3) + abs(mc - 4); b = d <= 4 ? (d <= 1 ? TOUGH : NORMAL) : NONE; } break;  // diamond
          case 4: b = r < 7 ? NORMAL : NONE; if (r == 3 && (mc == 1 || mc == 3)) b = STEEL; if (r == 0) b = TOUGH; break;
          default: b = (fx.rnd() % 5) ? NORMAL : NONE; if (b && fx.rnd() % 5 == 0) b = TOUGH; if (r >= 7) b = NONE; break;
        }
        // sprinkle bombs, more tough bricks as levels rise
        if (b == NORMAL && fx.rnd() % 100 < 6) b = BOMB;
        if (b == NORMAL && fx.rnd() % 100 < level * 4) b = TOUGH;
        grid[r][c] = b; flashB[r][c] = 0;
      }
    countBricks();
    baseSpeed = fminf(122, 74 + level * 6);
  }
  void countBricks() {
    bricksLeft = 0;
    for (auto &row : grid) for (uint8_t b : row) if (b != NONE && b != STEEL) bricksLeft++;
  }

  void resetBall() {
    for (auto &b : balls) b.on = false;
    Ball &b = balls[0];
    b.on = true; b.stuck = true; b.x = px; b.y = PADDLE_Y - BALL_R - 1; b.vx = b.vy = 0;
    for (int i = 0; i < 4; ++i) { b.tx[i] = b.x; b.ty[i] = b.y; }
    for (auto &c : caps) c.on = false;
    for (auto &s : shots) s.on = false;
    wideT = laserT = slowT = pierceT = smashArm = 0;
  }
  void newGame() {
    fx.clear();
    lives = 3; level = 1; score = 0; combo = 0; bestCombo = 0; newBest = false;
    px = 64; pvx = 0; pw = 22;
    buildLevel(); resetBall();
  }
  void start() override { newGame(); st = PLAY; stT = 0; bannerT = 1.6f; }

  void launch(Ball &b) {
    b.stuck = false;
    float a = -1.57f + fx.frange(-0.35f, 0.35f) + pvx * 0.002f;
    b.vx = cosf(a) * baseSpeed; b.vy = sinf(a) * baseSpeed;
  }

  // ---------------------------------------------------------------- bricks
  void hitBrick(int r, int c, bool fromBomb = false) {
    uint8_t &b = grid[r][c];
    if (b == NONE) return;
    float cx = BX0 + c * BW + BW / 2.0f, cy = BY0 + r * BH + BH / 2.0f;
    if (b == STEEL && !fromBomb && pierceT <= 0) { flashB[r][c] = 1; fx.spawn(cx, cy, 0, -20, 0.2f, WHITE); return; }
    if (b == TOUGH) { b = TOUGH_HIT; flashB[r][c] = 1; score += 5 * level; return; }
    uint16_t col = b == BOMB ? rgb(255, 200, 40) : rowColor(r);
    bool bomb = b == BOMB;
    b = NONE;
    combo++; if (combo > bestCombo) bestCombo = combo;
    int mult = combo >= 4 ? combo / 2 : 1;
    score += 10 * level * mult;
    fx.burst(cx, cy, 10, col, 55, 0.45f, 120);
    fx.kick(0.8f); led(float(col >> 11) * 8, float((col >> 5) & 63) * 4, float(col & 31) * 8);
    if (combo >= 4 && combo % 2 == 0) { char t[12]; snprintf(t, sizeof t, "x%d", mult); fx.popup(t, col, 1, cx, cy - 6); }
    if (fx.rnd() % 100 < 13) for (auto &k : caps) if (!k.on) { k = {true, cx, cy, uint8_t(fx.rnd() % P_COUNT)}; break; }
    if (bomb) {
      fx.burst(cx, cy, 24, rgb(255, 160, 40), 90, 0.6f); fx.kick(4); fx.doFlash(rgb(255, 160, 40), 0.35f);
      for (int dr = -1; dr <= 1; ++dr) for (int dc = -1; dc <= 1; ++dc) {
        int rr = r + dr, cc = c + dc;
        if ((dr || dc) && rr >= 0 && rr < BROWS && cc >= 0 && cc < BCOLS && grid[rr][cc] != NONE) {
          if (grid[rr][cc] == TOUGH) grid[rr][cc] = TOUGH_HIT;
          hitBrick(rr, cc, true);
        }
      }
    }
    countBricks();
  }

  // Move a ball through the brick grid; returns after at most one bounce.
  void stepBall(Ball &b, float dt) {
    float nx = b.x + b.vx * dt, ny = b.y + b.vy * dt;
    // walls
    if (nx < BALL_R + 2) { nx = BALL_R + 2; b.vx = fabsf(b.vx); }
    if (nx > 126 - BALL_R) { nx = 126 - BALL_R; b.vx = -fabsf(b.vx); }
    if (ny < BY0 - 6 + BALL_R) { ny = BY0 - 6 + BALL_R; b.vy = fabsf(b.vy); }
    // bricks
    int c = int((nx - BX0) / BW), r = int((ny - BY0) / BH);
    if (nx >= BX0 && c >= 0 && c < BCOLS && ny >= BY0 && r >= 0 && r < BROWS && grid[r][c] != NONE) {
      bool steel = grid[r][c] == STEEL;
      hitBrick(r, c);
      if (pierceT <= 0 || steel) {
        int pc = int((b.x - BX0) / BW), pr = int((b.y - BY0) / BH);
        if (pr != r || b.y < BY0) b.vy = -b.vy; else if (pc != c) b.vx = -b.vx; else b.vy = -b.vy;
        nx = b.x; ny = b.y;
      }
    }
    // paddle
    float half = pw / 2;
    if (b.vy > 0 && ny + BALL_R >= PADDLE_Y && b.y + BALL_R <= PADDLE_Y + 2 && nx > px - half - 2 && nx < px + half + 2) {
      float off = clampf((nx - px) / (half + 2), -1, 1);
      // never send it straight up: a dead-centre hit still leaves at ~15 degrees,
      // so the ball can't settle into a vertical loop through a cleared column
      if (fabsf(off) < 0.25f) off = (off != 0 ? (off > 0 ? 1 : -1) : (b.vx >= 0 ? 1 : -1)) * 0.25f;
      float spd = sqrtf(b.vx * b.vx + b.vy * b.vy);
      spd = fminf(fmaxf(spd, baseSpeed) + 1.5f, baseSpeed * 1.5f);
      float a = -1.5708f + off * 1.05f + clampf(pvx * 0.0015f, -0.25f, 0.25f);
      if (smashArm > 0) {
        spd *= 1.35f; pierceT = 0.9f; smashArm = 0;
        fx.popup("SMASH!", WHITE, 2, 64, 70); fx.kick(4); fx.doFlash(WHITE, 0.4f); led(255, 255, 255);
        fx.burst(nx, PADDLE_Y, 16, WHITE, 90, 0.4f);
      }
      b.vx = cosf(a) * spd; b.vy = sinf(a) * spd;
      ny = PADDLE_Y - BALL_R;
      squash = 1; combo = 0;
      for (int i = 0; i < 5; ++i) fx.spawn(nx, PADDLE_Y, fx.frange(-40, 40), fx.frange(-50, -10), 0.25f, rgb(0, 240, 255), 80);
    }
    b.x = nx; b.y = ny;
  }

  void applyPower(uint8_t t) {
    const char *names[P_COUNT] = {"WIDE", "MULTIBALL", "LASER", "SLOW", "1UP"};
    fx.popup(names[t], POWER_C[t], 1, px, PADDLE_Y - 14);
    led(float(POWER_C[t] >> 11) * 8, float((POWER_C[t] >> 5) & 63) * 4, float(POWER_C[t] & 31) * 8);
    switch (t) {
      case P_WIDE: wideT = 15; break;
      case P_LASER: laserT = 12; break;
      case P_SLOW: slowT = 10; break;
      case P_LIFE: if (lives < 5) lives++; break;
      case P_MULTI: {
        Ball *src = nullptr;
        for (auto &b : balls) if (b.on && !b.stuck) { src = &b; break; }
        if (!src) break;
        Ball copy = *src;
        for (auto &b : balls) if (!b.on) {
          b = copy; float a = atan2f(copy.vy, copy.vx) + fx.frange(-0.6f, 0.6f), s = sqrtf(copy.vx * copy.vx + copy.vy * copy.vy);
          b.vx = cosf(a) * s; b.vy = -fabsf(sinf(a) * s);
        }
      } break;
    }
  }

  float aiInput(bool &fire) {
    // track the lowest descending ball; aim slightly off-centre to angle shots
    fire = false;
    const Ball *t = nullptr;
    for (auto &b : balls) if (b.on && (!t || b.y > t->y)) t = &b;
    if (!t) return 0;
    if (t->stuck) { fire = stT > 1.0f; return 0; }
    // hit the ball off-centre so it heads for the bricks that are left
    float sum = 0; int n = 0;
    for (int r = 0; r < BROWS; ++r) for (int c = 0; c < BCOLS; ++c) if (grid[r][c] != NONE && grid[r][c] != STEEL) { sum += BX0 + c * BW + BW / 2.0f; n++; }
    float aim = n ? sum / n : 64;
    float side = aim > t->x ? -1 : 1;
    float target = t->x + side * pw * 0.3f;
    if (laserT > 0) fire = true;
    float d = target - px;
    return fabsf(d) < 2 ? 0 : clampf(d / 12, -1, 1);
  }

  // ---------------------------------------------------------------- tick
  void update(float dt, const Pad &p) override {
    clock += dt; stT += dt;
    fx.update(dt);
    for (auto &row : flashB) for (float &f : row) f = f > 0 ? f - dt * 6 : 0;
    if (st == PAUSED) { if (p.ok && stT > 0.2f) { st = PLAY; stT = 0; } if (p.quit) { st = TITLE; newGame(); } return; }
    if (st == RESULTS) {
      if (stT > 0.7f && p.ok) start();
      else if (stT > 0.7f && p.menuTap) { st = TITLE; newGame(); }
      return;
    }
    if (st == OVER) { if (stT > 1.3f) { st = RESULTS; stT = 0; } return; }
    if (st == PLAY && p.quit) { st = PAUSED; stT = 0; return; }

    bool fire; float steer;
    if (st == TITLE) steer = aiInput(fire);
    else { steer = p.steer(); fire = p.ok || p.flick; }

    // paddle: eased velocity, wider when the power is on
    pvx += (steer * 150 - pvx) * fminf(1, dt * 16);
    float targetW = wideT > 0 ? 34 : 22;
    pw += (targetW - pw) * fminf(1, dt * 8);
    px = clampf(px + pvx * dt, pw / 2 + 2, 126 - pw / 2);
    squash = squash > 0 ? squash - dt * 6 : 0;
    wideT = wideT > 0 ? wideT - dt : 0; laserT = laserT > 0 ? laserT - dt : 0;
    slowT = slowT > 0 ? slowT - dt : 0; pierceT = pierceT > 0 ? pierceT - dt : 0;
    smashArm = smashArm > 0 ? smashArm - dt : 0; bannerT = bannerT > 0 ? bannerT - dt : 0;
    laserCd -= dt;

    // OK: launch a stuck ball, fire lasers, or arm a SMASH when a ball is close
    if (fire) {
      bool launched = false;
      for (auto &b : balls) if (b.on && b.stuck) { launch(b); launched = true; }
      if (!launched) {
        for (auto &b : balls) if (b.on && b.vy > 0 && b.y > PADDLE_Y - 22) smashArm = 0.3f;
        if (laserT > 0 && laserCd <= 0) {
          laserCd = 0.18f;
          for (int s = -1; s <= 1; s += 2) for (auto &sh : shots) if (!sh.on) { sh = {true, px + s * (pw / 2 - 2), PADDLE_Y - 2}; break; }
        }
      }
    }

    float bdt = dt * (slowT > 0 ? 0.65f : 1);
    int alive = 0;
    for (auto &b : balls) {
      if (!b.on) continue;
      for (int i = 3; i > 0; --i) { b.tx[i] = b.tx[i - 1]; b.ty[i] = b.ty[i - 1]; }
      b.tx[0] = b.x; b.ty[0] = b.y;
      if (b.stuck) { b.x = px; b.y = PADDLE_Y - BALL_R - 1; alive++; continue; }
      stepBall(b, bdt * 0.5f); stepBall(b, bdt * 0.5f);   // two substeps: no tunnelling
      if (b.y > 132) b.on = false; else alive++;
    }
    for (auto &sh : shots) {
      if (!sh.on) continue;
      sh.y -= 220 * dt;
      int c = int((sh.x - BX0) / BW), r = int((sh.y - BY0) / BH);
      if (sh.y < BY0 - 6) sh.on = false;
      else if (c >= 0 && c < BCOLS && r >= 0 && r < BROWS && sh.y >= BY0 && grid[r][c] != NONE) { hitBrick(r, c); sh.on = false; }
    }
    for (auto &k : caps) {
      if (!k.on) continue;
      k.y += 34 * dt;
      if (k.y > PADDLE_Y - 3 && k.y < PADDLE_Y + 4 && fabsf(k.x - px) < pw / 2 + 4) { k.on = false; if (st == PLAY) applyPower(k.type); }
      if (k.y > 132) k.on = false;
    }

    if (alive == 0) {
      if (st == TITLE) { newGame(); return; }
      lives--;
      fx.kick(5); fx.doFlash(rgb(255, 30, 60), 0.6f); led(255, 0, 30);
      if (lives <= 0) { submit(uint32_t(score)); st = OVER; stT = 0; return; }
      fx.popup("BALL LOST", rgb(255, 80, 90), 1, 64, 80);
      resetBall();
    }
    if (bricksLeft == 0) {                       // level clear
      if (st == PLAY) { score += 100 * level; fx.popup("CLEAR!", rgb(60, 255, 170), 2, 64, 60); }
      for (int i = 0; i < 5; ++i) fx.burst(fx.frange(20, 108), fx.frange(30, 70), 14, hue(fx.frand()), 70, 0.8f, 60);
      fx.doFlash(WHITE, 0.4f); led(200, 255, 200);
      level++; buildLevel(); resetBall(); bannerT = 1.6f;
      if (st == TITLE && level > 3) newGame();
    }
    ar = 0; ag = 20; ab = 40;
    if (pierceT > 0) { ar = 120; ag = 120; ab = 120; }
  }

  // ---------------------------------------------------------------- draw
  void draw(Canvas &c) override {
    int ox = int(fx.sx), oy = int(fx.sy);
    // background: deep grid drifting slowly
    c.fillRect(0, 0, 128, 128, rgb(6, 3, 16));
    int scroll = int(clock * 6) % 8;
    for (int y = scroll; y < 128; y += 8) c.hline(0, 127, y, rgb(16, 8, 34));
    for (int x = 0; x < 128; x += 8) c.vline(x, 0, 127, rgb(14, 7, 30));
    // arena frame
    uint16_t frame = hue(level * 0.13f + 0.5f, 0.9f);
    c.hline(1 + ox, 126 + ox, BY0 - 7 + oy, frame);
    c.vline(1 + ox, BY0 - 7 + oy, 127, frame);
    c.vline(126 + ox, BY0 - 7 + oy, 127, frame);
    // bricks
    for (int r = 0; r < BROWS; ++r)
      for (int col = 0; col < BCOLS; ++col) {
        uint8_t b = grid[r][col];
        if (b == NONE) continue;
        int x = BX0 + col * BW + ox, y = BY0 + r * BH + oy;
        uint16_t base = rowColor(r);
        switch (b) {
          case STEEL: base = rgb(150, 150, 170); break;
          case BOMB: base = rgb(255, 190, 40); break;
          case TOUGH_HIT: base = gfx::dim(base, 150); break;
          default: break;
        }
        c.fillRect(x, y, BW - 1, BH - 1, gfx::dim(base, 170));
        c.hline(x, x + BW - 2, y, mix(base, WHITE, 90));
        c.hline(x, x + BW - 2, y + BH - 2, gfx::dim(base, 90));
        if (b == TOUGH) c.rect(x, y, BW - 1, BH - 1, WHITE);
        if (b == TOUGH_HIT) c.pixel(x + 5, y + 2, WHITE);
        if (b == STEEL) { c.pixel(x + 1, y + 1, WHITE); c.pixel(x + BW - 3, y + 1, WHITE); }
        if (b == BOMB && (int(clock * 6) & 1)) c.fillRect(x + 4, y + 1, 3, 2, rgb(255, 60, 30));
        if (flashB[r][col] > 0) c.fillRectMix(x, y, BW - 1, BH - 1, WHITE, int(flashB[r][col] * 255));
      }
    // capsules
    for (const auto &k : caps) {
      if (!k.on) continue;
      int x = int(k.x) + ox, y = int(k.y) + oy;
      uint16_t col = POWER_C[k.type];
      c.glow(x, y, 6, gfx::dim(col, 90));
      c.fillRect(x - 5, y - 3, 11, 7, gfx::dim(col, 150));
      c.rect(x - 5, y - 3, 11, 7, col);
      char ch[2] = {POWER_CH[k.type], 0};
      c.text(x - 2, y - 3, ch, WHITE, 1);
    }
    // lasers
    for (const auto &sh : shots) if (sh.on) { c.vline(int(sh.x) + ox, int(sh.y) - 4 + oy, int(sh.y) + oy, rgb(255, 80, 80)); c.pixel(int(sh.x) + ox, int(sh.y) - 4 + oy, WHITE); }
    // balls with trails
    for (const auto &b : balls) {
      if (!b.on) continue;
      uint16_t bc = pierceT > 0 ? rgb(255, 255, 255) : rgb(0, 240, 255);
      for (int i = 3; i >= 0; --i) c.fillCircle(int(b.tx[i]) + ox, int(b.ty[i]) + oy, 1, gfx::dim(bc, 50 + (3 - i) * 30));
      c.glow(int(b.x) + ox, int(b.y) + oy, pierceT > 0 ? 9 : 6, gfx::dim(bc, 120));
      c.fillCircle(int(b.x) + ox, int(b.y) + oy, int(BALL_R), WHITE);
    }
    // paddle
    {
      int half = int(pw / 2), y = int(PADDLE_Y) + oy + int(squash * 1.5f);
      int x0 = int(px) - half + ox, x1 = int(px) + half + ox;
      uint16_t pc = laserT > 0 ? rgb(255, 80, 80) : rgb(255, 43, 214);
      c.hlineAdd(x0 - 2, x1 + 2, y + 4, rgb(60, 10, 50));
      c.fillRect(x0, y, x1 - x0 + 1, 4 - int(squash), pc);
      c.hline(x0 + 1, x1 - 1, y, mix(pc, WHITE, 140));
      c.fillRect(x0, y, 2, 4, rgb(0, 240, 255)); c.fillRect(x1 - 1, y, 2, 4, rgb(0, 240, 255));
      if (smashArm > 0) c.glow(int(px) + ox, y, half + 4, rgb(80, 80, 80));
    }
    fx.drawParticles(c, ox, oy);
    fx.drawFlash(c);
    char buf[24];
    if (st != TITLE) {
      snprintf(buf, sizeof buf, "%d", score);
      c.textOutlined(3, 2, buf, WHITE, INK, 1);
      snprintf(buf, sizeof buf, "L%d", level);
      c.textCenteredOutlined(64, 2, buf, frame, INK, 1);
      for (int i = 0; i < lives && i < 5; ++i) c.fillCircle(122 - i * 6, 5, 2, rgb(0, 240, 255));
      if (combo >= 4) { snprintf(buf, sizeof buf, "COMBO %d", combo); c.textCenteredOutlined(64, 104, buf, rgb(255, 214, 64), INK, 1); }
      if (bannerT > 0 && st == PLAY) { snprintf(buf, sizeof buf, "LEVEL %d", level); c.textCenteredOutlined(64, 70, buf, frame, INK, 2); }
      bool stuck = false; for (auto &b : balls) if (b.on && b.stuck) stuck = true;
      if (stuck && st == PLAY && bannerT <= 0 && int(clock * 2.5f) % 2) c.textCenteredOutlined(64, 92, "OK LAUNCH", WHITE, INK, 1);
      fx.drawPopups(c, 0, 0);
    }
    if (st == PAUSED) pauseScreen(c, frame);
    if (st == RESULTS) {
      char s[16], l1[24], l2[24];
      snprintf(s, sizeof s, "%d", score);
      snprintf(l1, sizeof l1, "LEVEL  %d", level);
      snprintf(l2, sizeof l2, "COMBO  %d", bestCombo);
      const char *lines[2] = {l1, l2};
      resultsScreen(c, "GAME OVER", frame, s, best, newBest, nullptr, lines, 2, clock, stT);
    }
  }
};

}  // namespace breaker
