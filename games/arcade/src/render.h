// NEON RUN renderer: synthwave sky, parallax skyline, projected road with
// hills, sprites, ship, particles and HUD, drawn into a gfx::Canvas.
#pragma once
#include "game.h"

namespace nr {

using gfx::Canvas;
using gfx::mix;
using gfx::add;
using gfx::dim;

// ---- palette ----
constexpr uint16_t C_BLACK = rgb(0, 0, 0);
constexpr uint16_t C_WHITE = rgb(255, 255, 255);
constexpr uint16_t C_CYAN = rgb(0, 240, 255);
constexpr uint16_t C_MAGENTA = rgb(255, 43, 214);
constexpr uint16_t C_PINK = rgb(255, 46, 136);
constexpr uint16_t C_YELLOW = rgb(255, 214, 64);
constexpr uint16_t C_ORANGE = rgb(255, 110, 20);
constexpr uint16_t C_RED = rgb(255, 23, 68);
constexpr uint16_t C_GREEN = rgb(60, 255, 140);
constexpr uint16_t C_HAZE = rgb(46, 10, 72);
constexpr uint16_t C_INK = rgb(8, 2, 22);

struct Proj { float sx, sy, sw, scale, dz; int clip; };

struct Renderer {
  uint16_t sky[gfx::H];
  uint8_t mountain[256];
  uint8_t mountain2[256];
  struct Building { uint8_t x, w, h, seed; } city[40];
  int cityCount = 0;
  Proj P[DRAW + 1];
  int8_t padLane[DRAW];   // lane index+1 of a boost pad on segment n, 0 = none
  uint32_t frame = 0;
  bool showTitle = true;   // the console menu draws its own title card

  Renderer() {
    // Sky gradient: deep indigo -> violet -> hot pink -> orange at the horizon.
    const uint16_t stops[5] = {rgb(4, 2, 20), rgb(24, 6, 58), rgb(90, 14, 110), rgb(220, 30, 110), rgb(255, 120, 60)};
    const float at[5] = {0, 0.35f, 0.65f, 0.9f, 1};
    for (int y = 0; y < gfx::H; ++y) {
      float t = clampf(float(y) / HORIZON, 0, 1);
      int i = 0; while (i < 3 && t > at[i + 1]) ++i;
      float u = (t - at[i]) / (at[i + 1] - at[i]);
      sky[y] = y <= HORIZON ? gfx::mixf(stops[i], stops[i + 1], u) : mix(rgb(40, 8, 62), rgb(10, 2, 24), clampf((y - HORIZON) * 8, 0, 256));
    }
    for (int i = 0; i < 256; ++i) {
      float a = i * 6.2831853f / 256;
      mountain[i] = uint8_t(13 + 6 * sinf(a * 2) + 4 * sinf(a * 5 + 1) + 2.5f * sinf(a * 11 + 2) + 1.5f * fabsf(sinf(a * 23)));
      mountain2[i] = uint8_t(7 + 3 * sinf(a * 3 + 2) + 2 * sinf(a * 7) + 1.2f * sinf(a * 17 + 1));
    }
    uint32_t s = 1234567;
    int x = 0;
    while (x < 256 && cityCount < 40) {
      s = s * 1103515245u + 12345u;
      Building &b = city[cityCount++];
      b.x = uint8_t(x); b.w = uint8_t(4 + (s >> 16) % 7); b.h = uint8_t(5 + (s >> 8) % 15); b.seed = uint8_t(s >> 24);
      x += b.w + (s >> 4) % 2;
    }
  }

  static uint32_t hash(uint32_t v) { v ^= v >> 16; v *= 0x7feb352d; v ^= v >> 15; v *= 0x846ca68b; v ^= v >> 16; return v; }

  // ---------------------------------------------------------------- background
  void background(Canvas &c, const Game &g, int hor, int ox) {
    for (int y = 0; y < gfx::H; ++y) {
      int sy = y - (hor - HORIZON); sy = sy < 0 ? 0 : (sy >= gfx::H ? gfx::H - 1 : sy);
      c.hline(0, gfx::W - 1, y, sky[sy]);
    }
    int bgx = int(g.bg * 1.0f);
    // stars
    for (int i = 0; i < 34; ++i) {
      uint32_t h = hash(i * 977 + 3);
      int sx = int((h & 255) - bgx * 0.12f) & 255;
      int sy = 2 + int((h >> 8) % uint32_t(hor - 18 > 4 ? hor - 18 : 4));
      if (sx > 127) continue;
      float tw = 0.5f + 0.5f * sinf(g.clock * (1.5f + (h >> 20) % 4) + i);
      int b = 80 + int(tw * 175);
      uint16_t col = (h >> 28) & 1 ? rgb(180, 220, 255) : rgb(255, 200, 255);
      c.pixelAdd(sx + ox, sy, dim(col, b));
      if (((h >> 24) & 7) == 0 && tw > 0.8f) {
        c.pixelAdd(sx + ox - 1, sy, dim(col, 90)); c.pixelAdd(sx + ox + 1, sy, dim(col, 90));
        c.pixelAdd(sx + ox, sy - 1, dim(col, 90)); c.pixelAdd(sx + ox, sy + 1, dim(col, 90));
      }
    }
    // the sun: gradient disc with scrolling cut-out bands in its lower half
    int sunX = 64 + ox + (((int(-g.bg * 0.25f) % 256) + 256 + 128) % 256 - 128);
    int sunR = 19, sunY = hor - 7;
    c.glow(sunX, sunY, 32, rgb(70, 10, 40));
    for (int dy = -sunR; dy <= 0 + 6; ++dy) {
      int y = sunY + dy; if (y >= hor) break;
      float t = float(dy + sunR) / (sunR + 6);
      if (dy > -6) {
        int band = 6, gap = 1 + (dy + 6) / 4;
        if (((y + int(g.clock * 8)) % band) < gap) continue;
      }
      if (dy * dy > sunR * sunR) continue;
      int w = int(sqrtf(float(sunR * sunR - dy * dy)));
      c.hline(sunX - w, sunX + w, y, gfx::mixf(rgb(255, 236, 90), rgb(255, 40, 140), t));
    }
    // far mountains with rim light
    for (int x = 0; x < gfx::W; ++x) {
      int m = mountain[(x - ox + int(bgx * 0.35f)) & 255];
      int top = hor - m;
      c.vline(x, top + 1, hor, rgb(34, 8, 62));
      c.pixel(x, top, rgb(160, 50, 220));
      c.pixel(x, top + 1, rgb(90, 24, 140));
    }
    for (int x = 0; x < gfx::W; ++x) {
      int m = mountain2[(x - ox + int(bgx * 0.55f)) & 255];
      c.vline(x, hor - m, hor, rgb(22, 5, 44));
      c.pixel(x, hor - m, rgb(110, 30, 160));
    }
    // city skyline, nearest background layer
    int cityShift = int(bgx * 0.8f);
    for (int i = 0; i < cityCount; ++i) {
      const auto &b = city[i];
      int bx = ((b.x - cityShift) % 256 + 256) % 256 - 64 + ox;
      if (bx > 127 || bx + b.w < 0) continue;
      int top = hor - b.h;
      c.fillRect(bx, top, b.w, b.h, rgb(14, 3, 30));
      c.hline(bx, bx + b.w - 1, top, rgb(70, 20, 110));
      for (int wy = top + 2; wy < hor - 1; wy += 2)
        for (int wx = bx + 1; wx < bx + b.w - 1; wx += 2) {
          uint32_t hh = hash(i * 131 + wx * 7 + wy * 13);
          if ((hh & 7) < 2) {
            bool blink = ((hh >> 8) & 31) == 0 && int(g.clock * 2 + i) % 3 == 0;
            if (!blink) c.pixel(wx, wy, (hh >> 4) & 1 ? rgb(255, 190, 80) : rgb(60, 200, 255));
          }
        }
      if ((b.seed & 3) == 0 && b.h > 12) {
        c.vline(bx + b.w / 2, top - 3, top, rgb(70, 20, 110));
        if (int(g.clock * 2) % 2) c.pixel(bx + b.w / 2, top - 4, C_RED);
      }
    }
    c.hline(0, gfx::W - 1, hor, rgb(255, 95, 162));
    c.hlineAdd(0, gfx::W - 1, hor - 1, rgb(60, 10, 40));
  }

  // ---------------------------------------------------------------- road
  void road(Canvas &c, const Game &g, int hor, int ox) {
    float camZ = g.cam.z, camX = g.cam.x, camY = g.cam.y;
    int base = int(floorf(camZ / SEG_LEN));
    float frac = camZ / SEG_LEN - base;
    float xacc = 0, dx = -trackCurve(float(base)) * frac;
    for (int n = 0; n <= DRAW; ++n) {
      float segf = float(base + n);
      float dz = segf * SEG_LEN - camZ;
      float wy = g.groundY(segf);
      float scale = CAM_DEPTH / (dz > 1 ? dz : 1);
      P[n].dz = dz;
      P[n].scale = scale;
      P[n].sx = 64 + ox + scale * (xacc - camX) * 64;
      P[n].sy = hor - scale * (wy - camY) * 64;
      P[n].sw = scale * ROAD_W * 64;
      xacc += dx;
      dx += trackCurve(segf);
    }
    for (int n = 0; n < DRAW; ++n) padLane[n] = 0;
    for (const auto &e : g.ent)
      if (e.type == E_PAD) { int n = e.seg - base; if (n >= 0 && n < DRAW) padLane[n] = int8_t(e.x < -0.3f ? 1 : (e.x > 0.3f ? 3 : 2)); }

    int maxy = gfx::H;
    for (int n = 0; n < DRAW; ++n) {
      Proj &a = P[n], &b = P[n + 1];
      a.clip = maxy;
      if (a.dz <= 40) continue;
      if (b.sy >= maxy) continue;
      int seg = base + n;
      float fogT = clampf(float(n) / DRAW, 0, 1); fogT = fogT * fogT * 1.2f; if (fogT > 1) fogT = 1;
      int fog = int(fogT * 256);
      bool band = (seg / 2) & 1;
      bool ramp = g.isRamp(seg);
      uint16_t ground = mix(band ? rgb(26, 6, 46) : rgb(18, 4, 36), C_HAZE, fog);
      uint16_t gridC = mix(rgb(150, 40, 200), C_HAZE, fog);
      uint16_t roadC = ramp ? mix((seg & 1) ? rgb(255, 180, 0) : rgb(255, 90, 0), C_HAZE, fog / 2)
                            : mix(band ? rgb(36, 24, 62) : rgb(30, 20, 52), C_HAZE, fog);
      bool rb = (seg / 3) & 1;
      uint16_t edgeL = mix(rb ? C_CYAN : rgb(0, 110, 160), C_HAZE, fog);
      uint16_t edgeR = mix(rb ? C_MAGENTA : rgb(130, 20, 120), C_HAZE, fog);
      uint16_t laneC = mix(rgb(150, 130, 210), C_HAZE, fog);
      uint16_t padC = mix(((seg + int(g.clock * 12)) & 1) ? C_CYAN : rgb(200, 255, 255), C_HAZE, fog / 2);
      bool gridRow = (seg % 6) == 0;
      bool laneDash = (seg % 4) < 2;
      int y0 = int(ceilf(b.sy)); if (y0 < 0) y0 = 0;
      int y1 = int(ceilf(a.sy)); if (y1 > maxy) y1 = maxy;
      float span = a.sy - b.sy;
      for (int y = y0; y < y1; ++y) {
        float t = span > 0.001f ? (a.sy - y) / span : 0;
        float cx = a.sx + (b.sx - a.sx) * t;
        float w = a.sw + (b.sw - a.sw) * t;
        c.hline(0, gfx::W - 1, y, (gridRow && y == y0) ? gridC : ground);
        // ground grid: lines of constant world x converge on the vanishing point
        for (int k = 1; k <= 7; ++k) {
          float off = w * (0.9f + 0.85f * k);
          c.pixel(int(cx - off), y, gridC);
          c.pixel(int(cx + off), y, gridC);
        }
        int l = int(cx - w), r = int(cx + w);
        c.hline(l, r, y, roadC);
        int rw = int(w * 0.09f); if (rw < 1) rw = 1;
        c.hline(l - rw, l, y, edgeL);
        c.hline(r, r + rw, y, edgeR);
        if (w > 12) { c.pixelAdd(l - rw - 1, y, dim(edgeL, 110)); c.pixelAdd(r + rw + 1, y, dim(edgeR, 110)); }
        if (laneDash && w > 5 && !ramp) {
          int lw = int(w * 0.025f);
          int d1 = int(cx - w * 0.333f), d2 = int(cx + w * 0.333f);
          c.hline(d1 - lw, d1 + lw, y, laneC);
          c.hline(d2 - lw, d2 + lw, y, laneC);
        }
        if (ramp && ((y + seg) & 3) == 0) c.hline(l, r, y, mix(rgb(120, 40, 0), C_HAZE, fog));
        if (padLane[n]) {
          float lc = cx + LANES[padLane[n] - 1] * w;
          float pw = w * 0.26f;
          // chevron: the lit band narrows toward the front of the segment
          float chev = pw * (0.35f + 0.65f * t);
          c.hline(int(lc - pw), int(lc + pw), y, mix(roadC, C_CYAN, 70));
          c.hline(int(lc - chev), int(lc - chev + pw * 0.35f), y, padC);
          c.hline(int(lc + chev - pw * 0.35f), int(lc + chev), y, padC);
        }
      }
      if (y0 < maxy) maxy = y0;
    }
    P[DRAW].clip = maxy;
  }

  // ---------------------------------------------------------------- sprites
  void orb(Canvas &c, int x, int y, int r, uint16_t col, float pulse) {
    c.glow(x, y, r * 2 + 2, dim(col, 120 + int(60 * pulse)));
    c.fillCircle(x, y, r, col);
    if (r >= 2) c.fillCircle(x - r / 3, y - r / 3, r / 2, C_WHITE);
  }
  void wall(Canvas &c, int x, int y, int hw, int hgt, bool low, float t) {
    int left = x - hw, top = y - hgt;
    uint16_t body = low ? rgb(70, 30, 0) : rgb(60, 6, 30);
    uint16_t edge = low ? C_YELLOW : C_RED;
    c.fillRect(left, top, hw * 2 + 1, hgt, body);
    // diagonal hazard stripes
    int stripeTop = low ? top : top + hgt / 3, stripeH = low ? hgt : hgt / 3;
    int period = hw > 10 ? 6 : 4;
    for (int yy = stripeTop; yy < stripeTop + stripeH; ++yy)
      for (int xx = left; xx <= x + hw; ++xx)
        if (((xx + yy + int(t * 10)) % period) < period / 2) c.pixel(xx, yy, low ? C_ORANGE : rgb(255, 200, 40));
    c.rect(left, top, hw * 2 + 1, hgt, edge);
    if (hw > 4) {
      c.hlineAdd(left, x + hw, top - 1, dim(edge, 160));
      c.hlineAdd(left, x + hw, top, rgb(120, 120, 120));
    }
  }
  void sprites(Canvas &c, const Game &g, int ox) {
    int base = int(floorf(g.cam.z / SEG_LEN));
    for (int n = DRAW - 1; n >= 1; --n) {
      const Proj &p = P[n];
      if (p.dz <= 60) continue;
      int clipY = p.clip - 1;
      if (clipY < 0) continue;
      c.clip(0, 0, gfx::W - 1, clipY);
      int seg = base + n;
      float s = p.scale * 64;  // pixels per world unit
      float fogT = clampf(float(n) / DRAW, 0, 1);
      int fog = int(fogT * fogT * 200);
      // roadside pylons
      if (seg % 5 == 0) {
        for (int side = -1; side <= 1; side += 2) {
          int px = int(p.sx + side * 1.32f * p.sw);
          int ph = int(700 * s);
          int pw = int(30 * s);
          uint16_t post = mix(rgb(60, 40, 110), C_HAZE, fog);
          for (int k = -pw; k <= pw; ++k) c.vline(px + k, int(p.sy) - ph, int(p.sy), post);
          uint16_t lamp = side < 0 ? C_CYAN : C_MAGENTA;
          int lr = int(55 * s);
          c.glow(px, int(p.sy) - ph, lr * 3 + 2, dim(lamp, 200 - fog));
          c.fillCircle(px, int(p.sy) - ph, lr, mix(lamp, C_WHITE, 90));
        }
      }
      // checkpoint arch: gold, chequered, blinking
      if (seg % CHECKPOINT_SEGS == 0 && seg > 0 && p.dz > 1700 && g.state != TITLE) {
        int gh = int(1700 * s), gw = int(1.45f * p.sw);
        int top = int(p.sy) - gh, th = int(110 * s) + 2;
        uint16_t gold = mix(C_YELLOW, C_HAZE, fog / 2), green = mix(C_GREEN, C_HAZE, fog / 2);
        for (int k = 0; k < th; ++k) {
          for (int xx = int(p.sx) - gw; xx <= int(p.sx) + gw; ++xx)
            c.pixel(xx, top + k, (((xx - int(p.sx)) / (th / 2 + 1) + k / (th / 2 + 1)) & 1) ? gold : C_INK);
        }
        int pw = int(50 * s) + 1;
        for (int k = 0; k < pw; ++k) { c.vline(int(p.sx) - gw + k, top, int(p.sy), green); c.vline(int(p.sx) + gw - k, top, int(p.sy), green); }
        if (int(g.clock * 6) & 1) { c.glow(int(p.sx) - gw, top, pw * 3 + 2, dim(C_YELLOW, 200)); c.glow(int(p.sx) + gw, top, pw * 3 + 2, dim(C_YELLOW, 200)); }
      } else
      // neon gate every 60 segments
      if (seg % 60 == 0 && p.dz > 1700) {
        int gh = int(1500 * s), gw = int(1.4f * p.sw);
        int top = int(p.sy) - gh;
        int th = int(60 * s) + 1;
        uint16_t gc = mix(C_PINK, C_HAZE, fog);
        for (int k = 0; k < th; ++k) {
          c.hline(int(p.sx) - gw, int(p.sx) + gw, top + k, gc);
          c.vline(int(p.sx) - gw + k, top, int(p.sy), mix(C_CYAN, C_HAZE, fog));
          c.vline(int(p.sx) + gw - k, top, int(p.sy), mix(C_MAGENTA, C_HAZE, fog));
        }
        for (int k = -3; k <= 3; ++k) {
          int lx = int(p.sx) + k * gw / 4, ly = top + th + 1;
          bool on = ((k + 3 + int(g.clock * 6)) % 3) == 0;
          c.pixelAdd(lx, ly, mix(on ? C_YELLOW : rgb(90, 60, 20), C_HAZE, fog));
        }
      }
      for (const auto &e : g.ent) {
        if (e.type == E_NONE || e.seg != seg) continue;
        float exf = e.x, lift = 0;
        // magnet: nearby pickups visibly curve in toward the ship
        if (g.magnetT > 0 && n < 26 && (e.type == E_ORB || e.type == E_AIRORB || e.type == E_GEM) && fabsf(e.x - g.x) < 0.95f) {
          float pull = 1 - n / 26.0f; pull *= pull;
          exf = lerpf(e.x, g.x, pull);
          lift = pull;
        }
        int ex = int(p.sx + exf * p.sw);
        int ey = int(p.sy);
        switch (e.type) {
          case E_ORB: case E_AIRORB: {
            float bob = sinf(g.clock * 5 + e.phase);
            float hgt = lerpf((e.type == E_AIRORB ? 700 : 170) + bob * 40, g.h + 120, lift);
            int r = int(80 * s); if (r < 1) r = 1;
            uint16_t col = e.type == E_AIRORB ? rgb(255, 120, 230) : C_YELLOW;
            orb(c, ex, int(ey - hgt * s), r, mix(col, C_HAZE, fog), 0.5f + 0.5f * bob);
            if (e.type == E_ORB && r > 1) c.fillRect(ex - r, ey, 2 * r, 1, dim(col, 60));
          } break;
          case E_WALL: case E_LOW: {
            int hw = int(WALL_HALF * ROAD_W * s); if (hw < 2) hw = 2;
            int hgt = int((e.type == E_LOW ? 220 : 560) * s); if (hgt < 2) hgt = 2;
            wall(c, ex, ey, hw, hgt, e.type == E_LOW, g.clock);
            // Hazards cut through the fog and get a warning halo while still small.
            if (fog > 120) c.fillRectMix(ex - hw, ey - hgt, hw * 2 + 1, hgt, C_HAZE, fog / 3);
            if (hw <= 6) c.glow(ex, ey - hgt / 2, 4 + hw, dim(e.type == E_LOW ? C_ORANGE : C_RED, 170));
          } break;
          case E_GEM: {
            int r = int(130 * s) + 1;
            int cy = int(ey - lerpf(320 + 50 * sinf(g.clock * 4), g.h + 120, lift) * s);
            float sq = fabsf(cosf(g.clock * 3 + e.phase));
            int rw = int(r * (0.2f + 0.8f * sq)) + 1;
            c.glow(ex, cy, r * 2 + 3, rgb(0, 90, 120));
            c.fillTri(ex, cy - r, ex - rw, cy - r / 3, ex + rw, cy - r / 3, rgb(180, 255, 255));
            c.fillTri(ex - rw, cy - r / 3, ex + rw, cy - r / 3, ex, cy + r, C_CYAN);
            c.fillTri(ex, cy - r / 3, ex + rw, cy - r / 3, ex, cy + r, rgb(0, 150, 200));
            if (r > 3 && (int(g.clock * 5 + e.phase) % 4) == 0) c.pixel(ex - rw / 2, cy - r / 2, C_WHITE);
          } break;
          case E_MAGNET: {
            int r = int(120 * s) + 2;
            int cy = int(ey - (320 + 50 * sinf(g.clock * 4)) * s);
            c.glow(ex, cy, r * 2 + 3, rgb(90, 0, 90));
            // horseshoe: thick ring with a gap at the bottom and white tips
            for (int k = -r; k <= r; ++k)
              for (int j = -r; j <= r; ++j) {
                int d2 = k * k + j * j;
                if (d2 > r * r || d2 < (r * r) / 4 || (j > 0 && abs(k) < r / 2)) continue;
                c.pixel(ex + k, cy + j, j > r / 3 ? C_WHITE : (k < 0 ? C_RED : C_MAGENTA));
              }
          } break;
          default: break;
        }
      }
    }
    c.noClip();
  }

  // ---------------------------------------------------------------- ship
  void shipShape(Canvas &c, float cx, float cy, float ang, float sxs, float sys, int tone, bool ghost) {
    float ca = cosf(ang), sa = sinf(ang);
    auto T = [&](float px, float py, float &ox2, float &oy2) {
      px *= sxs; py *= sys;
      ox2 = cx + px * ca - py * sa; oy2 = cy + px * sa + py * ca;
    };
    float nx, ny, lx, ly, rx, ry, lt, ltY, rt, rtY, bx, by, cx1, cy1, cl, cly, cr, cry;
    T(0, -10, nx, ny); T(-14, 4, lx, ly); T(14, 4, rx, ry);
    T(-5, 6, lt, ltY); T(5, 6, rt, rtY); T(0, 3, bx, by);
    T(0, -6, cx1, cy1); T(-2.5f, 0, cl, cly); T(2.5f, 0, cr, cry);
    uint16_t wingL = ghost ? dim(C_MAGENTA, 90) : (tone > 0 ? rgb(255, 120, 235) : C_MAGENTA);
    uint16_t wingR = ghost ? dim(C_MAGENTA, 70) : (tone < 0 ? rgb(255, 120, 235) : rgb(180, 20, 150));
    uint16_t hull = ghost ? dim(rgb(220, 230, 255), 80) : rgb(220, 230, 255);
    c.fillTri(nx, ny, lx, ly, lt, ltY, wingL);
    c.fillTri(nx, ny, rx, ry, rt, rtY, wingR);
    c.fillTri(nx, ny, lt, ltY, bx, by, hull);
    c.fillTri(nx, ny, rt, rtY, bx, by, ghost ? hull : rgb(150, 160, 200));
    if (!ghost) {
      c.fillTri(cx1, cy1, cl, cly, cr, cry, C_CYAN);
      c.line(int(nx), int(ny), int(lx), int(ly), C_CYAN, true);
      c.line(int(nx), int(ny), int(rx), int(ry), C_CYAN, true);
      c.line(int(lx), int(ly), int(lt), int(ltY), rgb(255, 160, 240));
      c.line(int(rx), int(ry), int(rt), int(rtY), rgb(255, 160, 240));
    }
  }
  void ship(Canvas &c, const Game &g, int ox, int oy) {
    if (g.state == RESULTS) return;
    float sx, sy; g.shipScreen(sx, sy); sx += ox; sy += oy;
    float gx, gy; g.groundScreen(gx, gy); gx += ox; gy += oy;
    float hover = sinf(g.clock * 6) * 0.8f;
    sy += hover;
    // shadow
    int shR = int(12 - g.h * 0.008f); if (shR < 3) shR = 3;
    if (gy < 127) for (int k = -1; k <= 1; ++k) c.hlineMix(int(gx) - shR + abs(k) * 3, int(gx) + shR - abs(k) * 3, int(gy) + k, C_BLACK, 150);
    if (g.invuln > 0 && g.state == PLAY && int(g.clock * 16) % 2 == 0) return;
    float ang = g.bank;
    if (g.trick) ang += g.spinDir * g.spin * 6.2831853f;
    float sxs = 1 + g.squash * 0.4f, sys = 1 - g.squash * 0.5f;
    int tone = g.vx > 0.4f ? 1 : (g.vx < -0.4f ? -1 : 0);
    if (g.trick) {   // motion-blur afterimages while rolling
      for (int k = 2; k >= 1; --k) shipShape(c, sx, sy, ang - g.spinDir * k * 0.45f, sxs, sys, 0, true);
    }
    if (g.dashT > 0) for (int k = 2; k >= 1; --k) shipShape(c, sx - g.dashDir * k * 7, sy, ang, sxs, sys, 0, true);
    // engines
    float sp = clampf(g.speed / 9000, 0, 1.5f);
    float flame = 2 + sp * 4 + (g.boosting ? 6 : 0) + (hash(frame) & 3);
    for (int side = -1; side <= 1; side += 2) {
      float ex = sx + side * 4.5f * cosf(ang), ey = sy + 6 + side * 4.5f * sinf(ang);
      uint16_t fc = g.boosting ? C_CYAN : C_PINK;
      c.glow(int(ex), int(ey + flame * 0.5f), int(3 + flame * 0.5f), dim(fc, 150));
      c.line(int(ex), int(ey), int(ex), int(ey + flame), C_WHITE, true);
    }
    shipShape(c, sx, sy, ang, sxs, sys, tone, false);
    if (g.boosting) c.glow(int(sx), int(sy), 16, rgb(0, 40, 60));
    if (g.magnetT > 0 && (g.magnetT > 2 || int(g.clock * 10) % 2)) {
      int rr = 15 + int(2 * sinf(g.clock * 12));
      for (int a = 0; a < 24; ++a) {
        float an = a * 0.2618f + g.clock * 3;
        c.pixelAdd(int(sx + cosf(an) * rr), int(sy + sinf(an) * rr * 0.6f), rgb(200, 40, 200));
      }
    }
  }

  // ---------------------------------------------------------------- fx
  void particles(Canvas &c, const Game &g, int ox, int oy) {
    for (const auto &p : g.part) {
      if (p.life <= 0) continue;
      int t = int(256 * p.life / p.max);
      uint16_t col = dim(p.color, t);
      int x = int(p.x) + ox, y = int(p.y) + oy;
      if (p.size <= 1) c.pixelAdd(x, y, col);
      else { c.pixelAdd(x, y, col); c.pixelAdd(x + 1, y, col); c.pixelAdd(x, y + 1, col); c.pixelAdd(x + 1, y + 1, col); }
    }
  }
  void speedLines(Canvas &c, const Game &g, int hor) {
    float sp = g.speed / g.maxSpeed();
    if (!g.boosting && sp < 0.8f) return;
    int n = g.boosting ? 14 : 6;
    float vx = 64, vy = float(hor + 4);
    for (int i = 0; i < n; ++i) {
      uint32_t h = hash(i * 7919 + (frame / 2) * 104729);
      float a = (h & 1023) / 1023.0f * 6.2831853f;
      float r0 = 40 + (h >> 10) % 30, len = 10 + (h >> 16) % 18;
      int x0 = int(vx + cosf(a) * r0), y0 = int(vy + sinf(a) * r0 * 0.8f);
      int x1 = int(vx + cosf(a) * (r0 + len)), y1 = int(vy + sinf(a) * (r0 + len) * 0.8f);
      c.line(x0, y0, x1, y1, g.boosting ? rgb(40, 110, 130) : rgb(60, 50, 80), true);
    }
  }

  // ---------------------------------------------------------------- HUD
  void hud(Canvas &c, const Game &g) {
    char buf[24];
    // score + multiplier
    snprintf(buf, sizeof buf, "%06u", unsigned(g.score));
    c.textOutlined(3, 3, buf, C_WHITE, C_INK, 1);
    if (g.mult > 1) {
      snprintf(buf, sizeof buf, "x%d", g.mult);
      int sc = g.multPulse > 0.5f ? 2 : 1;
      int bw = gfx::Canvas::textWidth(buf, sc) + 4;
      uint16_t bc = g.mult >= 6 ? C_YELLOW : (g.mult >= 3 ? C_MAGENTA : rgb(140, 40, 200));
      c.fillRect(42, 2, bw, 8 * sc + 2, bc);
      c.text(44, 3, buf, sc > 1 ? C_WHITE : C_INK, sc);
    }
    // speed
    snprintf(buf, sizeof buf, "%3d", int(g.speed * 0.05f));
    c.text(3, 13, buf, rgb(150, 140, 200), 1);
    c.text(24, 13, "KM/H", rgb(90, 80, 140), 1);
    // the clock: the heart of the game now
    {
      int secs = int(ceilf(g.timeLeft > 0 ? g.timeLeft : 0));
      snprintf(buf, sizeof buf, "%d", secs);
      bool low = g.timeLeft < 10;
      uint16_t tc = g.timeLossT > 0.5f ? C_RED : (g.timeGainT > 0 ? C_GREEN : (low ? ((int(g.clock * 4) & 1) ? C_RED : C_WHITE) : C_WHITE));
      int sc = (low && fmodf(g.timeLeft, 1.0f) > 0.8f) ? 3 : 2;
      int w = gfx::Canvas::textWidth(buf, sc);
      c.textOutlined(124 - w, 2, buf, tc, C_INK, sc);
      c.text(124 - w - 9, 3, "T", rgb(150, 140, 200), 1);
      if (g.magnetT > 0) {
        int mw = int(g.magnetT * 3);
        c.fillRect(124 - mw, 19 + (sc - 2) * 8, mw, 2, C_MAGENTA);
      }
    }
    // energy bar
    int full = int(g.energy * 1.2f);
    c.fillRect(4, 123, 120, 3, rgb(30, 14, 50));
    uint16_t ec = g.boosting ? ((int(g.clock * 20) & 1) ? C_WHITE : C_CYAN) : (g.energy < 15 ? C_RED : C_CYAN);
    if (full > 0) {
      c.fillRect(4, 123, full, 3, ec);
      c.hlineAdd(4, 3 + full, 122, dim(ec, 70));
      c.pixel(3 + full, 122, C_WHITE);
    }
    if (g.energy >= 99.5f && int(g.clock * 4) % 2) c.text(98, 114, "FULL", C_CYAN, 1);
  }
  void popups(Canvas &c, const Game &g) {
    for (const auto &p : g.pop) {
      if (p.life <= 0) continue;
      float t = 1 - p.life;
      int sc = p.scale;
      if (t < 0.12f && sc > 1) sc++;  // pop in
      int cx = int(p.x); int w = gfx::Canvas::textWidth(p.text, sc);
      if (cx - w / 2 < 1) cx = w / 2 + 1;
      if (cx + w / 2 > 126) cx = 126 - w / 2;
      uint16_t col = p.life < 0.3f ? dim(p.color, int(p.life / 0.3f * 256)) : p.color;
      c.textCenteredOutlined(cx, int(p.y), p.text, col, C_INK, sc);
    }
  }

  void calibScreen(Canvas &c, const Game &g) {
    c.fillRectMix(0, 0, 128, 128, C_INK, 150);
    c.textCenteredOutlined(64, 8, "MOTION SETUP", C_CYAN, C_INK, 1);
    for (int i = 0; i < 3; ++i) c.fillCircle(52 + i * 12, 22, 2, i < g.calibStep ? C_GREEN : (i == g.calibStep ? C_YELLOW : rgb(60, 50, 90)));
    if (g.calibText) c.textCenteredOutlined(64, 40, g.calibText, C_WHITE, C_INK, 2);
    if (g.calibSub) c.textCentered(64, 62, g.calibSub, rgb(170, 160, 230), 1);
    // live meter: where the board is pointing / how hard it is moving
    c.rect(14, 80, 100, 9, rgb(90, 80, 140));
    c.vline(64, 78, 90, rgb(90, 80, 140));
    int mx = 64 + int(clampf(g.calibMeter, -1, 1) * 48);
    c.fillRect(mx - 3, 81, 7, 7, C_MAGENTA);
    c.glow(mx, 84, 8, rgb(80, 0, 80));
    c.textCentered(64, 110, "TAP L/R = CANCEL", rgb(120, 110, 170), 1);
  }

  void titleScreen(Canvas &c, const Game &g) {
    char buf[24];
    if (g.calibText) { calibScreen(c, g); return; }
    c.fillRectMix(0, 14, 128, 44, C_INK, 205);
    float pop = g.stateT < 0.6f ? easeOutBack(g.stateT / 0.6f) : 1;
    int y = int(18 - (1 - pop) * 30);
    int wob = int(sinf(g.clock * 2) * 1.5f);
    c.textCentered(64 + 1, y + 1, "NEON", rgb(120, 0, 90), 3);
    c.textCentered(64 + wob, y, "NEON", C_CYAN, 3);
    c.textCentered(64 + 1, y + 25, "RUN", rgb(0, 60, 90), 3);
    c.textCentered(64 - wob, y + 24, "RUN", C_MAGENTA, 3);
    c.hlineAdd(10, 117, y + 22, rgb(60, 20, 60));
    if (int(g.clock * 2.5f) % 2) c.textCenteredOutlined(64, 66, "PRESS OK", C_WHITE, C_INK, 1);
    snprintf(buf, sizeof buf, "BEST %06u", unsigned(g.best));
    c.textCenteredOutlined(64, 78, buf, C_YELLOW, C_INK, 1);
    snprintf(buf, sizeof buf, g.imuOK ? "< TILT %s >" : "TILT N/A", g.tiltOn ? "ON " : "OFF");
    c.textCenteredOutlined(64, 104, buf, rgb(170, 160, 230), C_INK, 1);
    // control ticker
    const char *tick = g.tiltOn
      ? "   GATHER ORBS FOR TIME   TILT TO STEER   FLICK UP OR OK TO HOP AND ROLL   L+R BOOST   HOLD L+R TO RECALIBRATE   "
      : "   GATHER ORBS FOR TIME   L/R STEER   L+R BOOST   OK HOP, OK IN AIR TO ROLL   HOLD L+R FOR TILT SETUP   ";
    int len = int(strlen(tick)) * 6;
    int off = int(g.clock * 30) % len;
    c.fillRectMix(0, 113, 128, 10, C_INK, 170);
    c.clip(0, 113, 127, 122);
    c.text(-off, 114, tick, rgb(0, 200, 230), 1);
    c.text(-off + len, 114, tick, rgb(0, 200, 230), 1);
    c.noClip();
  }

  void pauseScreen(Canvas &c, const Game &g) {
    c.tint(C_INK, 150);
    c.textCenteredOutlined(64, 44, "PAUSED", C_CYAN, C_INK, 2);
    c.textCentered(64, 70, "OK  RESUME", C_WHITE, 1);
    c.textCentered(64, 82, "HOLD L+R  QUIT", rgb(170, 160, 230), 1);
    (void)g;
  }

  void resultsScreen(Canvas &c, const Game &g) {
    char buf[24];
    c.tint(C_INK, 170);
    c.textCenteredOutlined(64, 10, "TIME UP", C_MAGENTA, C_INK, 2);
    snprintf(buf, sizeof buf, "%u", unsigned(g.displayScore));
    c.textCenteredOutlined(64, 34, buf, C_WHITE, C_INK, 2);
    if (g.newBest && g.displayScore >= g.score) {
      uint16_t rb[4] = {C_CYAN, C_MAGENTA, C_YELLOW, C_GREEN};
      c.textCenteredOutlined(64, 55, "NEW BEST!", rb[int(g.clock * 8) & 3], C_INK, 1);
    } else {
      snprintf(buf, sizeof buf, "BEST %u", unsigned(g.best));
      c.textCentered(64, 55, buf, C_YELLOW, 1);
    }
    snprintf(buf, sizeof buf, "ORBS   %d", g.statOrbs); c.text(26, 70, buf, C_YELLOW, 1);
    snprintf(buf, sizeof buf, "GEMS   %d", g.statGems); c.text(26, 80, buf, C_CYAN, 1);
    snprintf(buf, sizeof buf, "CHAIN  %d", g.statBestChain); c.text(26, 90, buf, C_GREEN, 1);
    snprintf(buf, sizeof buf, "FLIPS  %d", g.statFlips); c.text(26, 100, buf, rgb(255, 120, 230), 1);
    if (g.stateT > 0.8f && int(g.clock * 2.5f) % 2) c.textCentered(64, 115, "OK RETRY  L/R MENU", C_WHITE, 1);
  }

  void countdownOverlay(Canvas &c, const Game &g) {
    int n = int(ceilf(g.countdown));
    if (n < 1 || n > 3) return;
    float f = n - g.countdown;            // 0..1 within this digit
    int sc = f < 0.15f ? 6 : 4;
    char buf[2] = {char('0' + n), 0};
    uint16_t col = n == 3 ? C_MAGENTA : (n == 2 ? C_YELLOW : C_CYAN);
    c.textCenteredOutlined(64, 40 - (sc - 4) * 4, buf, col, C_INK, sc);
  }

  // ---------------------------------------------------------------- frame
  void draw(Canvas &c, const Game &g) {
    ++frame;
    int ox = int(g.shakeX), oy = int(g.shakeY);
    int hor = HORIZON + oy;
    c.noClip();
    if (g.state == TITLE && g.calibText) {       // setup screen: sky only, skip the 3D scene
      background(c, g, hor, ox);
      calibScreen(c, g);
      return;
    }
    background(c, g, hor, ox);
    road(c, g, hor, ox);
    sprites(c, g, ox);
    speedLines(c, g, hor);
    ship(c, g, ox, oy);
    particles(c, g, ox, oy);
    if (g.flash > 0) c.tint(g.flashColor, int(clampf(g.flash, 0, 1) * 150));
    switch (g.state) {
      case TITLE: if (showTitle) titleScreen(c, g); break;
      case COUNTDOWN: hud(c, g); countdownOverlay(c, g); break;
      case PLAY: case CRASH: hud(c, g); popups(c, g); break;
      case PAUSED: hud(c, g); pauseScreen(c, g); break;
      case RESULTS: resultsScreen(c, g); break;
    }
    if (g.state == CRASH && g.stateT > 0.3f)
      c.textCenteredOutlined(64 + int(g.shakeX * 2), 46, "TIME UP", C_YELLOW, C_INK, 2);
  }
};

}  // namespace nr
