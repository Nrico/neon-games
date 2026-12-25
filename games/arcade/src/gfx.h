// Tiny 128x128 RGB565 framebuffer with the primitives NEON RUN needs.
// Hardware independent so the same renderer runs on the ESP32 and on a desktop
// harness that writes screenshots.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "font5x7.h"

namespace gfx {

constexpr int W = 128, H = 128;

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Linear blend from a to b, t in 0..256.
inline uint16_t mix(uint16_t a, uint16_t b, int t) {
  if (t <= 0) return a;
  if (t >= 256) return b;
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
  int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (((br - ar) * t) >> 8);
  int g = ag + (((bg - ag) * t) >> 8);
  int bl = ab + (((bb - ab) * t) >> 8);
  return uint16_t((r << 11) | (g << 5) | bl);
}
inline uint16_t mixf(uint16_t a, uint16_t b, float t) { return mix(a, b, int(t * 256)); }

// Saturating additive blend: the "glow" operator.
inline uint16_t add(uint16_t a, uint16_t b) {
  int r = (a >> 11) + (b >> 11); if (r > 31) r = 31;
  int g = ((a >> 5) & 63) + ((b >> 5) & 63); if (g > 63) g = 63;
  int bl = (a & 31) + (b & 31); if (bl > 31) bl = 31;
  return uint16_t((r << 11) | (g << 5) | bl);
}
// Scale a colour's brightness, t in 0..256.
inline uint16_t dim(uint16_t c, int t) { return mix(0, c, t); }

struct Canvas {
  uint16_t *px;
  int cx0 = 0, cy0 = 0, cx1 = W - 1, cy1 = H - 1;  // inclusive clip rect

  explicit Canvas(uint16_t *buf) : px(buf) {}
  void clip(int x0, int y0, int x1, int y1) {
    cx0 = x0 < 0 ? 0 : x0; cy0 = y0 < 0 ? 0 : y0;
    cx1 = x1 > W - 1 ? W - 1 : x1; cy1 = y1 > H - 1 ? H - 1 : y1;
  }
  void noClip() { cx0 = 0; cy0 = 0; cx1 = W - 1; cy1 = H - 1; }

  inline void pixel(int x, int y, uint16_t c) {
    if (x < cx0 || x > cx1 || y < cy0 || y > cy1) return;
    px[y * W + x] = c;
  }
  inline void pixelAdd(int x, int y, uint16_t c) {
    if (x < cx0 || x > cx1 || y < cy0 || y > cy1) return;
    uint16_t &p = px[y * W + x]; p = add(p, c);
  }
  inline void pixelMix(int x, int y, uint16_t c, int t) {
    if (x < cx0 || x > cx1 || y < cy0 || y > cy1) return;
    uint16_t &p = px[y * W + x]; p = mix(p, c, t);
  }
  void hline(int x0, int x1, int y, uint16_t c) {
    if (y < cy0 || y > cy1) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (x0 < cx0) x0 = cx0;
    if (x1 > cx1) x1 = cx1;
    if (x0 > x1) return;
    uint16_t *p = px + y * W + x0;
    for (int n = x1 - x0 + 1; n > 0; --n) *p++ = c;
  }
  void hlineAdd(int x0, int x1, int y, uint16_t c) {
    if (y < cy0 || y > cy1) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (x0 < cx0) x0 = cx0;
    if (x1 > cx1) x1 = cx1;
    uint16_t *p = px + y * W + x0;
    for (int n = x1 - x0 + 1; n > 0; --n, ++p) *p = add(*p, c);
  }
  void hlineMix(int x0, int x1, int y, uint16_t c, int t) {
    if (y < cy0 || y > cy1) return;
    if (x0 > x1) { int tt = x0; x0 = x1; x1 = tt; }
    if (x0 < cx0) x0 = cx0;
    if (x1 > cx1) x1 = cx1;
    uint16_t *p = px + y * W + x0;
    for (int n = x1 - x0 + 1; n > 0; --n, ++p) *p = mix(*p, c, t);
  }
  void vline(int x, int y0, int y1, uint16_t c) {
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; ++y) pixel(x, y, c);
  }
  void fillRect(int x, int y, int w, int h, uint16_t c) {
    for (int j = 0; j < h; ++j) hline(x, x + w - 1, y + j, c);
  }
  void fillRectMix(int x, int y, int w, int h, uint16_t c, int t) {
    for (int j = 0; j < h; ++j) hlineMix(x, x + w - 1, y + j, c, t);
  }
  void rect(int x, int y, int w, int h, uint16_t c) {
    hline(x, x + w - 1, y, c); hline(x, x + w - 1, y + h - 1, c);
    vline(x, y, y + h - 1, c); vline(x + w - 1, y, y + h - 1, c);
  }
  void line(int x0, int y0, int x1, int y1, uint16_t c, bool additive = false) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (int guard = 0; guard < 512; ++guard) {
      if (additive) pixelAdd(x0, y0, c); else pixel(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }
  // Scanline triangle fill with float vertices.
  void fillTri(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
    if (y0 > y1) { float t; t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
    if (y1 > y2) { float t; t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
    if (y0 > y1) { float t; t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
    if (y2 - y0 < 0.01f) return;
    int ys = (int)ceilf(y0 - 0.5f), ye = (int)floorf(y2 - 0.5f);
    if (ys < cy0) ys = cy0;
    if (ye > cy1) ye = cy1;
    for (int y = ys; y <= ye; ++y) {
      float fy = y + 0.5f;
      float xa = x0 + (x2 - x0) * (fy - y0) / (y2 - y0), xb;
      if (fy < y1) xb = (y1 - y0) > 0.001f ? x0 + (x1 - x0) * (fy - y0) / (y1 - y0) : x1;
      else xb = (y2 - y1) > 0.001f ? x1 + (x2 - x1) * (fy - y1) / (y2 - y1) : x1;
      if (xa > xb) { float t = xa; xa = xb; xb = t; }
      hline((int)ceilf(xa - 0.5f), (int)floorf(xb - 0.5f), y, c);
    }
  }
  void fillCircle(int x, int y, int r, uint16_t c) {
    if (r <= 0) { pixel(x, y, c); return; }
    for (int dy = -r; dy <= r; ++dy) {
      int w = (int)sqrtf(float(r * r - dy * dy) + 0.3f * r);
      hline(x - w, x + w, y + dy, c);
    }
  }
  // Soft additive glow: brightness falls off quadratically with distance.
  void glow(int x, int y, int r, uint16_t c) {
    if (r <= 0) { pixelAdd(x, y, c); return; }
    int cr = c >> 11, cg = (c >> 5) & 63, cb = c & 31;
    int r2 = r * r;
    for (int dy = -r; dy <= r; ++dy) {
      int yy = y + dy; if (yy < cy0 || yy > cy1) continue;
      int span = (int)sqrtf(float(r2 - dy * dy));
      int xa = x - span, xb = x + span;
      if (xa < cx0) xa = cx0;
      if (xb > cx1) xb = cx1;
      uint16_t *p = px + yy * W + xa;
      for (int xx = xa; xx <= xb; ++xx, ++p) {
        int dx = xx - x, d2 = dx * dx + dy * dy;
        if (d2 >= r2) continue;
        int t = 256 - (d2 << 8) / r2; t = (t * t) >> 8;
        int pr = (*p >> 11) + ((cr * t) >> 8); if (pr > 31) pr = 31;
        int pg = ((*p >> 5) & 63) + ((cg * t) >> 8); if (pg > 63) pg = 63;
        int pb = (*p & 31) + ((cb * t) >> 8); if (pb > 31) pb = 31;
        *p = uint16_t((pr << 11) | (pg << 5) | pb);
      }
    }
  }
  // Fast darken to 1/4 (shift == 2) or 1/2 (shift == 1) brightness; no multiplies.
  void darkenRect(int x, int y, int w, int h, int shift) {
    uint16_t mask = shift >= 2 ? 0x39E7 : 0x7BEF;
    int x0 = x < cx0 ? cx0 : x, x1 = x + w - 1 > cx1 ? cx1 : x + w - 1;
    for (int yy = y < cy0 ? cy0 : y; yy <= y + h - 1 && yy <= cy1; ++yy) {
      uint16_t *p = px + yy * W + x0;
      for (int xx = x0; xx <= x1; ++xx, ++p) *p = uint16_t((*p >> shift) & mask);
    }
  }
  // Tint the whole canvas toward a colour (screen flashes, dimming overlays).
  void tint(uint16_t c, int t) {
    if (t <= 0) return;
    for (int i = 0; i < W * H; ++i) px[i] = mix(px[i], c, t);
  }
  void flashAdd(uint16_t c) {
    for (int i = 0; i < W * H; ++i) px[i] = add(px[i], c);
  }

  // ---- text (classic 5x7 glyphs on a 6x8 cell) ----
  void glyph(int x, int y, char ch, uint16_t c, int s) {
    const uint8_t *g = FONT5X7 + (uint8_t)ch * 5;
    for (int col = 0; col < 5; ++col) {
      uint8_t bits = g[col];
      for (int row = 0; row < 8; ++row)
        if (bits & (1 << row)) {
          if (s == 1) pixel(x + col, y + row, c);
          else fillRect(x + col * s, y + row * s, s, s, c);
        }
    }
  }
  static int textWidth(const char *s, int scale) { return (int)strlen(s) * 6 * scale - scale; }
  void text(int x, int y, const char *s, uint16_t c, int scale = 1) {
    for (; *s; ++s, x += 6 * scale) glyph(x, y, *s, c, scale);
  }
  // Text with a one-pixel dark outline so it reads over busy backgrounds.
  void textOutlined(int x, int y, const char *s, uint16_t c, uint16_t o, int scale = 1) {
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx)
        if (dx || dy) text(x + dx, y + dy, s, o, scale);
    text(x, y, s, c, scale);
  }
  void textCentered(int cx, int y, const char *s, uint16_t c, int scale = 1) {
    text(cx - textWidth(s, scale) / 2, y, s, c, scale);
  }
  void textCenteredOutlined(int cx, int y, const char *s, uint16_t c, uint16_t o, int scale = 1) {
    textOutlined(cx - textWidth(s, scale) / 2, y, s, c, o, scale);
  }
};

}  // namespace gfx
