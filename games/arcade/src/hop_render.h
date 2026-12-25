// NEON HOP renderer: 2.5D top-down neon city lanes, vehicles, hover pads,
// maglev trains, the frog-bot, the glitch floor and the HUD.
#pragma once
#include "hop_game.h"

namespace hop {

using gfx::Canvas;
using gfx::mix;
using gfx::dim;

constexpr uint16_t C_INK = rgb(8, 2, 22);
constexpr uint16_t C_WHITE = rgb(255, 255, 255);
constexpr uint16_t C_CYAN = rgb(0, 240, 255);
constexpr uint16_t C_MAGENTA = rgb(255, 43, 214);
constexpr uint16_t C_YELLOW = rgb(255, 214, 64);
constexpr uint16_t C_RED = rgb(255, 30, 60);
constexpr uint16_t C_FROG = rgb(60, 255, 170);

struct Renderer {
  static uint32_t hash(uint32_t v) { v ^= v >> 16; v *= 0x7feb352d; v ^= v >> 15; v *= 0x846ca68b; v ^= v >> 16; return v; }

  int ox = 0, oy = 0;
  int rowTop(const Game &g, float r) const { return int(floorf(128 - (r - g.camY + 1) * TILE)) + oy; }
  int colX(float x) const { return int(floorf(X0 + x * TILE)) + ox; }

  // ---------------------------------------------------------------- lane floors
  void plazaFloor(Canvas &c, const Lane &L, int y) {
    for (int col = -1; col <= COLS; ++col) {
      int x = colX(float(col));
      bool odd = ((col + L.row) & 1) != 0;
      c.fillRect(x, y, TILE, TILE, odd ? rgb(30, 10, 48) : rgb(24, 8, 40));
      c.pixel(x, y, rgb(90, 40, 140));
    }
  }
  void roadFloor(Canvas &c, const Game &g, const Lane &L, int y) {
    c.fillRect(0, y, 128, TILE, rgb(22, 18, 34));
    const Lane &above = g.laneC(L.row + 1), &below = g.laneC(L.row - 1);
    bool roadAbove = above.row == L.row + 1 && above.type == ROAD;
    bool roadBelow = below.row == L.row - 1 && below.type == ROAD;
    if (roadAbove) {   // lane divider dashes
      for (int x = 0; x < 128; x += 8) c.hline(x + ox, x + ox + 3, y, rgb(110, 100, 150));
    } else {
      c.hline(0, 127, y, rgb(90, 60, 140));            // kerb
      c.hline(0, 127, y + 1, rgb(40, 26, 66));
    }
    if (!roadBelow) c.hline(0, 127, y + TILE - 1, rgb(90, 60, 140));
  }
  void streamFloor(Canvas &c, const Game &g, const Lane &L, int y) {
    for (int j = 0; j < TILE; ++j) c.hline(0, 127, y + j, mix(rgb(4, 20, 60), rgb(10, 50, 110), j * 256 / TILE));
    // flowing data glints move with the current
    float flow = L.clock * L.speed * TILE * L.dir;
    for (int j = 1; j < TILE - 1; j += 3) {
      for (int k = 0; k < 6; ++k) {
        uint32_t h = hash(L.row * 977 + j * 31 + k);
        int x = int(((h & 255) + flow * (0.6f + (h >> 8 & 3) * 0.2f))) & 255;
        if (x < 128) c.hlineAdd(x, x + 2 + (h >> 12 & 3), y + j, rgb(20, 70, 110));
      }
    }
    (void)g;
  }
  void railFloor(Canvas &c, const Lane &L, int y) {
    c.fillRect(0, y, 128, TILE, rgb(26, 22, 34));
    for (int x = (L.row * 3) & 3; x < 128; x += 5) c.vline(x, y + 2, y + TILE - 3, rgb(46, 36, 52));
    c.hline(0, 127, y + 4, rgb(150, 150, 190));
    c.hline(0, 127, y + 9, rgb(150, 150, 190));
    c.hline(0, 127, y + 5, rgb(60, 60, 90));
    c.hline(0, 127, y + 10, rgb(60, 60, 90));
    if (L.trainWarn() || L.trainOn) {
      bool on = int(L.clock * 8) & 1;
      if (on || L.trainOn) {
        c.hlineAdd(0, 127, y + 4, rgb(120, 0, 30));
        c.hlineAdd(0, 127, y + 9, rgb(120, 0, 30));
      }
    }
  }

  // ---------------------------------------------------------------- objects
  void block(Canvas &c, int x, int y, uint32_t h) {
    // neon cube with a top face, front face and glowing rim
    bool tall = (h & 3) == 0;
    int top = y - (tall ? 7 : 4);
    uint16_t rim = (h >> 3) & 1 ? C_CYAN : C_MAGENTA;
    c.fillRect(x + 1, top + 10, TILE - 2, 3 + (tall ? 3 : 0), rgb(40, 16, 74));
    c.fillRect(x + 1, top, TILE - 2, 10, rgb(84, 36, 150));
    c.rect(x + 1, top, TILE - 2, 10, rim);
    c.hlineAdd(x + 2, x + TILE - 3, top + 1, dim(rim, 90));
    if (tall) for (int k = 0; k < 3; ++k) c.pixel(x + 4 + k * 3, top + 13, (int(h >> 8) + k) % 3 ? rgb(255, 190, 80) : rgb(60, 200, 255));
  }
  void coin(Canvas &c, const Game &g, int x, int y, int col) {
    float s = fabsf(cosf(g.clock * 4 + col));
    int cx = x + TILE / 2, cy = y + TILE / 2 - 2 + int(sinf(g.clock * 5 + col) * 1.5f);
    int w = int(1 + 3 * s);
    c.glow(cx, cy, 7, rgb(90, 70, 0));
    c.fillRect(cx - w, cy - 4, 2 * w + 1, 9, C_YELLOW);
    c.vline(cx, cy - 3, cy + 3, s > 0.4f ? rgb(255, 250, 200) : rgb(200, 140, 20));
    c.hlineMix(cx - 3, cx + 3, y + TILE - 2, rgb(0, 0, 0), 120);
  }
  void vehicle(Canvas &c, const Lane &L, float lx, int y) {
    int x0 = colX(lx), x1 = colX(lx + L.len) - 1;
    if (x1 < -12 || x0 > 140) return;
    int dir = L.dir;
    uint16_t body = L.color, dark = dim(L.color, 110);
    int top = y + 2, h = TILE - 4;
    if (L.kind == BIKE) { top = y + 4; h = TILE - 8; }
    // light trail behind fast things
    if (L.speed > 2.6f) {
      int tl = int(L.speed * 4);
      for (int k = 0; k < tl; ++k) {
        int tx = dir > 0 ? x0 - k : x1 + k;
        c.pixelAdd(tx, top + h / 2 - 1, dim(body, 140 - k * 140 / tl));
        c.pixelAdd(tx, top + h / 2 + 1, dim(body, 100 - k * 100 / tl));
      }
    }
    c.hlineMix(x0 + 1, x1 + 1, top + h + 1, rgb(0, 0, 0), 140);       // shadow
    c.fillRect(x0, top + 2, x1 - x0 + 1, h - 1, dark);               // side
    c.fillRect(x0, top, x1 - x0 + 1, h - 2, body);                   // roof
    if (L.kind == CAR) {
      int cab0 = x0 + (x1 - x0) / 4, cab1 = x1 - (x1 - x0) / 4;
      c.fillRect(cab0, top + 1, cab1 - cab0 + 1, h - 4, rgb(20, 20, 50));
      c.hline(cab0, cab1, top + 1, mix(body, C_WHITE, 120));
    } else if (L.kind == TRUCK) {
      int cab = dir > 0 ? x1 - 6 : x0 + 6;
      c.vline(cab, top, top + h - 3, rgb(20, 20, 50));
      for (int xx = (dir > 0 ? x0 + 2 : cab + 3); xx < (dir > 0 ? cab - 1 : x1 - 1); xx += 3) c.vline(xx, top + 1, top + h - 4, dark);
    }
    // headlights forward, tail lights back
    int fx = dir > 0 ? x1 : x0, bx = dir > 0 ? x0 : x1;
    c.pixel(fx, top + 1, C_WHITE); c.pixel(fx, top + h - 3, C_WHITE);
    c.glow(fx + dir * 4, top + h / 2 - 1, 6, rgb(70, 70, 50));
    c.pixel(bx, top + 1, C_RED); c.pixel(bx, top + h - 3, C_RED);
  }
  void pad(Canvas &c, const Game &g, const Lane &L, int i, int y) {
    float lx = L.objX(i);
    int x0 = colX(lx), x1 = colX(lx + L.len) - 1;
    if (x1 < -4 || x0 > 132) return;
    bool sunk = L.sunk(i), warn = L.sinkWarn(i);
    if (sunk) {   // faint outline under the surface
      c.rect(x0 + 1, y + 3, x1 - x0 - 1, TILE - 6, rgb(10, 60, 90));
      return;
    }
    int bob = int(sinf(g.clock * 3 + i + L.row) * 0.8f);
    uint16_t edge = warn && (int(g.clock * 10) & 1) ? C_RED : rgb(120, 255, 240);
    c.hlineAdd(x0 - 1, x1 + 1, y + TILE - 2, rgb(0, 60, 90));                  // glow on the water
    c.fillRect(x0, y + 4 + bob, x1 - x0 + 1, TILE - 7, rgb(0, 90, 100));         // side
    c.fillRect(x0, y + 2 + bob, x1 - x0 + 1, TILE - 8, rgb(0, 190, 170));        // deck
    c.hline(x0, x1, y + 2 + bob, edge);
    for (int xx = x0 + 3; xx < x1 - 1; xx += 5) c.pixel(xx, y + 4 + bob, rgb(120, 255, 230));
    // wake at the trailing end
    int wx = L.dir > 0 ? x0 - 1 : x1 + 1;
    for (int k = 0; k < 4; ++k) c.pixelAdd(wx - L.dir * k * 2, y + TILE / 2 + (k & 1), rgb(40, 120, 160));
  }
  void train(Canvas &c, const Lane &L, int y) {
    int x0 = colX(L.trainX), x1 = colX(L.trainX + TRAIN_LEN) - 1;
    int top = y - 2;
    c.fillRect(x0, top + 4, x1 - x0 + 1, TILE - 3, rgb(130, 120, 170));
    c.fillRect(x0, top, x1 - x0 + 1, TILE - 4, rgb(225, 225, 245));
    c.hline(x0, x1, top + 4, C_CYAN);
    c.hline(x0, x1, top + 5, rgb(0, 140, 170));
    for (int xx = x0 + 6; xx < x1; xx += 14) c.vline(xx, top, top + TILE - 2, rgb(120, 110, 160));
    int nose = L.dir > 0 ? x1 : x0;
    c.fillRect(L.dir > 0 ? nose - 3 : nose, top, 4, TILE - 4, C_MAGENTA);
    c.glow(nose + L.dir * 6, top + 5, 10, rgb(120, 120, 90));
    for (int k = 0; k < 8; ++k) {   // speed lines
      int sx = (L.dir > 0 ? x0 : x1) - L.dir * (6 + k * 5);
      c.hlineAdd(sx - 3, sx + 3, top + 2 + (k * 5) % (TILE - 4), rgb(60, 60, 80));
    }
  }
  void signal(Canvas &c, const Game &g, const Lane &L, int y) {
    int x = L.dir > 0 ? 2 : 125;
    c.vline(x, y - 4, y + TILE - 3, rgb(90, 90, 120));
    bool on = L.trainWarn() && (int(g.clock * 8) & 1);
    c.fillCircle(x, y - 5, 2, on ? C_RED : rgb(70, 20, 30));
    if (on) { c.glow(x, y - 5, 10, rgb(140, 0, 30)); c.text(x + (L.dir > 0 ? 4 : -9), y - 8, "!", C_RED, 1); }
  }

  // ---------------------------------------------------------------- frog-bot
  void frog(Canvas &c, const Game &g) {
    if (g.death != D_NONE) {
      if (g.death == D_CAR || g.death == D_TRAIN) {     // splat decal
        int sx = int(g.deathX) + ox, sy = int(g.deathY) + oy;
        if (g.death == D_CAR) { c.fillRect(sx - 7, sy + 1, 15, 3, dim(C_FROG, 150)); c.pixel(sx - 3, sy + 1, C_WHITE); c.pixel(sx + 3, sy + 1, C_WHITE); }
      }
      return;
    }
    float t = g.hopping ? g.hopT : 0;
    float lift = sinf(t * 3.14159f) * 6;
    float bx = 0, by = 0;
    if (g.bumpT > 0) {
      float k = sinf(g.bumpT * 3.14159f) * 2;
      bx = g.bumpDir == LEFT ? -k : (g.bumpDir == RIGHT ? k : 0);
      by = g.bumpDir == UP ? -k : (g.bumpDir == DOWN ? k : 0);
    }
    int cx = int(g.screenX(g.px) + bx) + ox;
    int ground = int(g.screenY(g.py) + by) + oy + 4;
    // shadow shrinks as it rises
    int sw = 5 - int(lift / 3);
    c.hlineMix(cx - sw, cx + sw, ground + 1, rgb(0, 0, 0), 150);
    c.hlineMix(cx - sw + 1, cx + sw - 1, ground + 2, rgb(0, 0, 0), 110);
    float sq = g.squash;
    int w = int(5 * (1 + sq * 0.5f)), h = int(7 * (1 - sq * 0.6f));
    int base = ground - int(lift);
    int top = base - h;
    c.glow(cx, top + h / 2, 9, rgb(0, 60, 40));
    // legs spread while airborne
    int leg = g.hopping ? 3 : 1;
    c.fillRect(cx - w - leg, base - 2, 2, 2, rgb(20, 150, 90));
    c.fillRect(cx + w + leg - 1, base - 2, 2, 2, rgb(20, 150, 90));
    // body
    c.fillRect(cx - w, top + 1, 2 * w + 1, h, rgb(30, 190, 120));
    c.fillRect(cx - w + 1, top, 2 * w - 1, h - 1, C_FROG);
    c.hline(cx - w + 2, cx + w - 2, top, rgb(190, 255, 220));
    c.fillRect(cx - 2, top + h - 3, 5, 2, rgb(170, 255, 210));       // belly light
    // eyes look where it's going
    int ex = g.facing == LEFT ? -1 : (g.facing == RIGHT ? 1 : 0);
    int ey = g.facing == DOWN ? 1 : (g.facing == UP ? -1 : 0);
    for (int s = -1; s <= 1; s += 2) {
      int eyx = cx + s * 3, eyy = top - 1;
      c.fillCircle(eyx, eyy, 2, C_WHITE);
      c.pixel(eyx + ex, eyy + ey, C_INK);
    }
    c.pixelAdd(cx, top - 3, rgb(0, 120, 120));   // antenna glint
    c.pixel(cx, top - 2, C_CYAN);
  }

  // ---------------------------------------------------------------- glitch floor
  void glitch(Canvas &c, const Game &g) {
    if (!g.chaseOn && g.state != PLAY) return;
    float yEdge = 128 - (g.chaseRow - g.camY) * TILE + oy;
    if (yEdge >= 128) {
      // still below the screen: a red glow at the bottom edge grows as it closes in
      float near = clampf(1 - (yEdge - 128) / (TILE * 2.5f), 0, 1);
      if (near > 0) {
        int pulse = int((0.6f + 0.4f * sinf(g.clock * 10)) * near * 200);
        for (int k = 0; k < 6; ++k) c.hlineAdd(0, 127, 127 - k, dim(rgb(255, 20, 100), pulse * (6 - k) / 6));
      }
      return;
    }
    uint32_t f = uint32_t(g.clock * 20);
    for (int x = 0; x < 128; x += 2) {
      int jag = int(hash(x / 2 + f * 13) % 5);
      int ys = int(yEdge) + jag;
      if (ys < 0) ys = 0;
      for (int y = ys; y < 128; y += 2) {
        uint32_t h = hash(x * 131 + y * 7 + f);
        uint16_t col = (h & 7) == 0 ? rgb(255, 40, 160) : ((h & 7) == 1 ? rgb(0, 160, 200) : rgb(30 + (h >> 4 & 31), 0, 20 + (h >> 9 & 15)));
        c.fillRect(x, y, 2, 2, col);
      }
      c.fillRect(x, ys - 1, 2, 1, C_MAGENTA);
      c.pixelAdd(x, ys - 2, rgb(120, 0, 80));
      c.pixelAdd(x + 1, ys - 3, rgb(60, 0, 40));
    }
  }

  // ---------------------------------------------------------------- HUD + screens
  void hud(Canvas &c, const Game &g) {
    char buf[16];
    snprintf(buf, sizeof buf, "%d", g.maxRow);
    c.textOutlined(3, 3, buf, C_WHITE, C_INK, 2);
    snprintf(buf, sizeof buf, "%d", g.coins);
    int w = gfx::Canvas::textWidth(buf, 1);
    c.textOutlined(124 - w, 4, buf, C_YELLOW, C_INK, 1);
    c.fillCircle(124 - w - 6, 7, 3, C_YELLOW);
    c.vline(124 - w - 6, 5, 9, rgb(200, 140, 20));
  }
  void popups(Canvas &c, const Game &g) {
    for (const auto &p : g.pop) {
      if (p.life <= 0) continue;
      int sc = p.scale + ((1 - p.life) < 0.1f && p.scale > 1 ? 1 : 0);
      uint16_t col = p.life < 0.3f ? dim(p.color, int(p.life / 0.3f * 256)) : p.color;
      c.textCenteredOutlined(int(p.x), int(p.y), p.text, col, C_INK, sc);
    }
  }
  const char *deathText(Death d) const {
    switch (d) {
      case D_CAR: return "SPLAT!";
      case D_TRAIN: return "DERAILED";
      case D_WATER: return "SPLASH!";
      case D_SWEPT: return "SWEPT";
      case D_CHASE: return "GLITCHED";
      default: return "";
    }
  }
  void results(Canvas &c, const Game &g) {
    char buf[24];
    c.tint(C_INK, 170);
    c.textCenteredOutlined(64, 10, deathText(g.death), C_MAGENTA, C_INK, 2);
    snprintf(buf, sizeof buf, "%d", g.score());
    c.textCenteredOutlined(64, 34, buf, C_WHITE, C_INK, 3);
    if (g.newBest) {
      uint16_t rb[4] = {C_CYAN, C_MAGENTA, C_YELLOW, C_FROG};
      c.textCenteredOutlined(64, 62, "NEW BEST!", rb[int(g.clock * 8) & 3], C_INK, 1);
    } else {
      snprintf(buf, sizeof buf, "BEST %u", unsigned(g.best));
      c.textCentered(64, 62, buf, C_YELLOW, 1);
    }
    snprintf(buf, sizeof buf, "ROWS   %d", g.maxRow); c.text(30, 78, buf, C_FROG, 1);
    snprintf(buf, sizeof buf, "COINS  %d x5", g.coins); c.text(30, 88, buf, C_YELLOW, 1);
    if (g.stateT > 0.7f && int(g.clock * 2.5f) % 2) c.textCentered(64, 112, "OK RETRY  L/R MENU", C_WHITE, 1);
  }

  void draw(Canvas &c, const Game &g) {
    ox = int(g.shakeX); oy = int(g.shakeY);
    c.noClip();
    c.fillRect(0, 0, 128, 128, rgb(10, 4, 20));
    int r0 = int(floorf(g.camY)) - 1, r1 = int(floorf(g.camY)) + 10;
    // floors, far to near
    for (int r = r1; r >= r0; --r) {
      const Lane &L = g.laneC(r);
      if (L.row != r) continue;
      int y = rowTop(g, float(r));
      if (y > 128 || y < -TILE) continue;
      switch (L.type) {
        case PLAZA: plazaFloor(c, L, y); break;
        case ROAD: roadFloor(c, g, L, y); break;
        case STREAM: streamFloor(c, g, L, y); break;
        case RAIL: railFloor(c, L, y); break;
      }
    }
    // objects, far to near, with the frog slotted in at its depth
    int frogRow = int(roundf(g.py));
    bool frogDrawn = false;
    for (int r = r1; r >= r0; --r) {
      const Lane &L = g.laneC(r);
      if (L.row != r) continue;
      int y = rowTop(g, float(r));
      if (y > 140 || y < -TILE * 2) continue;
      switch (L.type) {
        case PLAZA:
          for (int col = 0; col < COLS; ++col) {
            int x = colX(float(col));
            if ((L.blocked >> col) & 1) block(c, x, y, hash(r * 31 + col));
            else if ((L.coins >> col) & 1) coin(c, g, x, y, col);
          }
          break;
        case ROAD: for (int i = 0; i < L.count; ++i) vehicle(c, L, L.objX(i), y); break;
        case STREAM: for (int i = 0; i < L.count; ++i) pad(c, g, L, i, y); break;
        case RAIL: signal(c, g, L, y); if (L.trainOn) train(c, L, y); break;
      }
      if (r == frogRow) { frog(c, g); frogDrawn = true; }
    }
    if (!frogDrawn) frog(c, g);
    glitch(c, g);
    for (const auto &p : g.part) {
      if (p.life <= 0) continue;
      c.pixelAdd(int(p.x) + ox, int(p.y) + oy, dim(p.color, int(256 * p.life / p.max)));
    }
    if (g.flash > 0) c.tint(g.flashColor, int(clampf(g.flash, 0, 1) * 140));
    switch (g.state) {
      case PLAY: case DYING:
        hud(c, g); popups(c, g);
        if (g.state == DYING && g.stateT > 0.25f) c.textCenteredOutlined(64 + ox * 2, 50, deathText(g.death), C_MAGENTA, C_INK, 2);
        break;
      case PAUSED:
        hud(c, g);
        c.tint(C_INK, 150);
        c.textCenteredOutlined(64, 44, "PAUSED", C_FROG, C_INK, 2);
        c.textCentered(64, 70, "OK  RESUME", C_WHITE, 1);
        c.textCentered(64, 82, "HOLD L+R  QUIT", rgb(170, 160, 230), 1);
        break;
      case RESULTS: results(c, g); break;
      default: break;
    }
  }
};

}  // namespace hop
