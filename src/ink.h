#pragma once
// A small smooth-edged drawing kit. A whole 240x240 frame needs 115 KB in one
// block, which a plain ESP32 running Wi-Fi often cannot spare, so each frame is
// drawn once per horizontal strip into one small buffer. Drawing code uses
// normal screen coordinates; anything outside the strip is skipped.
#include <math.h>
#include <stdint.h>
#include <string.h>

struct Glyph { uint16_t code; uint8_t w, h; int8_t dx, dy; uint8_t advance; uint32_t offset; };
struct Font { const Glyph *glyphs; const uint8_t *bits; uint16_t count; };

static constexpr uint16_t rgb(uint32_t h) {
  return (((h >> 16) & 0xF8) << 8) | (((h >> 8) & 0xFC) << 3) | ((h & 0xFF) >> 3);
}

enum Anchor { LEFT, MIDDLE, RIGHT };
struct Pt { float x, y; };
static inline float radiansOf(float deg) { return deg * 0.01745329252f; }
// A point by compass bearing and distance from a centre.
static inline Pt polar(float deg, float r, float cx = 120, float cy = 120) {
  return {cx + r * sinf(radiansOf(deg)), cy - r * cosf(radiansOf(deg))};
}

class Ink {
public:
  static constexpr int SIZE = 240, ROWS = 40;
  void startBand(int top) { startBand(top, buffer_, ROWS); }
  void startBand(int top, uint16_t *target, int rows) {
    top_ = top; rows_ = rows; px_ = target;
    memset(px_, 0, (size_t)rows * SIZE * 2);
  }
  uint16_t *pixels() { return buffer_; }

  void blend(int x, int y, uint16_t c, int a) {  // a: 0..32
    if (x < 0 || x >= SIZE || y < top_ || y >= top_ + rows_ || a <= 0) return;
    uint16_t &d = px_[(y - top_) * SIZE + x];
    if (a >= 32) { d = c; return; }
    const uint32_t fg = (c | ((uint32_t)c << 16)) & 0x07E0F81F;
    const uint32_t bg = (d | ((uint32_t)d << 16)) & 0x07E0F81F;
    const uint32_t v = ((bg * (32 - a) + fg * a) >> 5) & 0x07E0F81F;
    d = (uint16_t)(v | (v >> 16));
  }
  void fill(uint16_t c) {
    for (int i = 0; i < rows_ * SIZE; i++) px_[i] = c;
  }
  void rect(int x, int y, int w, int h, uint16_t c, int a = 32) {
    for (int j = y > top_ ? y : top_; j < y + h && j < top_ + rows_; j++)
      for (int i = x; i < x + w; i++) blend(i, j, c, a);
  }
  void frame(int x, int y, int w, int h, uint16_t c) {
    rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c);
  }
  void disc(float cx, float cy, float r, uint16_t c, int a = 32) {
    for (int y = first(cy - r - 1); y <= last(cy + r + 1); y++) {
      const float dy = y + 0.5f - cy, out = (r + 0.5f) * (r + 0.5f) - dy * dy;
      if (out <= 0) continue;
      const float half = sqrtf(out), in = (r - 0.5f) * (r - 0.5f) - dy * dy;
      const float core = r > 0.5f && in > 0 ? sqrtf(in) : -1;
      for (int x = (int)floorf(cx - half); x <= (int)ceilf(cx + half); x++) {
        const float dx = x + 0.5f - cx;
        if (core > 0 && fabsf(dx) <= core) { blend(x, y, c, a); continue; }
        blend(x, y, c, cover(r + 0.5f - sqrtf(dx * dx + dy * dy), a));
      }
    }
  }
  // A circle outline, or part of one, running clockwise from north.
  void arc(float cx, float cy, float r, float w, float from, float to, uint16_t c, int a = 32) {
    const float outer = r + w / 2 + 0.5f, inner = r - w / 2 - 0.5f;
    const bool whole = to - from >= 360;
    for (int y = first(cy - outer); y <= last(cy + outer); y++) {
      const float dy = y + 0.5f - cy, o = outer * outer - dy * dy;
      if (o <= 0) continue;
      const float half = sqrtf(o);
      const float skip = inner > 0 && inner * inner > dy * dy ? sqrtf(inner * inner - dy * dy) : 0;
      for (int x = (int)floorf(cx - half); x <= (int)ceilf(cx + half); x++) {
        const float dx = x + 0.5f - cx;
        if (skip > 1 && dx < 0 && dx > -(skip - 1) && (int)(cx + skip - 2) > x) { x = (int)(cx + skip - 2); continue; }
        const int k = cover(w / 2 + 0.5f - fabsf(sqrtf(dx * dx + dy * dy) - r), a);
        if (!k) continue;
        if (!whole) {
          float at = atan2f(dx, -dy) * 57.29578f;
          while (at < from) at += 360;
          while (at >= from + 360) at -= 360;
          if (at > to) continue;
        }
        blend(x, y, c, k);
      }
    }
  }
  void ring(float cx, float cy, float r, float w, uint16_t c, int a = 32) { arc(cx, cy, r, w, 0, 360, c, a); }
  void line(float x0, float y0, float x1, float y1, float w, uint16_t c, int a = 32) {
    const float vx = x1 - x0, vy = y1 - y0, len2 = vx * vx + vy * vy, reach = w / 2 + 1;
    const float lo = y0 < y1 ? y0 : y1, hi = y0 < y1 ? y1 : y0;
    for (int y = first(lo - reach); y <= last(hi + reach); y++) {
      float left = x0 < x1 ? x0 : x1, right = x0 < x1 ? x1 : x0;
      if (fabsf(vy) > 1) {  // only visit the part of the line near this row
        const float at = x0 + (y + 0.5f - y0) * vx / vy, spread = reach * sqrtf(len2) / fabsf(vy);
        if (at - spread > left) left = at - spread;
        if (at + spread < right) right = at + spread;
      }
      for (int x = (int)floorf(left - reach); x <= (int)ceilf(right + reach); x++) {
        const float px = x + 0.5f - x0, py = y + 0.5f - y0;
        float t = len2 > 0 ? (px * vx + py * vy) / len2 : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float dx = px - t * vx, dy = py - t * vy;
        blend(x, y, c, cover(w / 2 + 0.5f - sqrtf(dx * dx + dy * dy), a));
      }
    }
  }
  void line(Pt p, Pt q, float w, uint16_t c, int a = 32) { line(p.x, p.y, q.x, q.y, w, c, a); }
  void dashed(float x0, float y0, float x1, float y1, float w, float on, float off, uint16_t c) {
    const float len = hypotf(x1 - x0, y1 - y0);
    for (float s = 0; s < len; s += on + off) {
      const float e = s + on < len ? s + on : len;
      line(x0 + (x1 - x0) * s / len, y0 + (y1 - y0) * s / len, x0 + (x1 - x0) * e / len, y0 + (y1 - y0) * e / len, w, c);
    }
  }
  // Filled shape, up to 16 corners.
  void poly(const Pt *p, int n, uint16_t c, int a = 32) {
    float lo = p[0].y, hi = p[0].y;
    for (int i = 1; i < n; i++) { if (p[i].y < lo) lo = p[i].y; if (p[i].y > hi) hi = p[i].y; }
    for (int y = first(lo); y <= last(hi); y++) {
      static float row[SIZE];
      int left = SIZE, right = -1;
      memset(row, 0, sizeof(row));
      for (int s = 0; s < 4; s++) {
        const float sy = y + (s + 0.5f) / 4;
        float cross[16];
        int k = 0;
        for (int i = 0, j = n - 1; i < n; j = i++)
          if ((p[i].y <= sy) != (p[j].y <= sy) && k < 16)
            cross[k++] = p[i].x + (sy - p[i].y) / (p[j].y - p[i].y) * (p[j].x - p[i].x);
        for (int i = 1; i < k; i++)
          for (int j = i; j > 0 && cross[j] < cross[j - 1]; j--) { const float t = cross[j]; cross[j] = cross[j - 1]; cross[j - 1] = t; }
        for (int i = 0; i + 1 < k; i += 2) {
          const float from = cross[i] < 0 ? 0 : cross[i], to = cross[i + 1] > SIZE ? SIZE : cross[i + 1];
          for (int x = (int)from; x < to && x < SIZE; x++) {
            const float part = (to < x + 1 ? to : x + 1) - (from > x ? from : x);
            if (part > 0) { row[x] += part / 4; if (x < left) left = x; if (x > right) right = x; }
          }
        }
      }
      for (int x = left; x <= right; x++) blend(x, y, c, cover(row[x], a));
    }
  }
  void triangle(Pt a, Pt b, Pt c, uint16_t colour, int alpha = 32) { const Pt p[3] = {a, b, c}; poly(p, 3, colour, alpha); }
  void wedge(float cx, float cy, float r, float from, float to, uint16_t c, int a) {
    Pt p[10] = {{cx, cy}};
    for (int i = 0; i <= 8; i++) p[i + 1] = polar(from + (to - from) * i / 8, r, cx, cy);
    poly(p, 10, c, a);
  }

  static int width(const Font &f, const char *s) {
    int w = 0;
    while (*s) { const Glyph *g = find(f, next(s)); if (g) w += g->advance; }
    return w;
  }
  // y is the baseline. Returns the width.
  int text(const Font &f, float x, float y, const char *s, uint16_t c, Anchor anchor = MIDDLE, int a = 32) {
    const int w = width(f, s);
    int pen = (int)lroundf(anchor == MIDDLE ? x - w / 2.0f : anchor == RIGHT ? x - w : x);
    const int base = (int)lroundf(y);
    while (*s) {
      const Glyph *g = find(f, next(s));
      if (!g) continue;
      const int gy = base + g->dy, gx = pen + g->dx, stride = (g->w + 1) / 2;
      for (int j = gy < top_ ? top_ - gy : 0; j < g->h && gy + j < top_ + rows_; j++)
        for (int i = 0; i < g->w; i++) {
          const uint8_t b = f.bits[g->offset + j * stride + i / 2];
          const int v = i & 1 ? b & 15 : b >> 4;
          if (v) blend(gx + i, gy + j, c, v == 15 ? a : v * a / 15);
        }
      pen += g->advance;
    }
    return w;
  }

private:
  int top_ = 0, rows_ = ROWS;
  uint16_t *px_ = nullptr;
  uint16_t buffer_[SIZE * ROWS];
  static int cover(float c, int a) { return c <= 0 ? 0 : c >= 1 ? a : (int)(c * a + 0.5f); }
  int first(float y) const { const int v = (int)floorf(y); return v < top_ ? top_ : v; }
  int last(float y) const { const int v = (int)ceilf(y); return v > top_ + rows_ - 1 ? top_ + rows_ - 1 : v; }
  static uint16_t next(const char *&s) {  // one UTF-8 character
    const uint8_t c = (uint8_t)*s++;
    if (c < 0x80) return c;
    int extra = c >= 0xE0 ? 2 : 1;
    uint16_t v = c & (c >= 0xE0 ? 0x0F : 0x1F);
    while (extra-- && *s) v = (v << 6) | (*s++ & 0x3F);
    return v;
  }
  static const Glyph *find(const Font &f, uint16_t code) {
    int lo = 0, hi = f.count - 1;
    while (lo <= hi) {
      const int mid = (lo + hi) / 2;
      if (f.glyphs[mid].code == code) return &f.glyphs[mid];
      if (f.glyphs[mid].code < code) lo = mid + 1; else hi = mid - 1;
    }
    return nullptr;
  }
};
