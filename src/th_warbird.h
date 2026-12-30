#pragma once
// Warbird 1944: brass bezels, typed cards and an amber wartime scope.
#include "metar.h"

namespace warbird {
static constexpr uint16_t BRASS = rgb(0xb08d4a), BRASS2 = rgb(0x6e5424), SCREW = rgb(0xd8bd7a), CREAM = rgb(0xefe4c6),
                          INK = rgb(0x2a2116), AMBER = rgb(0xffb83d), RED = rgb(0xa8321f), DARK = rgb(0x1c1408),
                          RULE = rgb(0x8a5c14), BOARD = rgb(0x24301f);

static void bezel(Ink &g, uint16_t face) {
  g.fill(BRASS2);
  g.disc(120, 120, 119, BRASS);
  g.disc(120, 120, 107, face);
  g.ring(120, 120, 120, 2, BRASS2);
  g.ring(120, 120, 107, 2, BRASS2);
  for (int d = 45; d < 360; d += 90) {
    const Pt p = polar(d, 113.5f);
    g.disc(p.x, p.y, 3.6f, SCREW);
    g.ring(p.x, p.y, 3.6f, 1, BRASS2);
    g.line(p.x - 2, p.y + 1, p.x + 2, p.y - 1, 1, BRASS2);
  }
}
static void message(Ink &g, const char *a, const char *b) {
  bezel(g, CREAM);
  g.text(F(ops, 22), 120, 118, a, INK);
  g.text(F(elite, 13), 120, 142, b, RED);
}
static void radar(Ink &g, const Scene &s) {
  bezel(g, DARK);
  for (int i = 1; i <= 3; i++) g.ring(120, 120, 99 * i / 3, 1, RULE);
  g.line(120, 21, 120, 219, 1, RULE);
  g.line(21, 120, 219, 120, 1, RULE);
  const float scale = 99 / RADAR_R;
  if (s.sweep >= 0) {
    for (int i = 0; i < 3; i++) g.wedge(120, 120, 99, s.sweep - 14 * (i + 1), s.sweep - 14 * i, AMBER, 9 - i * 3);
    g.line({120, 120}, polar(s.sweep, 99), 2, AMBER);
  }
  // This scope is a little smaller than the others, inside its brass.
  static Scene small;
  small.count = s.count; small.tags = s.tags; small.sweep = s.sweep;
  for (int i = 0; i < s.count; i++) {
    small.plane[i] = s.plane[i];
    Plane &p = small.plane[i];
    p.x = 120 + (p.x - 120) * scale;
    p.y = 120 + (p.y - 120) * scale;
    for (int k = 0; k < p.trailCount; k++) {
      p.trail[k][0] = 120 + (p.trail[k][0] - 120) * scale;
      p.trail[k][1] = 120 + (p.trail[k][1] - 120) * scale;
    }
  }
  for (int i = 0; i < s.fields; i++) {
    const float x = 120 + (s.field[i].x - 120) * scale, y = 120 + (s.field[i].y - 120) * scale;
    g.line(x - 4, y, x + 4, y, 1.4f, CREAM);
    g.line(x, y - 4, x, y + 4, 1.4f, CREAM);
  }
  for (int i = 0; i < small.count; i++) {
    const Plane &p = small.plane[i];
    if (!p.inRange) continue;
    const uint16_t c = p.emergency() ? CREAM : s.altitudeColours ? altitudeColour(p) : AMBER;
    drawTrail(g, p, c, 1.2f);
    // An elongated blip, lying across the line from the centre.
    g.line(polar(p.bearing + 90, 3.5f, p.x, p.y), polar(p.bearing - 90, 3.5f, p.x, p.y), p.emergency() ? 9 : 7, c, glow(s, p));
  }
  drawTags(g, small, F(elite, 11), AMBER, CREAM);
  g.text(F(elite, 13), 120, 34, "N", AMBER);
  g.text(F(elite, 11), 120, 208, s.feedOk ? fmt("%d %s", s.range, s.units == 2 ? "KM" : s.units == 1 ? "NAUT MI" : "MILES") : s.note, AMBER);
}
static void clock(Ink &g, const Scene &s) {
  if (!s.time.ready) { message(g, "STAND BY", "SETTING THE CLOCK"); return; }
  const Time &t = s.time;
  bezel(g, CREAM);
  for (int i = 0; i < 24; i++) g.line(polar(i * 15, 96), polar(i * 15, 104), i % 3 ? 1 : 2, INK);
  for (int h = 0; h < 24; h += 3) {
    const Pt at = polar(h * 15, 84);
    g.text(F(elite, 14), at.x, at.y + 5, h ? fmt("%d", h) : "24", INK);
  }
  g.text(F(elite, 11), 120, 70, "ZULU", RED);
  g.text(F(elite, 11), 120, 184, fmt("%s %d", MONTHS[t.month], t.day), INK);
  g.rect(92, 142, 56, 20, INK);
  g.text(F(elite, 13), 120, 157, hhmm(t, s.clock24), CREAM);
  g.text(F(elite, 11), 120, 173, "LOCAL", INK);
  g.line({120, 120}, polar((t.utcHour + t.utcMinute / 60.0f) * 15, 56), 6, INK);
  g.line({120, 120}, polar(t.utcMinute * 6 + t.utcSecond * 0.1f, 76), 3, INK);
  g.line(polar(t.utcSecond * 6 + 180, 16), polar(t.utcSecond * 6, 74), 1.4f, RED);
  g.disc(120, 120, 6, BRASS);
  g.ring(120, 120, 6, 1, INK);
}
static void card(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p) { const char *a, *b; noTarget(s, a, b); message(g, s.feedOk ? "ALL CLEAR" : a, b); return; }
  bezel(g, CREAM);
  g.text(F(elite, 11), 120, 40, p->emergency() ? fmt("MAYDAY %s", p->squawk) : "RECOGNITION CARD", RED);
  g.text(F(ops, 22), 120, 63, p->name(), p->emergency() ? RED : INK);
  if (p->heli) {
    g.disc(120, 101, 9, INK); g.line(120, 101, 120, 126, 4, INK); g.line(92, 101, 148, 101, 2.5f, INK); g.line(120, 74, 120, 126, 1.5f, INK);
  } else drawPlaneShape(g, 120, 99, 90, 2.9f, INK);
  g.line(40, 128, 200, 128, 1.2f, INK);
  g.text(F(elite, 12), 120, 142, typeName(p->type), INK);
  g.text(F(elite, 12), 120, 157, s.route.from[0] ? fmt("%s - %s", s.route.fromCity, s.route.toCity) : p->reg, INK);
  g.text(F(elite, 12), 120, 172, p->ground ? "ON THE GROUND" : fmt("%s FT %s", altitudeText(*p),
         p->climb > 250 ? "CLIMBING" : p->climb < -250 ? "DESCENDING" : "LEVEL"), INK);
  g.text(F(elite, 12), 120, 187, fmt("%.0f KT  HDG %03.0f", p->speed, p->track), INK);
  g.text(F(elite, 12), 120, 202, fmt("%s %s", howFar(s, *p), compassWord(p->bearing)), INK);
}
static void lookUp(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p || p->ground) { const char *a, *b; noTarget(s, a, b); message(g, s.feedOk ? "ALL CLEAR" : a, b); return; }
  bezel(g, CREAM);
  for (int i = 0; i < 72; i++) g.line(polar(i * 5, 94), polar(i * 5, 102), 1, INK);
  const float b = p->bearing;
  static const char *N[] = {"N", "E", "S", "W"};
  for (int i = 0; i < 4; i++) { const Pt at = polar(i * 90, 82); g.text(F(elite, 15), at.x, at.y + 5, N[i], INK); }
  g.triangle(polar(b, 70), polar(b + 90, 9), polar(b - 90, 9), RED);
  g.triangle(polar(b + 180, 44), polar(b + 90, 9), polar(b - 90, 9), INK);
  g.disc(120, 120, 7, BRASS);
  g.ring(120, 120, 7, 1, INK);
  const bool south = b > 130 && b < 230;
  g.rect(76, south ? 66 : 150, 88, 28, INK);
  g.text(F(elite, 18), 120, south ? 86 : 170, fmt("%.0f° UP", s.elevation), AMBER);
  g.text(F(elite, 11), 120, south ? 58 : 60, fmt("BEARING %03.0f", b), RED);
}
static void wind(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "AWAITING REPORT"); return; }
  bezel(g, CREAM);
  g.text(F(elite, 11), 120, 46, fmt("WIND · %s · %s", k.station, k.category), RED);
  g.line(62, 66, 62, 150, 4, INK);
  // The sock droops in light air and stands out in a strong wind.
  const float fill = k.windKt >= 15 ? 1 : k.windKt / 15.0f;
  for (int i = 0; i < 5; i++) {
    const float x0 = 64 + i * 20, x1 = x0 + 20;
    const float d0 = (1 - fill) * i * i * 2.0f, d1 = (1 - fill) * (i + 1) * (i + 1) * 2.0f;
    const Pt q[4] = {{x0, 72 + i * 2 + d0}, {x1, 74 + i * 2 + d1}, {x1, 102 - i * 1.6f + d1}, {x0, 102 - i * 1.4f + d0}};
    g.poly(q, 4, i % 2 ? CREAM : RED);
    for (int e = 0; e < 4; e++) g.line(q[e], q[(e + 1) % 4], 1.2f, INK);
  }
  g.text(F(elite, 13), 120, 134 + (fill < 0.5f ? 8 : 0), k.windDir < 0 ? (k.windKt ? fmt("VARIABLE %d KT", k.windKt) : "CALM")
         : fmt("%03d° AT %d KT", k.windDir, k.windKt), INK);
  if (k.gustKt) g.text(F(elite, 11), 120, 150 + (fill < 0.5f ? 6 : 0), fmt("GUSTING %d", k.gustKt), INK);
  int head, cross;
  windOnRunway(k, head, cross);
  g.rect(50, 160, 140, 22, INK);
  g.text(F(elite, 13), 120, 176, fmt("CROSSWIND %d", cross), AMBER);
  g.text(F(elite, 11), 120, 200, fmt("RUNWAY %s", runwayName(k)), INK);
}
static void log(Ink &g, const Scene &s) {
  const Tally &y = s.tally;
  bezel(g, BOARD);
  g.text(F(elite, 11), 120, 46, "TODAY'S TALLY", CREAM);
  // Chalk marks in fives, up to forty; beyond that each mark counts for more.
  const int each = y.seen > 40 ? (y.seen + 39) / 40 : 1, marks = (y.seen + each - 1) / each;
  for (int n = 0; n < (marks + 4) / 5 && n < 8; n++) {
    const int x0 = 52 + (n % 4) * 38, y0 = 62 + (n / 4) * 36, here = marks - n * 5 > 5 ? 5 : marks - n * 5;
    for (int i = 0; i < here && i < 4; i++) g.line(x0 + i * 6, y0, x0 + i * 6, y0 + 24, 2, CREAM);
    if (here == 5) g.line(x0 - 4, y0 + 20, x0 + 23, y0 + 4, 2, CREAM);
  }
  g.text(F(elite, 17), 120, 154, fmt("%d AIRCRAFT", y.seen), CREAM);
  g.text(F(elite, 12), 120, 176, fmt("%d NEW TYPE%s", y.newTypes, y.newTypes == 1 ? "" : "S"), AMBER);
  g.text(F(elite, 12), 120, 194, y.closest < 0 ? "CLOSEST --" : fmt("CLOSEST %.1f %s", inUnits(y.closest, s.units), unitName(s.units)), CREAM);
}
static void report(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "AWAITING REPORT"); return; }
  bezel(g, CREAM);
  g.text(F(elite, 11), 120, 42, "WEATHER REPORT", RED);
  g.text(F(ops, 22), 120, 66, k.station, INK);
  g.line(44, 75, 196, 75, 1.2f, INK);
  g.text(F(elite, 13), 120, 92, fmt("WIND %s", windText(k)), INK);
  g.text(F(elite, 13), 120, 109, fmt("VISIBILITY %s", visibilityText(k)), INK);
  g.text(F(elite, 13), 120, 126, cloudText(k), INK);
  g.text(F(elite, 13), 120, 143, fmt("TEMP %s  DEW %s", temperature(k.tempC), temperature(k.dewC)), INK);
  g.text(F(elite, 13), 120, 160, fmt("ALTIMETER %s", altimeter(k.altimeterHpa)), INK);
  g.text(F(elite, 11), 120, 175, weatherText(k), RED);
  g.rect(70, 182, 100, 20, INK);
  g.text(F(elite, 13), 120, 197, k.category, AMBER);
  g.text(F(elite, 11), 120, 215, reportAge(s), INK);
}
static void raw(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "AWAITING REPORT"); return; }
  bezel(g, CREAM);
  g.text(F(elite, 11), 120, 42, "TELETYPE · METAR", RED);
  g.line(44, 50, 196, 50, 1.2f, INK);
  drawReport(g, k, F(elite, 15), 20, F(elite, 12), 16, INK, 54, 190, 172);
  g.line(44, 194, 196, 194, 1.2f, INK);
  g.text(F(elite, 11), 120, 209, reportAge(s), INK);
}
static void plain(Ink &g, const Scene &s) {
  if (!s.sky.ready) { message(g, "WEATHER", "AWAITING REPORT"); return; }
  bezel(g, CREAM);
  drawPlain(g, s, {F(elite, 11), F(elite, 17), F(elite, 13), F(ops, 22), F(elite, 12), RED, INK, INK, RED});
}
}  // namespace warbird
