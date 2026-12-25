// SKY DROP: fall down an endless shaft (Downwell style). OK jumps on the
// ground and fires gunboots in the air: shots break blocks, kill enemies and
// slow your fall. Stomps refill ammo; kills without landing build a combo.
#pragma once
#include "arcade.h"

namespace drop {

using namespace arcade;

constexpr int TS = 8, COLS = 16, RING = 40;
constexpr int PW = 6, PH = 8;                 // player box
constexpr float GRAV = 640, MAX_FALL = 210, MOVE = 72, JUMP = 215;
constexpr int MAX_AMMO = 8;

enum Tile : uint8_t { T_EMPTY, T_WALL, T_LEDGE, T_CRUMBLE, T_GEMBLOCK };
enum EType : uint8_t { BLOB, SPIKE, BAT };

constexpr uint16_t BG = rgb(6, 4, 10);
constexpr uint16_t FG = rgb(232, 230, 240);
constexpr uint16_t RED = rgb(255, 34, 60);
constexpr uint16_t DARKRED = rgb(120, 10, 30);

struct Row { int r = -999; uint8_t t[COLS]; };
struct Enemy { uint8_t type; bool on; float x, y, vx, vy, anim; int hp; };
struct Bullet { bool on; float x, y; };
struct Gem { bool on; float x, y, vx, vy, life; };

struct Drop : Game {
  Fx fx;
  State st = TITLE; float stT = 0, clock = 0;
  Row rows[RING]; int genRow = 0;
  float px = 0, py = 0, vx = 0, vy = 0; bool grounded = false; int facing = 1;
  int ammo = MAX_AMMO, hp = 4, gems = 0, combo = 0, bestCombo = 0;
  float invuln = 0, fireCd = 0, camY = 0, hitstop = 0, muzzle = 0, squash = 0, startY = 0;
  Enemy en[16]; Bullet bu[10]; Gem gm[28];
  float aiTarget = 64, aiT = 0;

  const char *prefKey() const override { return "drpBest"; }
  bool atTitle() const override { return st == TITLE; }
  Drop() { reset(); }

  int depth() const { return int((py - startY) / TS / 2); }   // "metres"
  int score() const { return depth() + gems; }

  // ---------------------------------------------------------------- level
  Row &row(int r) { ensure(r); return rows[((r % RING) + RING) % RING]; }
  const Row &rowC(int r) const { return rows[((r % RING) + RING) % RING]; }
  uint8_t tileAt(int col, int r) { if (col < 0 || col >= COLS) return T_WALL; return row(r).t[col]; }
  bool solid(uint8_t t) const { return t != T_EMPTY; }
  bool solidPx(float x, float y) { return solid(tileAt(int(floorf(x / TS)), int(floorf(y / TS)))); }

  void ensure(int upTo) { while (genRow <= upTo) gen(genRow++); }
  void spawnEnemy(uint8_t type, float x, float y) {
    for (auto &e : en) if (!e.on) { e = {type, true, x, y, type == BAT ? 0.f : (fx.rnd() & 1 ? 18.f : -18.f), 0, fx.frand() * 6, type == BAT ? 1 : 2}; return; }
  }
  void gen(int r) {
    Row &R = rows[((r % RING) + RING) % RING];
    R.r = r;
    for (int c = 0; c < COLS; ++c) R.t[c] = (c == 0 || c == COLS - 1) ? T_WALL : T_EMPTY;
    if (r == 6) { for (int c = 5; c <= 10; ++c) R.t[c] = T_LEDGE; return; }   // the starting perch
    if (r < 12) return;
    float d = clampf((r - 12) / 600.0f, 0, 1);
    float roll = fx.frand();
    if (roll < 0.22f) {                                   // a ledge, wall-attached or floating
      int len = 2 + int(fx.rnd() % 4);
      int side = int(fx.rnd() % 3);
      int c0 = side == 0 ? 1 : (side == 1 ? COLS - 1 - len : 2 + int(fx.rnd() % (COLS - 4 - len)));
      bool crumbly = fx.frand() < 0.3f;
      for (int c = c0; c < c0 + len; ++c) R.t[c] = crumbly ? T_CRUMBLE : T_LEDGE;
      if (fx.frand() < 0.35f + 0.3f * d) {
        float ex = (c0 + len / 2.0f) * TS, ey = r * TS - 7;
        spawnEnemy(fx.frand() < 0.25f + 0.35f * d ? SPIKE : BLOB, ex, ey);
      }
    } else if (roll < 0.30f) {                            // loose blocks
      int c = 2 + int(fx.rnd() % (COLS - 4));
      R.t[c] = fx.frand() < 0.25f ? T_GEMBLOCK : T_CRUMBLE;
      if (fx.frand() < 0.4f) R.t[c + 1] = T_CRUMBLE;
    } else if (roll < 0.30f + 0.06f + 0.08f * d) {        // bats in open air
      spawnEnemy(BAT, (2 + fx.rnd() % (COLS - 4)) * TS, r * TS);
    }
  }

  // ---------------------------------------------------------------- flow
  void reset() {
    fx.clear();
    for (auto &R : rows) R.r = -999;
    for (auto &e : en) e.on = false;
    for (auto &b : bu) b.on = false;
    for (auto &g : gm) g.on = false;
    genRow = 0;
    px = 64 - PW / 2; py = 6 * TS - PH; vx = vy = 0; grounded = true;
    startY = py; camY = py - 40;
    ammo = MAX_AMMO; hp = 4; gems = 0; combo = 0; bestCombo = 0; invuln = 0; fireCd = 0; hitstop = 0;
    newBest = false;
    ensure(int(camY / TS) + 20);
  }
  void start() override { reset(); st = PLAY; stT = 0; fx.popup("DOWN!", RED, 2, 64, 30); }

  void spawnGems(float x, float y, int n) {
    for (int i = 0; i < n; ++i)
      for (auto &g : gm) if (!g.on) { g = {true, x, y, fx.frange(-50, 50), fx.frange(-120, -40), 8}; break; }
  }
  void kill(Enemy &e, bool stomp) {
    e.on = false;
    fx.burst(e.x, e.y, 14, e.type == SPIKE ? RED : FG, 60, 0.5f, 80);
    spawnGems(e.x, e.y, e.type == SPIKE ? 4 : 2);
    if (!grounded) { combo++; if (combo > bestCombo) bestCombo = combo; if (combo >= 2) { char b[12]; snprintf(b, sizeof b, "x%d", combo); fx.popup(b, RED, 2, e.x, e.y - camY - 10); } }
    hitstop = 0.05f; fx.kick(stomp ? 2.5f : 1.5f); led(255, 40, 60);
  }
  void hurt(float fromX) {
    if (invuln > 0) return;
    hp--; invuln = 1.3f; vy = -140; vx = (px + PW / 2 > fromX ? 1 : -1) * 90;
    fx.kick(5); fx.doFlash(RED, 0.6f); led(255, 0, 0); hitstop = 0.08f;
    if (hp <= 0) {
      fx.burst(px + PW / 2, py + PH / 2, 30, FG, 90, 0.9f, 100);
      fx.burst(px + PW / 2, py + PH / 2, 20, RED, 70, 0.7f, 100);
      if (st == PLAY) submit(uint32_t(score()));
      st = OVER; stT = 0;
    }
  }
  void breakTile(int col, int r) {
    uint8_t &t = row(r).t[col];
    float x = col * TS + TS / 2.0f, y = r * TS + TS / 2.0f;
    if (t == T_GEMBLOCK) spawnGems(x, y, 5);
    t = T_EMPTY;
    for (int i = 0; i < 8; ++i) fx.spawn(x + fx.frange(-3, 3), y + fx.frange(-3, 3), fx.frange(-50, 50), fx.frange(-80, 0), 0.5f, FG, 300, 2);
  }

  // ---------------------------------------------------------------- physics
  void moveX(float dx) {
    px += dx;
    int r0 = int(floorf(py / TS)), r1 = int(floorf((py + PH - 1) / TS));
    for (int r = r0; r <= r1; ++r) {
      if (dx > 0) { int c = int(floorf((px + PW - 1) / TS)); if (solid(tileAt(c, r))) { px = c * TS - PW; vx = 0; } }
      if (dx < 0) { int c = int(floorf(px / TS)); if (solid(tileAt(c, r))) { px = (c + 1) * TS; vx = 0; } }
    }
  }
  void moveY(float dy) {
    py += dy;
    int c0 = int(floorf(px / TS)), c1 = int(floorf((px + PW - 1) / TS));
    bool landed = false;
    for (int c = c0; c <= c1; ++c) {
      if (dy > 0) { int r = int(floorf((py + PH - 1) / TS)); if (solid(tileAt(c, r))) { py = r * TS - PH; landed = true; } }
      if (dy < 0) { int r = int(floorf(py / TS)); if (solid(tileAt(c, r))) { py = (r + 1) * TS; vy = 0; } }
    }
    if (landed) {
      if (!grounded && vy > 120) { squash = 1; fx.kick(1); for (int i = 0; i < 5; ++i) fx.spawn(px + PW / 2, py + PH, fx.frange(-40, 40), fx.frange(-30, -5), 0.3f, FG, 60); }
      vy = 0;
      if (!grounded) {
        if (combo >= 3) { int bonus = combo * 2; gems += bonus; char b[32]; snprintf(b, sizeof b, "COMBO %d +%d", combo, bonus); fx.popup(b, RED, 1, 64, 30); led(255, 60, 120); }
        combo = 0;
      }
      grounded = true; ammo = MAX_AMMO;
    }
  }

  float aiSteer(bool &fire, bool &jump) {
    fire = jump = false;
    aiT -= 1 / 60.0f;
    int r = int((py + PH) / TS);
    if (aiT <= 0) {
      // aim for an opening in the row under our feet with the most open
      // space below it, preferring ones that are close
      int bestC = 7, bestScore = -999;
      for (int c = 1; c < COLS - 1; ++c) {
        if (solid(tileAt(c, r)) || solid(tileAt(c, r - 1))) continue;
        int sc = 0;
        for (int k = 1; k <= 6; ++k) if (!solid(tileAt(c, r + k))) sc++;
        sc -= abs(c * TS - int(px)) / 16;
        if (sc > bestScore) { bestScore = sc; bestC = c; }
      }
      aiTarget = bestC * TS + 1; aiT = 0.25f;
    }
    for (auto &e : en) if (e.on && e.y > py && e.y - py < 50 && fabsf(e.x - (px + PW / 2)) < 8) fire = true;
    float d = aiTarget - px;
    return fabsf(d) < 2 ? 0 : (d > 0 ? 1 : -1);
  }

  void update(float dt, const Pad &p) override {
    clock += dt; stT += dt;
    fx.update(dt);
    if (st == PAUSED) { if (p.ok && stT > 0.2f) { st = PLAY; stT = 0; } if (p.quit) { st = TITLE; reset(); } return; }
    if (st == RESULTS) {
      if (stT > 0.7f && p.ok) start();
      else if (stT > 0.7f && p.menuTap) { st = TITLE; reset(); }
      return;
    }
    if (st == OVER) { if (stT > 1.4f) { st = RESULTS; stT = 0; } return; }
    if (st == PLAY && p.quit) { st = PAUSED; stT = 0; return; }
    if (hitstop > 0) { hitstop -= dt; return; }

    bool fireEdge, fireHeld, jump;
    float steer;
    if (st == TITLE) { bool f, j; steer = aiSteer(f, j); fireEdge = f; fireHeld = f; jump = j; }
    else { steer = p.steer(); fireEdge = p.ok || p.flick; fireHeld = p.okDown; jump = p.ok || p.flick; }

    // horizontal with quick acceleration
    vx += (steer * MOVE - vx) * fminf(1, dt * 14);
    if (steer > 0.2f) facing = 1; else if (steer < -0.2f) facing = -1;
    // jump on the ground, gunboots in the air
    if (grounded && jump) { vy = -JUMP; grounded = false; squash = -0.6f; fireCd = 0.15f; }
    else if (!grounded && ammo > 0 && fireCd <= 0 && (fireEdge || fireHeld)) {
      for (auto &b : bu) if (!b.on) { b = {true, px + PW / 2.0f, py + PH}; break; }
      ammo--; fireCd = 0.11f; muzzle = 1;
      vy = fminf(vy, 25) - 45;                       // recoil: hovers if you keep firing
      fx.kick(0.8f); led(255, 60, 60);
      fx.spawn(px + PW / 2, py + PH + 2, fx.frange(-30, 30), 20, 0.15f, RED);
    }
    fireCd -= dt; muzzle = muzzle > 0 ? muzzle - dt * 12 : 0;
    vy = fminf(MAX_FALL, vy + GRAV * dt);
    grounded = false;
    moveX(vx * dt);
    moveY(vy * dt);
    if (!grounded) {
      // stay "grounded" if standing exactly on a tile (moveY only lands when moving)
      if (solidPx(px + 1, py + PH) || solidPx(px + PW - 2, py + PH)) { if (vy >= 0) grounded = true; }
    }
    squash *= expf(-dt * 10);
    invuln = invuln > 0 ? invuln - dt : 0;

    // bullets
    for (auto &b : bu) {
      if (!b.on) continue;
      b.y += 420 * dt;
      int c = int(b.x / TS), r = int(b.y / TS);
      uint8_t t = tileAt(c, r);
      if (t == T_CRUMBLE || t == T_GEMBLOCK) { breakTile(c, r); b.on = false; continue; }
      if (solid(t)) { b.on = false; fx.spawn(b.x, b.y, 0, -30, 0.15f, FG); continue; }
      if (b.y > camY + 140) b.on = false;
      for (auto &e : en) if (e.on && fabsf(e.x - b.x) < 5 && fabsf(e.y - b.y) < 6) {
        b.on = false; e.hp--; fx.spawn(b.x, b.y, 0, -20, 0.2f, WHITE);
        if (e.hp <= 0) kill(e, false);
        break;
      }
    }
    // enemies
    for (auto &e : en) {
      if (!e.on) continue;
      if (e.y < camY - 60) { e.on = false; continue; }
      if (e.y > camY + 160) continue;          // asleep until nearby
      e.anim += dt;
      if (e.type == BAT) {
        float dx = (px + PW / 2) - e.x, dy = (py + PH / 2) - e.y;
        if (fabsf(dy) < 70) { e.vx += (dx > 0 ? 60 : -60) * dt; e.vy += (dy > 0 ? 50 : -50) * dt; }
        e.vx = clampf(e.vx, -40, 40); e.vy = clampf(e.vy, -30, 30);
        e.x += e.vx * dt; e.y += e.vy * dt + sinf(e.anim * 6) * 0.3f;
      } else {
        // walk; turn at walls and ledge edges
        float nx = e.x + e.vx * dt;
        bool wall = solidPx(nx + (e.vx > 0 ? 4 : -4), e.y);
        bool floor = solidPx(nx + (e.vx > 0 ? 4 : -4), e.y + 8);
        if (wall || !floor) e.vx = -e.vx; else e.x = nx;
        if (!solidPx(e.x, e.y + 8)) e.y += 90 * dt;
      }
      // contact with the player
      float cx = px + PW / 2, cy = py + PH / 2;
      if (fabsf(e.x - cx) < 6 && fabsf(e.y - cy) < 7) {
        bool fromAbove = vy > 0 && py + PH - 3 < e.y - 2;
        if (fromAbove && e.type != SPIKE) { kill(e, true); vy = -190; ammo = MAX_AMMO; }
        else hurt(e.x);
      }
    }
    if (st == OVER) return;
    // gems: fall, then home in on the player
    for (auto &g : gm) {
      if (!g.on) continue;
      g.life -= dt; if (g.life <= 0) { g.on = false; continue; }
      float dx = (px + PW / 2) - g.x, dy = (py + PH / 2) - g.y, d2 = dx * dx + dy * dy;
      if (d2 < 28 * 28) { g.vx += dx * 12 * dt; g.vy += dy * 12 * dt; }
      else g.vy += 300 * dt;
      g.vx *= 0.97f; g.x += g.vx * dt; g.y += g.vy * dt;
      if (solidPx(g.x, g.y + 2) && g.vy > 0) { g.vy *= -0.3f; g.vx *= 0.6f; }
      if (d2 < 36) { g.on = false; gems++; led(200, 0, 40); fx.spawn(g.x, g.y, 0, -30, 0.25f, RED); }
    }

    // camera leads downward; level grows ahead
    float target = py - 46;
    camY += (target - camY) * fminf(1, dt * 10);
    ensure(int(camY / TS) + 20);
    if (st == TITLE && (depth() > 120)) reset();
    if (st == TITLE && hp < 4) { reset(); }      // attract never shows a game over
    ar = 30; ag = 0; ab = 4;
  }

  // ---------------------------------------------------------------- draw
  void draw(Canvas &c) override {
    int ox = int(fx.sx), oy = int(fx.sy);
    c.fillRect(0, 0, 128, 128, BG);
    // distant shaft texture, half-speed parallax
    for (int i = 0; i < 18; ++i) {
      uint32_t h = (i * 2654435761u) ^ 0x51;
      int x = 10 + h % 108, y = int((h >> 8) % 256 - camY * 0.5f) % 256; if (y < 0) y += 256;
      if (y < 128) c.vline(x, y, y + 6 + (h >> 20) % 10, rgb(22, 18, 30));
    }
    int r0 = int(floorf(camY / TS)) - 1, r1 = r0 + 18;
    for (int r = r0; r <= r1; ++r) {
      const Row &R = rowC(r);
      if (R.r != r) continue;
      int y = int(r * TS - camY) + oy;
      for (int col = 0; col < COLS; ++col) {
        int x = col * TS + ox;
        switch (R.t[col]) {
          case T_WALL:
            c.fillRect(x, y, TS, TS, rgb(40, 36, 50));
            if (((r + col) & 1) == 0) c.hline(x, x + TS - 1, y, rgb(70, 64, 84));
            c.vline(col == 0 ? x + TS - 1 : x, y, y + TS - 1, FG);
            break;
          case T_LEDGE: {
            c.fillRect(x, y, TS, TS, FG);
            c.hline(x, x + TS - 1, y + TS - 1, rgb(150, 146, 160));
            const Row &above = rowC(r - 1);
            if (above.r == r - 1 && above.t[col] == T_EMPTY) c.hline(x, x + TS - 1, y, WHITE);
          } break;
          case T_CRUMBLE:
            c.fillRect(x, y, TS, TS, rgb(170, 166, 180));
            c.line(x + 1, y + 2, x + 4, y + 5, rgb(80, 76, 90));
            c.line(x + 4, y + 5, x + 6, y + 3, rgb(80, 76, 90));
            c.rect(x, y, TS, TS, rgb(110, 106, 120));
            break;
          case T_GEMBLOCK:
            c.fillRect(x, y, TS, TS, FG);
            c.fillTri(x + 4, y + 1, x + 1.5f, y + 4, x + 6.5f, y + 4, RED);
            c.fillTri(x + 1.5f, y + 4, x + 6.5f, y + 4, x + 4, y + 7, DARKRED);
            break;
          default: break;
        }
      }
    }
    // gems
    for (const auto &g : gm) {
      if (!g.on) continue;
      int x = int(g.x) + ox, y = int(g.y - camY) + oy;
      if (g.life < 2 && int(g.life * 10) & 1) continue;
      c.fillTri(x, y - 3, x - 2.5f, y, x + 2.5f, y, RED);
      c.fillTri(x - 2.5f, y, x + 2.5f, y, x, y + 3, DARKRED);
      c.pixel(x - 1, y - 1, WHITE);
    }
    // enemies
    for (const auto &e : en) {
      if (!e.on) continue;
      int x = int(e.x) + ox, y = int(e.y - camY) + oy;
      if (y < -10 || y > 138) continue;
      if (e.type == BAT) {
        int flap = int(e.anim * 10) & 1;
        c.fillRect(x - 2, y - 2, 5, 4, RED);
        c.fillTri(x - 2, y - 1, x - 7, y - 3 + flap * 4, x - 2, y + 1, RED);
        c.fillTri(x + 2, y - 1, x + 7, y - 3 + flap * 4, x + 2, y + 1, RED);
        c.pixel(x - 1, y - 1, WHITE); c.pixel(x + 1, y - 1, WHITE);
      } else {
        bool spike = e.type == SPIKE;
        int bob = int(sinf(e.anim * 8) * 0.8f);
        c.fillRect(x - 4, y - 5 + bob, 9, 6 - bob, spike ? RED : FG);
        c.hline(x - 3, x + 3, y - 6 + bob, spike ? RED : FG);
        if (spike) for (int k = -4; k <= 4; k += 2) c.pixel(x + k, y - 7 + bob, WHITE);
        int ex = e.vx > 0 ? 1 : -1;
        c.pixel(x - 1 + ex, y - 3 + bob, spike ? WHITE : RED);
        c.pixel(x + 2 + ex, y - 3 + bob, spike ? WHITE : RED);
      }
    }
    // bullets
    for (const auto &b : bu) if (b.on) { int x = int(b.x) + ox, y = int(b.y - camY) + oy; c.vline(x, y - 4, y, RED); c.pixel(x, y, WHITE); }
    // player
    if (st == PLAY || st == TITLE || st == PAUSED) {
      if (!(invuln > 0 && int(clock * 16) & 1)) {
        int x = int(px) + ox, y = int(py - camY) + oy;
        int sq = int(squash * 2);
        c.fillRect(x, y + 1 + sq, PW, PH - 3 - sq, FG);                    // body
        c.fillRect(x + 1, y + sq, PW - 2, 1, FG);
        c.pixel(x + (facing > 0 ? 4 : 1), y + 2 + sq, BG);                // eye
        c.fillRect(x, y + PH - 2, 2, 2, RED);                              // gunboots
        c.fillRect(x + PW - 2, y + PH - 2, 2, 2, RED);
        c.hline(x - 1, x + PW, y + 4 + sq, RED);                           // scarf
        c.pixel(x - 2 - (facing > 0 ? 0 : -PW - 2), y + 4 + sq + (int(clock * 8) & 1), RED);
        if (muzzle > 0) { c.glow(x + PW / 2, y + PH + 3, 6, rgb(160, 20, 30)); c.fillRect(x + 1, y + PH, PW - 2, 3, WHITE); }
      }
    }
    fx.drawParticles(c, ox, -camY + oy);
    fx.drawFlash(c);
    if (st != TITLE) {
      // HUD: hearts, gems, depth, ammo pips (Downwell-style column on the right)
      for (int i = 0; i < 4; ++i) {
        uint16_t hc = i < hp ? RED : rgb(50, 20, 30);
        int x = 3 + i * 8;
        c.fillCircle(x + 1, 4, 1, hc); c.fillCircle(x + 4, 4, 1, hc); c.fillTri(x - 0.5f, 4.5f, x + 5.5f, 4.5f, x + 2.5f, 8, hc);
      }
      char buf[24];
      snprintf(buf, sizeof buf, "%d", gems);
      c.textOutlined(116 - Canvas::textWidth(buf, 1), 3, buf, RED, INK, 1);
      c.fillTri(120, 3, 117.5f, 6, 122.5f, 6, RED); c.fillTri(117.5f, 6, 122.5f, 6, 120, 9, DARKRED);
      snprintf(buf, sizeof buf, "%dM", depth());
      c.textOutlined(3, 119, buf, FG, INK, 1);
      for (int i = 0; i < MAX_AMMO; ++i) c.fillRect(122, 112 - i * 6, 3, 4, i < ammo ? RED : rgb(50, 20, 30));
      if (combo >= 2) { snprintf(buf, sizeof buf, "COMBO %d", combo); c.textCenteredOutlined(64, 14, buf, RED, INK, 1); }
      fx.drawPopups(c, 0, 0);
    }
    if (st == PAUSED) pauseScreen(c, RED);
    if (st == RESULTS) {
      char s[16], l1[32], l2[32], l3[32];
      snprintf(s, sizeof s, "%d", score());
      snprintf(l1, sizeof l1, "DEPTH  %dM", depth());
      snprintf(l2, sizeof l2, "GEMS   %d", gems);
      snprintf(l3, sizeof l3, "COMBO  %d", bestCombo);
      const char *lines[3] = {l1, l2, l3};
      resultsScreen(c, "KO", RED, s, best, newBest, nullptr, lines, 3, clock, stT);
    }
  }
};

}  // namespace drop
