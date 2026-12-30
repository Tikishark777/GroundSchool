#pragma once
// Night Red: big, dim and red only.
#include "metar.h"

namespace night {
static constexpr uint16_t BG = rgb(0x050000), RED = rgb(0xff3b30), MID = rgb(0xc22a22), DIM = rgb(0x5a1410);

static void message(Ink &g, const char *a, const char *b) {
  g.fill(BG);
  g.ring(120, 120, 112, 2, DIM);
  g.text(F(raj, 26), 120, 118, a, RED);
  g.text(F(raj, 15), 120, 142, b, MID);
}
static void dots(Ink &g, float r, int n, uint16_t c, float size = 1.3f) {
  for (int i = 0; i < n; i++) { const Pt p = polar(i * 360.0f / n, r); g.disc(p.x, p.y, size, c); }
}
static void radar(Ink &g, const Scene &s) {
  g.fill(BG);
  dots(g, RADAR_R, 72, DIM);
  dots(g, RADAR_R * 2 / 3, 48, DIM);
  dots(g, RADAR_R / 3, 24, DIM);
  g.disc(120, 120, 3, RED);
  if (s.sweep >= 0) g.line({120, 120}, polar(s.sweep, RADAR_R), 1.4f, DIM);
  for (int i = 0; i < s.fields; i++) g.ring(s.field[i].x, s.field[i].y, 3, 1.2f, MID);
  for (int i = 0; i < s.count; i++) {
    const Plane &p = s.plane[i];
    if (!p.inRange) continue;
    for (int k = 0; k < p.trailCount && k < 3; k++) g.disc(p.trail[k][0], p.trail[k][1], 3 - k * 0.7f, RED, 24 - k * 6);
    g.disc(p.x, p.y, p.emergency() ? 6.5f : 4.5f, RED, glow(s, p));
    if (p.emergency()) g.ring(p.x, p.y, 10, 1.5f, RED);
    g.line({p.x, p.y}, polar(p.track, 10, p.x, p.y), 1.6f, RED);
  }
  drawTags(g, s, F(raj, 13), RED, RED);
  g.text(F(raj, 15), 120, 30, "N", MID);
  g.text(F(raj, 13), 120, 218, s.feedOk ? fmt("%d %s", s.range, unitName(s.units)) : s.note, MID);
}
static void clock(Ink &g, const Scene &s) {
  if (!s.time.ready) { message(g, "SYNCING", "TIME"); return; }
  const Time &t = s.time;
  g.fill(BG);
  const Pt p = polar(t.utcSecond * 6, 108);
  g.disc(p.x, p.y, 4, RED);
  g.text(F(raj, 18), 120, 64, "ZULU", MID);
  g.text(F(raj, 84), 120, 138, fmt("%02d%02d", t.utcHour, t.utcMinute), RED);
  g.text(F(raj, 22), 120, 172, fmt("%s%s LOCAL", hhmm(t, s.clock24), ampm(t, s.clock24)), MID);
  g.text(F(raj, 15), 120, 198, fmt("%d %s", t.day, MONTHS[t.month]), MID);
}
static void card(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p) { const char *a, *b; noTarget(s, a, b); message(g, a, b); return; }
  g.fill(BG);
  if (p->emergency()) g.ring(120, 120, 114, 6, RED);
  if (strlen(p->name()) > 7) g.text(F(raj, 30), 120, 56, p->name(), RED);
  else g.text(F(raj, 38), 120, 58, p->name(), RED);
  g.text(F(raj, 15), 120, 78, p->emergency() ? fmt("EMERGENCY %s", p->squawk) : typeName(p->type), MID);
  g.text(F(raj, 58), 120, 128, p->ground ? "GND" : fmt("%.0f", p->alt / 100), RED);
  g.text(F(raj, 13), 120, 146, p->ground ? "ON THE GROUND" : fmt("HUNDRED FEET %s", climbArrow(*p)), MID);
  g.text(F(raj, 22), 120, 175, fmt("%s %s", howFar(s, *p), compass8(p->bearing)), RED);
  if (s.route.from[0]) g.text(F(raj, 15), 120, 198, fmt("%s → %s", s.route.from, s.route.to), MID);
}
static void lookUp(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p || p->ground) { const char *a, *b; noTarget(s, a, b); message(g, a, b); return; }
  g.fill(BG);
  g.ring(120, 120, 112, 2, DIM);
  const float b = p->bearing;
  const Pt tip = polar(b, 104), neck = polar(b, 78), tail = polar(b, 52);
  g.triangle(tip, polar(b - 90, 20, neck.x, neck.y), polar(b + 90, 20, neck.x, neck.y), RED);
  g.line(neck, tail, 13, RED);
  const int shift = b < 60 || b > 300 ? 8 : b > 120 && b < 240 ? -52 : 0;
  g.text(F(raj, 46), 120, 140 + shift, compass8(b), RED);
  g.text(F(raj, 46), 120, 188 + shift, fmt("%.0f°", s.elevation), RED);
  g.text(F(raj, 13), 120, 209 + shift, p->name(), MID);
}
static void wind(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  g.ring(120, 120, 112, 2, DIM);
  const float hdg = k.runwayHeading < 0 ? 0 : k.runwayHeading;
  drawRunwayBox(g, 120, 100, hdg, 108, 18, MID, BG, false);
  if (k.windDir >= 0 && k.windKt) {
    g.line(polar(k.windDir, 82, 120, 100), polar(k.windDir, 36, 120, 100), 4, RED);
    g.line(polar(k.windDir, 34, 120, 100), polar(k.windDir - 18, 48, 120, 100), 4, RED);
    g.line(polar(k.windDir, 34, 120, 100), polar(k.windDir + 18, 48, 120, 100), 4, RED);
  }
  int head, cross;
  windOnRunway(k, head, cross);
  g.rect(56, 162, 128, 50, BG);  // a southerly wind arrow passes behind the figures
  g.text(F(raj, 15), 120, 30, k.category, MID);
  g.text(F(raj, 30), 120, 184, windShort(k), RED);
  g.text(F(raj, 15), 120, 206, fmt("XWIND %d · RW %s", cross, runwayName(k)), MID);
}
static void log(Ink &g, const Scene &s) {
  const Tally &y = s.tally;
  g.fill(BG);
  dots(g, 108, 37, RED, 2.4f);
  g.text(F(raj, 15), 120, 66, "TODAY", MID);
  g.text(F(raj, 86), 120, 142, fmt("%d", y.seen), RED);
  g.text(F(raj, 15), 120, 166, "AIRCRAFT", MID);
  g.text(F(raj, 18), 120, 196, fmt("%d NEW TYPE%s", y.newTypes, y.newTypes == 1 ? "" : "S"), RED);
}
static void report(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  g.ring(120, 120, 112, 2, DIM);
  g.text(F(raj, 15), 120, 32, k.station, MID);
  g.text(F(raj, 38), 120, 74, k.category, RED);
  g.text(F(raj, 30), 120, 112, windShort(k), RED);
  g.text(F(raj, 18), 120, 138, cloudText(k), RED);
  g.text(F(raj, 18), 120, 162, fmt("VIS %s · %s", visibilityText(k), temperature(k.tempC)), RED);
  g.text(F(raj, 22), 120, 188, altimeter(k.altimeterHpa), RED);
  g.text(F(raj, 13), 120, 210, reportAge(s), MID);
}
static void raw(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  g.ring(120, 120, 112, 2, DIM);
  g.text(F(raj, 15), 120, 34, "METAR", MID);
  drawReport(g, k, F(raj, 22), 25, F(raj, 15), 18, RED, 44, 196, 188);
  g.text(F(raj, 13), 120, 212, reportAge(s), MID);
}
static void plain(Ink &g, const Scene &s) {
  if (!s.sky.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  g.ring(120, 120, 112, 2, DIM);
  drawPlain(g, s, {F(raj, 13), F(raj, 22), F(raj, 15), F(raj, 38), F(raj, 15), MID, RED, RED, MID});
}
}  // namespace night
