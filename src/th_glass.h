#pragma once
// Glass Cockpit: airliner instruments.
#include "metar.h"

namespace glass {
static constexpr uint16_t BG = 0, WHITE = rgb(0xffffff), MAGENTA = rgb(0xff4fd8), CYAN = rgb(0x3fe0ff),
                          GREEN = rgb(0x33e06a), AMBER = rgb(0xffb000), GREY = rgb(0x555f66), TAPE = rgb(0x2a3136),
                          PALE = rgb(0xc8d0d5), SKYBLUE = rgb(0x1763a6), EARTH = rgb(0x6b4a26), RED = rgb(0xff4a3d);

static void message(Ink &g, const char *a, const char *b) {
  g.fill(BG);
  g.ring(120, 120, 108, 2, GREY);
  g.text(F(b612, 18), 120, 118, a, AMBER);
  g.text(F(b612, 11), 120, 140, b, CYAN);
}
static void diamond(Ink &g, float x, float y, float r, uint16_t c, bool filled) {
  const Pt p[4] = {{x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}};
  if (filled) g.poly(p, 4, c);
  else for (int i = 0; i < 4; i++) g.line(p[i], p[(i + 1) % 4], 1.7f, c);
}
static void radar(Ink &g, const Scene &s) {
  g.fill(BG);
  g.ring(120, 120, 108, 1.2f, WHITE);
  for (int i = 0; i < 36; i++) g.line(polar(i * 10, i % 9 ? 103 : 99), polar(i * 10, 108), 1.2f, WHITE);
  for (int i = 0; i < 45; i++) g.arc(120, 120, RADAR_R / 2, 1, i * 8, i * 8 + 3, GREY);
  if (s.sweep >= 0) g.line({120, 120}, polar(s.sweep, RADAR_R), 1.2f, rgb(0x1d4d2a));
  for (int i = 0; i < s.fields; i++) {
    const Field &f = s.field[i];
    diamond(g, f.x, f.y, 4, MAGENTA, false);
    if (f.heading < 360) g.line(polar(f.heading, 8, f.x, f.y), polar(f.heading + 180, 8, f.x, f.y), 1.5f, MAGENTA);
    if (i == 0) {
      g.dashed(120, 120, f.x, f.y, 1.2f, 6, 4, MAGENTA);
      g.text(F(b612, 11), f.x, f.y + 17, f.code, MAGENTA);
    }
  }
  static uint16_t colours[MAX_PLANES];
  for (int i = 0; i < s.count; i++) {
    const Plane &p = s.plane[i];
    const bool near = p.miles < 6 && !p.ground;
    colours[i] = p.emergency() ? RED : s.altitudeColours ? altitudeColour(p) : near ? AMBER : p.alt < 10000 ? WHITE : CYAN;
    if (!p.inRange) continue;
    drawTrail(g, p, colours[i], 1.2f);
    diamond(g, p.x, p.y, 6, colours[i], near || p.alt < 10000 || p.emergency());
    const Pt n = polar(p.track, 11, p.x, p.y);
    g.line(polar(p.track, 6, p.x, p.y), n, 1.4f, colours[i]);
  }
  drawPlaneShape(g, 120, 120, 0, 1.1f, AMBER);
  drawTags(g, s, F(b612, 11), WHITE, RED, colours);
  static const char *N[] = {"N", "E", "S", "W"};
  for (int i = 0; i < 4; i++) { const Pt at = polar(i * 90, 90); g.text(F(b612, 14), at.x, at.y + 5, N[i], WHITE); }
  g.text(F(b612, 11), 120, 48, fmt("%d%s", s.range, unitName(s.units)), CYAN);
  g.text(F(b612, 11), 160, 196, s.feedOk ? fmt("TFC %d", s.count) : s.note, s.feedOk ? CYAN : AMBER);
}
static void clock(Ink &g, const Scene &s) {
  if (!s.time.ready) { message(g, "SYNCING", "TIME"); return; }
  const Time &t = s.time;
  g.fill(BG);
  g.ring(120, 120, 112, 2, GREY);
  g.arc(120, 120, 104, 6, 225, 495, GREY);
  g.arc(120, 120, 104, 6, 225, 225 + 270.0f * (t.utcSecond + 1) / 60, GREEN);
  g.text(F(b612, 11), 120, 52, "CHR", CYAN);
  g.frame(46, 68, 148, 42, WHITE);
  g.text(F(b612, 26), 120, 99, fmt("%02d:%02d:%02d", t.utcHour, t.utcMinute, t.utcSecond), GREEN);
  g.text(F(b612, 12), 120, 126, "UTC", CYAN);
  g.frame(72, 136, 96, 32, GREY);
  g.text(F(b612, 18), 120, 159, hhmm(t, s.clock24), WHITE);
  g.text(F(b612, 11), 120, 182, "LOCAL", CYAN);
  g.text(F(b612, 13), 120, 202, fmt("%s %d", MONTHS[t.month], t.day), WHITE);
}
static void tape(Ink &g, int x, long value, long step, const char *title) {
  g.rect(x, 60, 48, 130, TAPE);
  const long mid = ((value + step / 2) / step) * step;
  static const int Y[] = {76, 96, 166, 184};
  static const int K[] = {2, 1, -1, -2};
  for (int i = 0; i < 4; i++)
    if (mid + K[i] * step >= 0) g.text(F(b612, 11), x + 24, Y[i], fmt("%ld", mid + K[i] * step), PALE);
  g.rect(x - 4, 114, 56, 24, BG);
  g.frame(x - 4, 114, 56, 24, WHITE);
  g.text(F(b612, 14), x + 24, 131, fmt("%ld", value), GREEN);
  g.text(F(b612, 11), x + 24, 204, title, CYAN);
}
static void card(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p) { const char *a, *b; noTarget(s, a, b); message(g, a, b); return; }
  g.fill(BG);
  g.ring(120, 120, 112, 2, p->emergency() ? RED : GREY);
  g.text(F(b612, 18), 120, 34, p->name(), p->emergency() ? RED : GREEN);
  g.text(F(b612, 11), 120, 50, p->type[0] ? p->type : p->reg, CYAN);
  tape(g, 34, lroundf(p->speed), 10, "GS KT");
  tape(g, 158, p->ground ? 0 : lroundf(p->alt), 100, "ALT FT");
  g.text(F(b612, 11), 120, 88, p->ground ? "GROUND" : fmt("%s%.0f", climbArrow(*p), fabsf(p->climb)), WHITE);
  g.text(F(b612, 11), 120, 126, "HDG", CYAN);
  g.text(F(b612, 15), 120, 143, fmt("%03.0f°", p->track), WHITE);
  if (p->emergency()) g.text(F(b612, 14), 120, 172, p->squawk, RED);
  if (s.route.from[0] && !p->emergency()) {
    g.text(F(b612, 12), 120, 171, s.route.from, MAGENTA);
    g.text(F(b612, 12), 120, 186, s.route.to, MAGENTA);
  }
  g.text(F(b612, 11), 120, 222, fmt("%s %s", howFar(s, *p), compass8(p->bearing)), WHITE);
}
static void lookUp(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p || p->ground) { const char *a, *b; noTarget(s, a, b); message(g, a, b); return; }
  g.fill(BG);
  g.disc(120, 120, 108, SKYBLUE);
  // The ground is the lower cap of the same circle.
  Pt cap[14];
  const float edge = asinf(40.0f / 108.0f) * 57.29578f;
  for (int i = 0; i < 14; i++) cap[i] = polar(90 + edge + (180 - 2 * edge) * i / 13, 108);
  g.poly(cap, 14, EARTH);
  g.line(19, 160, 221, 160, 2, WHITE);
  for (int el = 10; el <= 80; el += 10) {
    const float y = 160 - el * 1.6f;
    if (y < 56) break;
    g.line(100, y, 140, y, 1, WHITE);
    g.text(F(b612, 11), 88, y + 4, fmt("%d", el), WHITE);
  }
  const float y = 160 - s.elevation * 1.6f;
  diamond(g, 182, y < 56 ? 56 : y, 11, MAGENTA, true);
  diamond(g, 182, y < 56 ? 56 : y, 11, WHITE, false);
  g.dashed(140, y < 56 ? 56 : y, 170, y < 56 ? 56 : y, 2, 4, 3, MAGENTA);
  g.text(F(b612, 18), 120, 44, fmt("%.0f° %s", p->bearing, compass8(p->bearing)), WHITE);
  g.text(F(b612, 18), 178, y < 56 ? 84 : y + 30, fmt("%.0f°", s.elevation), WHITE);
  g.text(F(b612, 14), 120, 188, p->name(), WHITE);
  g.text(F(b612, 12), 120, 206, howFar(s, *p), WHITE);
}
static void wind(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  g.ring(120, 120, 108, 1.2f, WHITE);
  for (int i = 0; i < 72; i++) g.line(polar(i * 5, i % 2 ? 105 : 101), polar(i * 5, 108), 1, WHITE);
  static const char *N[] = {"N", "9", "S", "27"};
  for (int i = 0; i < 4; i++) { const Pt at = polar(i * 90, 91); g.text(F(b612, 12), at.x, at.y + 4, N[i], WHITE); }
  if (k.runwayHeading >= 0) {
    const float h = k.runwayHeading;
    g.line(polar(h, 62), polar(h, 80), 4, MAGENTA);
    g.triangle(polar(h, 92), polar(h - 8, 76), polar(h + 8, 76), MAGENTA);
    g.line(polar(h + 180, 70), polar(h + 180, 96), 4, MAGENTA);
  }
  if (k.windDir >= 0 && k.windKt) {
    g.line(polar(k.windDir, 100), polar(k.windDir, 66), 3, CYAN);
    g.triangle(polar(k.windDir, 56), polar(k.windDir - 8, 70), polar(k.windDir + 8, 70), CYAN);
  }
  int head, cross;
  windOnRunway(k, head, cross);
  g.rect(72, 92, 96, 100, BG);
  g.text(F(b612, 13), 120, 105, fmt("RW %s", runwayName(k)), WHITE);
  g.text(F(b612, 12), 120, 127, windText(k), CYAN);
  g.text(F(b612, 15), 120, 148, fmt("XW %d", cross), AMBER);
  g.text(F(b612, 15), 120, 167, fmt("%s %d", head < 0 ? "TW" : "HW", abs(head)), head < 0 ? RED : GREEN);
  g.text(F(b612, 13), 120, 188, fmt("%s %s", k.category, k.station), GREEN);
}
static void gauge(Ink &g, float cx, float cy, float part, const char *value, const char *title) {
  g.arc(cx, cy, 32, 5, 225, 495, GREY);
  if (part > 0) g.arc(cx, cy, 32, 5, 225, 225 + 270 * (part > 1 ? 1 : part), GREEN);
  g.text(F(b612, 18), cx, cy + 6, value, WHITE);
  g.text(F(b612, 11), cx, cy + 31, title, CYAN);
}
static void log(Ink &g, const Scene &s) {
  const Tally &y = s.tally;
  g.fill(BG);
  g.ring(120, 120, 112, 2, GREY);
  g.text(F(b612, 11), 120, 34, "TODAY", CYAN);
  gauge(g, 74, 82, y.seen / 100.0f, fmt("%d", y.seen), "SEEN");
  gauge(g, 166, 82, y.newTypes / 10.0f, fmt("%d", y.newTypes), "NEW");
  gauge(g, 74, 162, y.highest / 45000.0f, fmt("%.0f", y.highest / 100), "MAX FL");
  gauge(g, 166, 162, y.closest < 0 ? 0 : 1 - y.closest / 10, y.closest < 0 ? "--" : fmt("%.1f", inUnits(y.closest, s.units)),
        fmt("MIN %s", unitName(s.units)));
}
static void report(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  g.ring(120, 120, 108, 1.2f, WHITE);
  g.text(F(b612, 15), 120, 38, k.station, WHITE);
  g.text(F(b612, 13), 120, 56, k.category, !strcmp(k.category, "VFR") ? GREEN : !strcmp(k.category, "MVFR") ? CYAN : RED);
  static const char *NAME[] = {"WIND", "VIS", "TEMP", "DEW", "BARO"};
  const char *value[] = {windText(k), visibilityText(k), temperature(k.tempC), temperature(k.dewC), altimeter(k.altimeterHpa)};
  for (int i = 0; i < 5; i++) {
    g.text(F(b612, 11), 38, 80 + i * 19, NAME[i], CYAN, LEFT);
    g.text(F(b612, 13), 84, 80 + i * 19, value[i], GREEN, LEFT);
  }
  g.text(F(b612, 12), 120, 176, cloudText(k), WHITE);
  g.text(F(b612, 11), 120, 193, weatherText(k), AMBER);
  g.text(F(b612, 11), 120, 211, reportAge(s), CYAN);
}
static void raw(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  g.ring(120, 120, 108, 1.2f, WHITE);
  g.text(F(b612, 13), 120, 36, "METAR", CYAN);
  drawReport(g, k, F(b612, 15), 21, F(b612, 12), 16, GREEN, 46, 192, 180);
  g.text(F(b612, 11), 120, 208, reportAge(s), CYAN);
}
static void plain(Ink &g, const Scene &s) {
  if (!s.sky.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  g.ring(120, 120, 108, 1.2f, WHITE);
  drawPlain(g, s, {F(b612, 11), F(b612, 18), F(b612, 13), F(b612, 26), F(b612, 12), CYAN, WHITE, GREEN, AMBER});
}
}  // namespace glass
