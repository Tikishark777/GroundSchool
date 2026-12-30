#pragma once
// Helpers shared by the five themes.
#include <stdarg.h>
#include "ink.h"
#include "model.h"
#include "fonts.h"

#undef F  // Arduino's flash-string helper; not used here
#define F(face, size) font_##face##_##size

static constexpr float RADAR_R = 104;  // pixels from the centre to the chosen range

// A short formatted text. Several can be alive in one statement.
static const char *fmt(const char *format, ...) __attribute__((format(printf, 1, 2)));
static const char *fmt(const char *format, ...) {
  static char ring[6][48];
  static int at = 0;
  char *out = ring[at = (at + 1) % 6];
  va_list args;
  va_start(args, format);
  vsnprintf(out, sizeof(ring[0]), format, args);
  va_end(args);
  return out;
}
static const char *thousands(long v) {
  return v >= 1000 || v <= -1000 ? fmt("%ld,%03ld", v / 1000, labs(v % 1000)) : fmt("%ld", v);
}
static const char *hhmm(const Time &t, bool clock24) {
  if (clock24) return fmt("%02d:%02d", t.hour, t.minute);
  return fmt("%d:%02d", t.hour % 12 ? t.hour % 12 : 12, t.minute);
}
static const char *ampm(const Time &t, bool clock24) { return clock24 ? "" : t.hour < 12 ? " AM" : " PM"; }
static const char *howFar(const Scene &s, const Plane &p) {
  const float d = inUnits(p.miles, s.units);
  return d < 10 ? fmt("%.1f %s", d, unitName(s.units)) : fmt("%.0f %s", d, unitName(s.units));
}
static const char *altitudeText(const Plane &p) { return p.ground ? "GROUND" : thousands((long)p.alt); }
static const char *climbArrow(const Plane &p) { return p.ground ? "" : p.climb > 250 ? "↑" : p.climb < -250 ? "↓" : ""; }
static const char *temperature(float c) { return isnan(c) ? "--" : fmt("%.0f°C", c); }
static const char *altimeter(float hpa) { return isnan(hpa) ? "--" : fmt("A%.2f", hpa * 0.02953f); }
static const char *windText(const Sky &k) {
  if (k.windDir < 0) return k.windKt ? fmt("VRB %d KT", k.windKt) : "CALM";
  return k.gustKt ? fmt("%03d° %dG%dKT", k.windDir, k.windKt, k.gustKt) : fmt("%03d° %dKT", k.windDir, k.windKt);
}
static const char *windShort(const Sky &k) {
  if (!k.windKt) return "CALM";
  return k.gustKt ? fmt("%d G%d", k.windKt, k.gustKt) : fmt("%d KT", k.windKt);
}
static const char *runwayName(const Sky &k) { return k.runway[0] ? k.runway : "--"; }
static float busiest(const Tally &t, int &hour) {
  int best = 0;
  hour = 0;
  for (int i = 0; i < 24; i++)
    if (t.hours[i] > best) { best = t.hours[i]; hour = i; }
  return best;
}

// Dots showing the last few positions.
static void drawTrail(Ink &g, const Plane &p, uint16_t c, float size = 1.5f) {
  for (int i = 0; i < p.trailCount; i++) g.disc(p.trail[i][0], p.trail[i][1], size, c, 26 - i * 3);
}
// Where it will be in a minute, as a short broken line.
static void drawAhead(Ink &g, const Scene &s, const Plane &p, uint16_t c) {
  if (p.ground || p.speed < 40) return;
  const float miles = p.speed * 1.151f / 60.0f;
  const float px = miles / (s.range / inUnits(1, s.units)) * RADAR_R;
  if (px < 6) return;
  const Pt e = polar(p.track, px > 26 ? 26 : px, p.x, p.y);
  g.dashed(p.x, p.y, e.x, e.y, 1, 3, 3, c);
}
// An airliner seen from above, pointing along its track.
static void drawPlaneShape(Ink &g, float x, float y, float heading, float scale, uint16_t c) {
  static const float S[][2] = {{0, -9}, {2, -3}, {9, 2}, {9, 4}, {2, 2}, {1.4f, 7}, {4, 9}, {4, 10},
                               {0, 9}, {-4, 10}, {-4, 9}, {-1.4f, 7}, {-2, 2}, {-9, 4}, {-9, 2}, {-2, -3}};
  Pt p[16];
  const float co = cosf(radiansOf(heading)), si = sinf(radiansOf(heading));
  for (int i = 0; i < 16; i++)
    p[i] = {x + (S[i][0] * co - S[i][1] * si) * scale, y + (S[i][0] * si + S[i][1] * co) * scale};
  g.poly(p, 16, c);
}
static void drawRunwayBox(Ink &g, float cx, float cy, float heading, float len, float wide, uint16_t line, uint16_t fill, bool filled) {
  const float co = cosf(radiansOf(heading)), si = sinf(radiansOf(heading));
  auto at = [&](float along, float across) -> Pt { return {cx + along * si + across * co, cy - along * co + across * si}; };
  const Pt c[4] = {at(len / 2, -wide / 2), at(len / 2, wide / 2), at(-len / 2, wide / 2), at(-len / 2, -wide / 2)};
  if (filled) g.poly(c, 4, fill);
  for (int i = 0; i < 4; i++) g.line(c[i], c[(i + 1) % 4], 1.2f, line);
  g.dashed(at(len / 2 - 8, 0).x, at(len / 2 - 8, 0).y, at(-len / 2 + 14, 0).x, at(-len / 2 + 14, 0).y, 1.2f, 7, 6, line);
}

// Puts radar labels where they neither leave the glass nor cover each other.
struct Labels {
  float box[10][4];
  int count = 0;
  bool place(const Plane &p, int w, int h, float &x, float &y) {
    if (count >= 10) return false;
    for (int side = 0; side < 4; side++) {
      const bool left = (side & 1) != (p.x > 130);
      const bool above = side >= 2;
      x = left ? p.x - 9 - w : p.x + 9;
      y = above ? p.y - h - 2 : p.y + 2;
      bool free = hypotf(x - 120, y - 120) < 113 && hypotf(x + w - 120, y - 120) < 113 &&
                  hypotf(x - 120, y + h - 120) < 113 && hypotf(x + w - 120, y + h - 120) < 113;
      for (int i = 0; free && i < count; i++)
        free = x > box[i][0] + box[i][2] || x + w < box[i][0] || y > box[i][1] + box[i][3] || y + h < box[i][1];
      if (!free) continue;
      box[count][0] = x; box[count][1] = y; box[count][2] = w; box[count][3] = h;
      count++;
      return true;
    }
    return false;
  }
};
static const char *tagTop(const Scene &s, const Plane &p) {
  return s.tags == 3 ? "" : p.name();
}
static const char *tagBottom(const Scene &s, const Plane &p) {
  if (s.tags == 2) return "";
  return p.ground ? "GND" : fmt("%03d%s", (int)(p.alt / 100 + 0.5f), climbArrow(p));
}
static void drawTags(Ink &g, const Scene &s, const Font &font, uint16_t c, uint16_t emergency, const uint16_t *colours = nullptr,
                     bool leader = false) {
  if (!s.tags) return;
  Labels labels;
  for (int i = 0; i < s.count; i++) {
    const Plane &p = s.plane[i];
    if (!p.inRange) continue;
    const char *a = tagTop(s, p), *b = tagBottom(s, p);
    const int wa = Ink::width(font, a), wb = Ink::width(font, b), w = wa > wb ? wa : wb;
    const int lines = (a[0] != 0) + (b[0] != 0);
    float x, y;
    if (!lines || !labels.place(p, w, lines * 11, x, y)) continue;
    const uint16_t ink = p.emergency() ? emergency : colours ? colours[i] : c;
    if (leader) g.line(p.x, p.y, x > p.x ? x - 1 : x + w + 1, y + 6, 0.8f, ink, 20);
    if (a[0]) g.text(font, x, y + 9, a, ink, LEFT);
    if (b[0]) g.text(font, x, y + (a[0] ? 20 : 9), b, ink, LEFT);
  }
}
// Low is warm, high is cool.
static uint16_t altitudeColour(const Plane &p) {
  return p.ground ? rgb(0x8a8a8a) : p.alt < 3000 ? rgb(0xff8a3d) : p.alt < 10000 ? rgb(0xffd23f)
         : p.alt < 20000 ? rgb(0x6be675) : p.alt < 30000 ? rgb(0x45d5ff) : rgb(0xc9a0ff);
}
// Blips fade after the sweep passes them.
static int glow(const Scene &s, const Plane &p) {
  if (s.sweep < 0) return 32;
  float since = s.sweep - p.bearing;
  while (since < 0) since += 360;
  return since > 270 ? 14 : 32 - (int)(since / 15);
}
// What to say when there is no aircraft to describe.
static void noTarget(const Scene &s, const char *&a, const char *&b) {
  a = s.feedOk ? "CLEAR SKY" : s.note;
  b = s.feedOk ? fmt("NONE WITHIN %d %s", s.range, unitName(s.units)) : "AIRCRAFT DATA";
}
