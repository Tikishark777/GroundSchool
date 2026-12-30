#pragma once
// Phosphor: the classic green scope.
#include "metar.h"

namespace phosphor {
static constexpr uint16_t BG = rgb(0x010801), ON = rgb(0x5cff7a), DIM = rgb(0x1c6b30), MID = rgb(0x3fc45c),
                          PALE = rgb(0xd9ffe0), ALERT = rgb(0xffc24a);

static void rim(Ink &g) { g.ring(120, 120, 112, 1.6f, DIM); }
static void message(Ink &g, const char *a, const char *b) {
  g.fill(BG);
  rim(g);
  g.text(F(mono, 22), 120, 118, a, ON);
  g.text(F(mono, 13), 120, 140, b, MID);
}
static void radar(Ink &g, const Scene &s) {
  g.fill(BG);
  g.ring(120, 120, RADAR_R, 1, DIM);
  g.ring(120, 120, RADAR_R * 2 / 3, 1, DIM);
  g.ring(120, 120, RADAR_R / 3, 1, DIM);
  g.line(120, 16, 120, 224, 1, DIM);
  g.line(16, 120, 224, 120, 1, DIM);
  for (int i = 0; i < 72; i++) g.line(polar(i * 5, 112.5f), polar(i * 5, 117.5f), 1, rgb(0x2e9c49));
  if (s.sweep >= 0) {
    for (int i = 0; i < 4; i++) g.wedge(120, 120, RADAR_R, s.sweep - 12 * (i + 1), s.sweep - 12 * i, ON, 8 - i * 2);
    g.line({120, 120}, polar(s.sweep, RADAR_R), 1.8f, ON);
  }
  for (int i = 0; i < s.fields; i++) {
    const Field &f = s.field[i];
    if (f.heading < 360) g.line(polar(f.heading, 5, f.x, f.y), polar(f.heading + 180, 5, f.x, f.y), 2, MID);
    else g.ring(f.x, f.y, 2.5f, 1, MID);
  }
  for (int i = 0; i < s.count; i++) {
    const Plane &p = s.plane[i];
    if (!p.inRange) continue;
    const uint16_t c = p.emergency() ? ALERT : s.altitudeColours ? altitudeColour(p) : ON;
    drawTrail(g, p, c, 1.3f);
    drawAhead(g, s, p, c);
    if (p.heli) { g.ring(p.x, p.y, 4, 1.4f, c); g.line(p.x - 6, p.y, p.x + 6, p.y, 1.2f, c); }
    else {
      const Pt n = polar(p.track, 8, p.x, p.y), l = polar(p.track + 145, 7, p.x, p.y), r = polar(p.track - 145, 7, p.x, p.y);
      g.triangle(n, l, r, c, glow(s, p));
    }
  }
  drawTags(g, s, F(mono, 11), ON, ALERT);
  g.text(F(mono, 13), 120, 27, "N", ON);
  g.text(F(mono, 13), 222, 116, "E", ON);
  g.text(F(mono, 13), 120, 224, "S", ON);
  g.text(F(mono, 13), 18, 116, "W", ON);
  g.text(F(mono, 11), 120, 206, s.feedOk ? fmt("RNG %d%s", s.range, unitName(s.units)) : s.note, ON);
}
static void clock(Ink &g, const Scene &s) {
  if (!s.time.ready) { message(g, "SYNCING", "TIME"); return; }
  const Time &t = s.time;
  g.fill(BG);
  rim(g);
  for (int i = 0; i < 60; i++) g.line(polar(i * 6, 102.5f), polar(i * 6, 109.5f), 1.8f, i <= t.utcSecond ? ON : DIM);
  g.text(F(mono, 14), 120, 66, "ZULU / UTC", ON);
  g.text(F(mono, 52), 120, 122, fmt("%02d:%02d", t.utcHour, t.utcMinute), ON);
  g.text(F(mono, 18), 120, 142, fmt(":%02dZ", t.utcSecond), ON);
  g.line(50, 152, 190, 152, 1, DIM);
  g.text(F(mono, 18), 120, 172, fmt("LOCAL %s%s", hhmm(t, s.clock24), ampm(t, s.clock24)), ON);
  g.text(F(mono, 12), 120, 190, fmt("%s %d %s · DAY %d", DAYS[t.weekday], t.day, MONTHS[t.month], t.yearDay), MID);
  if (s.sunset[0]) g.text(F(mono, 12), 120, 207, t.hour < 12 ? fmt("SUNRISE %s", s.sunrise) : fmt("SUNSET %s", s.sunset), MID);
}
static void card(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p) { const char *a, *b; noTarget(s, a, b); message(g, a, b); return; }
  g.fill(BG);
  rim(g);
  g.text(F(mono, 12), 120, 42, p->emergency() ? "EMERGENCY" : "NEAREST", p->emergency() ? ALERT : MID);
  g.text(F(mono, 30), 120, 70, p->name(), p->emergency() ? ALERT : ON);
  g.text(F(mono, 13), 120, 88, typeName(p->type), ON);
  if (s.route.from[0]) g.text(F(mono, 18), 120, 110, fmt("%s → %s", s.route.from, s.route.to), ON);
  else g.text(F(mono, 13), 120, 108, "ROUTE NOT LISTED", MID);
  g.line(34, 120, 206, 120, 1, DIM);
  g.text(F(mono, 14), 74, 140, p->ground ? "ON GROUND" : fmt("%sFT", altitudeText(*p)), ON);
  g.text(F(mono, 14), 166, 140, fmt("%s%s", climbArrow(*p)[0] ? climbArrow(*p) : "LEVEL", climbArrow(*p)[0] ? thousands(labs((long)p->climb)) : ""), ON);
  g.text(F(mono, 14), 74, 162, fmt("%.0fKT", p->speed), ON);
  g.text(F(mono, 14), 166, 162, fmt("HDG %03.0f", p->track), ON);
  g.text(F(mono, 14), 74, 184, fmt("%s %s", howFar(s, *p), compass8(p->bearing)), ON);
  g.text(F(mono, 14), 166, 184, p->squawk[0] ? fmt("SQ %s", p->squawk) : "SQ ----", p->emergency() ? ALERT : ON);
  g.text(F(mono, 11), 120, 210, p->reg[0] ? p->reg : p->hex, MID);
}
static void lookUp(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p || p->ground) { const char *a, *b; noTarget(s, a, b); message(g, a, b); return; }
  g.fill(BG);
  rim(g);
  for (int i = 0; i < 48; i++) g.arc(120, 120, 100, 1, i * 7.5f, i * 7.5f + 3, DIM);
  g.text(F(mono, 13), 120, 24, "N", ON);
  const float b = p->bearing;
  g.triangle(polar(b, 105), polar(b - 13, 78), polar(b + 13, 78), ON);
  // Keep the words clear of the arrow when it points up or down.
  const int shift = b < 45 || b > 315 ? 12 : b > 135 && b < 225 ? -12 : 0;
  g.text(F(mono, 34), 120, 112 + shift, fmt("LOOK %s", compass8(b)), ON);
  g.text(F(mono, 38), 120, 152 + shift, fmt("%.0f° UP", s.elevation), ON);
  g.text(F(mono, 15), 120, 180 + shift, fmt("%s · %s", p->name(), howFar(s, *p)), ON);
  const int fists = (int)(s.elevation / 10 + 0.5f);
  g.text(F(mono, 12), 120, 200 + shift, s.elevation >= 75 ? "ALMOST OVERHEAD" : s.elevation < 7 ? "LOW ON THE HORIZON"
         : fmt("ABOUT %d FIST%s HIGH", fists ? fists : 1, fists > 1 ? "S" : ""), MID);
}
static void wind(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  rim(g);
  g.text(F(mono, 14), 120, 32, fmt("%s · %s", k.station, k.category), ON);
  const float hdg = k.runwayHeading < 0 ? 0 : k.runwayHeading;
  drawRunwayBox(g, 120, 108, hdg, 112, 26, ON, BG, false);
  const Pt no = polar(hdg + 180, 46, 120, 108);
  g.text(F(mono, 11), no.x, no.y + 4, runwayName(k), ON);
  if (k.windDir >= 0 && k.windKt) {
    const Pt a = polar(k.windDir, 78, 120, 108), b = polar(k.windDir, 40, 120, 108);
    g.line(a, b, 3, PALE);
    g.triangle(polar(k.windDir, 30, 120, 108), polar(k.windDir - 12, 45, 120, 108), polar(k.windDir + 12, 45, 120, 108), PALE);
  }
  int head, cross;
  windOnRunway(k, head, cross);
  g.rect(52, 174, 136, 50, BG);  // a southerly wind arrow passes behind the figures
  g.text(F(mono, 15), 120, 188, windText(k), ON);
  g.text(F(mono, 13), 120, 204, fmt("XWIND %d · %s %d", cross, head < 0 ? "TAIL" : "HEAD", abs(head)), ON);
  g.text(F(mono, 11), 120, 219, fmt("%s · %s", altimeter(k.altimeterHpa), temperature(k.tempC)), MID);
}
static void log(Ink &g, const Scene &s) {
  const Tally &y = s.tally;
  g.fill(BG);
  rim(g);
  g.text(F(mono, 13), 120, 40, "SPOTTER'S LOG", ON);
  g.text(F(mono, 46), 120, 92, fmt("%d", y.seen), ON);
  g.text(F(mono, 12), 120, 108, "AIRCRAFT TODAY", MID);
  g.line(34, 118, 206, 118, 1, DIM);
  g.text(F(mono, 14), 120, 138, y.closest < 0 ? "CLOSEST --" : fmt("CLOSEST %.1f %s", inUnits(y.closest, s.units), unitName(s.units)), ON);
  g.text(F(mono, 14), 120, 158, fmt("HIGHEST %s FT", thousands((long)y.highest)), ON);
  g.text(F(mono, 14), 120, 178, fmt("TOP TYPE %s", y.topType[0] ? y.topType : "--"), ON);
  g.text(F(mono, 14), 120, 198, fmt("NEW TYPES %d", y.newTypes), ON);
  int hour;
  const float most = busiest(y, hour);
  for (int i = 0; most > 0 && i < 24; i++) {
    const int h = (int)(12 * y.hours[i] / most + 0.5f);
    g.rect(72 + i * 4, 217 - h, 3, h, ON);
  }
}
static void report(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  rim(g);
  g.text(F(mono, 14), 120, 36, fmt("%s · %s", k.station, k.category), ON);
  g.line(44, 46, 196, 46, 1, DIM);
  g.text(F(mono, 18), 120, 70, windText(k), ON);
  g.text(F(mono, 15), 120, 92, fmt("VIS %s", visibilityText(k)), ON);
  g.text(F(mono, 15), 120, 112, cloudText(k), ON);
  g.text(F(mono, 15), 120, 132, fmt("TEMP %s  DEW %s", temperature(k.tempC), temperature(k.dewC)), ON);
  g.text(F(mono, 15), 120, 152, fmt("ALTIMETER %s", altimeter(k.altimeterHpa)), ON);
  g.text(F(mono, 14), 120, 176, weatherText(k), ALERT);
  g.line(44, 188, 196, 188, 1, DIM);
  g.text(F(mono, 12), 120, 206, reportAge(s), MID);
}
static void raw(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  rim(g);
  g.text(F(mono, 14), 120, 36, fmt("METAR · %s", k.category), MID);
  drawReport(g, k, F(mono, 18), 22, F(mono, 14), 17, ON, 46, 196, 188);
  g.text(F(mono, 12), 120, 212, reportAge(s), MID);
}
static void plain(Ink &g, const Scene &s) {
  if (!s.sky.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  rim(g);
  drawPlain(g, s, {F(mono, 12), F(mono, 18), F(mono, 14), F(mono, 34), F(mono, 14), MID, ON, ON, ALERT});
}
}  // namespace phosphor
