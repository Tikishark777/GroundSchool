#pragma once
// Tower: a modern controller's scope, data blocks and flight strips.
#include "metar.h"

namespace tower {
static constexpr uint16_t BG = rgb(0x0f1a27), WHITE = rgb(0xeef4fa), GREY = rgb(0x7f93a8), AMBER = rgb(0xffc24a),
                          BLUE = rgb(0x6fc3ff), LINE = rgb(0x2b4055), STRIP = rgb(0x18283a), GREEN = rgb(0x2e7d4f),
                          RED = rgb(0xff6a55);

static void rim(Ink &g) { g.ring(120, 120, 112, 2, LINE); }
static void message(Ink &g, const char *a, const char *b) {
  g.fill(BG);
  rim(g);
  g.text(F(plexb, 22), 120, 118, a, WHITE);
  g.text(F(plex, 13), 120, 140, b, GREY);
}
static void radar(Ink &g, const Scene &s) {
  g.fill(BG);
  g.ring(120, 120, RADAR_R, 1, LINE);
  for (int i = 0; i < 60; i++) g.arc(120, 120, RADAR_R / 2, 1, i * 6, i * 6 + 2, LINE);
  for (int i = 0; i < 36; i++) g.line(polar(i * 10, 108), polar(i * 10, 114), 1, GREY);
  if (s.sweep >= 0) g.line({120, 120}, polar(s.sweep, RADAR_R), 1.2f, LINE);
  for (int i = 0; i < s.fields; i++) {
    const Field &f = s.field[i];
    if (f.heading < 360) {
      g.line(polar(f.heading, 7, f.x, f.y), polar(f.heading + 180, 7, f.x, f.y), 3, WHITE);
      g.dashed(polar(f.heading + 180, 9, f.x, f.y).x, polar(f.heading + 180, 9, f.x, f.y).y,
               polar(f.heading + 180, 26, f.x, f.y).x, polar(f.heading + 180, 26, f.x, f.y).y, 1, 4, 4, LINE);
    } else g.ring(f.x, f.y, 3, 1, GREY);
    if (i == 0) g.text(F(plex, 11), f.x, f.y + 20, f.code, GREY);
  }
  static uint16_t colours[MAX_PLANES];
  for (int i = 0; i < s.count; i++) {
    const Plane &p = s.plane[i];
    colours[i] = p.military ? AMBER : p.climb < -250 ? BLUE : WHITE;
    if (s.altitudeColours) colours[i] = altitudeColour(p);
    if (p.emergency()) colours[i] = RED;
    if (!p.inRange) continue;
    drawTrail(g, p, colours[i], 1.6f);
    drawAhead(g, s, p, LINE);
    const float x = p.x, y = p.y;
    g.line(x - 4, y - 4, x + 4, y - 4, 1.4f, colours[i]);
    g.line(x + 4, y - 4, x + 4, y + 4, 1.4f, colours[i]);
    g.line(x + 4, y + 4, x - 4, y + 4, 1.4f, colours[i]);
    g.line(x - 4, y + 4, x - 4, y - 4, 1.4f, colours[i]);
  }
  drawTags(g, s, F(plex, 12), WHITE, RED, colours, true);
  g.text(F(plex, 11), 120, 24, "360", GREY);
  g.text(F(plex, 11), 120, 222, s.feedOk ? fmt("%d %s", s.range, unitName(s.units)) : s.note, GREY);
}
static void clock(Ink &g, const Scene &s) {
  if (!s.time.ready) { message(g, "SYNCING", "TIME"); return; }
  const Time &t = s.time;
  g.fill(BG);
  for (int i = 0; i < 60; i++) {
    g.line(polar(i * 6, 100), polar(i * 6, 108), 2, LINE);
    if (i <= t.utcSecond) { const Pt p = polar(i * 6, 104); g.disc(p.x, p.y, 2.6f, AMBER); }
  }
  g.text(F(plex, 13), 120, 62, "UTC", AMBER);
  g.text(F(plexb, 58), 120, 128, fmt("%02d:%02d", t.utcHour, t.utcMinute), WHITE);
  g.line(52, 144, 188, 144, 1, LINE);
  g.text(F(plex, 11), 84, 170, "LOCAL", GREY);
  g.text(F(plex, 18), 84, 189, hhmm(t, s.clock24), WHITE);
  g.text(F(plex, 11), 156, 170, "DAY", GREY);
  g.text(F(plex, 18), 156, 189, fmt("%d", t.yearDay), WHITE);
  g.text(F(plex, 11), 120, 210, fmt("%s %d %s", DAYS[t.weekday], t.day, MONTHS[t.month]), GREY);
}
static void card(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p) { const char *a, *b; noTarget(s, a, b); message(g, a, b); return; }
  g.fill(BG);
  rim(g);
  const uint16_t mark = p->emergency() ? RED : AMBER;
  g.text(F(plex, 11), 120, 36, "FLIGHT STRIP", GREY);
  g.rect(30, 46, 180, 146, STRIP);
  g.frame(30, 46, 180, 146, p->emergency() ? RED : GREY);
  g.rect(30, 46, 8, 146, mark);
  g.text(F(plexb, 24), 124, 72, p->name(), p->emergency() ? RED : WHITE);
  g.text(F(plex, 12), 124, 89, fmt("%s  ·  %s", p->type[0] ? p->type : "----", p->reg[0] ? p->reg : p->hex), GREY);
  g.line(38, 96, 210, 96, 1, LINE);
  if (s.route.from[0]) g.text(F(plex, 16), 124, 116, fmt("%s → %s", s.route.from, s.route.to), AMBER);
  else g.text(F(plex, 13), 124, 115, "ROUTE NOT LISTED", GREY);
  g.line(38, 126, 210, 126, 1, LINE);
  g.line(124, 126, 124, 192, 1, LINE);
  g.text(F(plex, 11), 81, 140, "ALT", GREY);
  g.text(F(plex, 13), 81, 155, fmt("%s %s", altitudeText(*p), climbArrow(*p)), WHITE);
  g.text(F(plex, 11), 167, 140, "GS", GREY);
  g.text(F(plex, 13), 167, 155, fmt("%.0f KT", p->speed), WHITE);
  g.text(F(plex, 11), 81, 172, "RANGE", GREY);
  g.text(F(plex, 13), 81, 187, fmt("%s %s", howFar(s, *p), compass8(p->bearing)), WHITE);
  g.text(F(plex, 11), 167, 172, "SQUAWK", GREY);
  g.text(F(plex, 13), 167, 187, p->squawk[0] ? p->squawk : "----", p->emergency() ? RED : WHITE);
  g.text(F(plex, 11), 120, 212, p->emergency() ? "EMERGENCY SQUAWK" : "NEAREST AIRCRAFT", p->emergency() ? RED : GREY);
}
static void lookUp(Ink &g, const Scene &s) {
  const Plane *p = s.chosen();
  if (!p || p->ground) { const char *a, *b; noTarget(s, a, b); message(g, a, b); return; }
  g.fill(BG);
  rim(g);
  for (int i = 0; i < 72; i++) g.line(polar(i * 5, 104), polar(i * 5, 110), 1, LINE);
  const float b = p->bearing;
  for (int d = 0; d < 360; d += 90) {
    float off = fabsf(fmodf(b - d + 540, 360) - 180);
    if (off < 35) continue;
    const Pt at = polar(d, 94);
    g.text(F(plex, 12), at.x, at.y + 4, compass8(d), GREY);
  }
  g.arc(120, 120, 107, 8, b - 15 + 360, b + 15 + 360, AMBER);
  const Pt pl = polar(b, 80);
  drawPlaneShape(g, pl.x, pl.y, b + 180, 1.6f, AMBER);
  const int shift = b > 135 && b < 225 ? -16 : b < 45 || b > 315 ? 10 : 0;
  g.text(F(plex, 30), 120, 112 + shift, fmt("%.0f°", b), WHITE);
  g.text(F(plex, 11), 120, 128 + shift, compassWord(b), GREY);
  g.text(F(plexb, 34), 120, 166 + shift, fmt("UP %.0f°", s.elevation), AMBER);
  g.text(F(plex, 12), 120, 188 + shift, fmt("%s · %s", p->name(), howFar(s, *p)), WHITE);
}
static void wind(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  rim(g);
  for (int i = 0; i < 36; i++) g.line(polar(i * 10, 100), polar(i * 10, 110), 1, GREY);
  static const char *N[] = {"36", "09", "18", "27"};
  for (int i = 0; i < 4; i++)
    if (i != 2) { const Pt at = polar(i * 90, 90); g.text(F(plex, 11), at.x, at.y + 4, N[i], GREY); }
  const float hdg = k.runwayHeading < 0 ? 0 : k.runwayHeading;
  drawRunwayBox(g, 120, 108, hdg, 104, 20, WHITE, STRIP, true);
  if (k.windDir >= 0 && k.windKt) {
    g.line(polar(k.windDir, 82, 120, 108), polar(k.windDir, 42, 120, 108), 3, BLUE);
    g.triangle(polar(k.windDir, 30, 120, 108), polar(k.windDir - 10, 46, 120, 108), polar(k.windDir + 10, 46, 120, 108), BLUE);
  }
  int head, cross;
  windOnRunway(k, head, cross);
  g.rect(66, 164, 108, 50, BG);  // a southerly wind arrow passes behind the figures
  g.rect(88, 166, 64, 16, !strcmp(k.category, "VFR") ? GREEN : !strcmp(k.category, "MVFR") ? rgb(0x2a62b8) : rgb(0xa8352a));
  g.text(F(plex, 11), 120, 178, fmt("%s %s", k.category, k.station), WHITE);
  g.text(F(plex, 13), 120, 196, windText(k), WHITE);
  g.text(F(plex, 11), 120, 210, fmt("X %d  %s %d KT", cross, head < 0 ? "T" : "H", abs(head)), AMBER);
}
static void log(Ink &g, const Scene &s) {
  const Tally &y = s.tally;
  g.fill(BG);
  rim(g);
  g.text(F(plex, 11), 120, 40, "TRAFFIC BY HOUR", GREY);
  int hour;
  float most = busiest(y, hour);
  for (int i = 0; i < 24; i++) {
    const int h = most > 0 ? (int)(72 * y.hours[i] / most + 0.5f) : 0;
    g.rect(48 + i * 6, 132 - h, 5, h, i == s.time.hour ? AMBER : BLUE);
  }
  g.line(44, 133, 196, 133, 1, GREY);
  g.text(F(plex, 11), 66, 146, "06", GREY);
  g.text(F(plex, 11), 123, 146, "12", GREY);
  g.text(F(plex, 11), 156, 146, "18", GREY);
  g.text(F(plex, 11), 82, 170, "TODAY", GREY);
  g.text(F(plex, 22), 82, 192, fmt("%d", y.seen), WHITE);
  g.text(F(plex, 11), 158, 170, "CLOSEST", GREY);
  g.text(F(plex, 18), 158, 191, y.closest < 0 ? "--" : fmt("%.1f %s", inUnits(y.closest, s.units), unitName(s.units)), WHITE);
  g.text(F(plex, 11), 120, 212, most > 0 ? fmt("BUSIEST %02d:00", hour) : "NOTHING YET", GREY);
}
static void header(Ink &g, const Sky &k) {
  g.fill(BG);
  rim(g);
  g.rect(76, 24, 88, 20, !strcmp(k.category, "VFR") ? GREEN : !strcmp(k.category, "MVFR") ? rgb(0x2a62b8) : rgb(0xa8352a));
  g.text(F(plex, 13), 120, 39, fmt("%s %s", k.category, k.station), WHITE);
}
static void report(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  header(g, k);
  g.rect(30, 52, 180, 134, STRIP);
  g.text(F(plexb, 22), 120, 76, windText(k), WHITE);
  g.line(38, 86, 202, 86, 1, LINE);
  g.text(F(plex, 11), 76, 101, "VISIBILITY", GREY);
  g.text(F(plex, 13), 76, 116, visibilityText(k), WHITE);
  g.text(F(plex, 11), 164, 101, "ALTIMETER", GREY);
  g.text(F(plex, 13), 164, 116, altimeter(k.altimeterHpa), WHITE);
  g.text(F(plex, 11), 76, 135, "TEMP", GREY);
  g.text(F(plex, 13), 76, 150, temperature(k.tempC), WHITE);
  g.text(F(plex, 11), 164, 135, "DEW POINT", GREY);
  g.text(F(plex, 13), 164, 150, temperature(k.dewC), WHITE);
  g.line(38, 160, 202, 160, 1, LINE);
  g.text(F(plex, 13), 120, 177, cloudText(k), WHITE);
  g.text(F(plex, 12), 120, 201, weatherText(k), AMBER);
  g.text(F(plex, 11), 120, 217, reportAge(s), GREY);
}
static void raw(Ink &g, const Scene &s) {
  const Sky &k = s.sky;
  if (!k.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  header(g, k);
  drawReport(g, k, F(plex, 18), 22, F(plex, 13), 17, WHITE, 52, 192, 188);
  g.text(F(plex, 11), 120, 208, fmt("%s · %s", reportZulu(k), reportAge(s)), GREY);
}
static void plain(Ink &g, const Scene &s) {
  if (!s.sky.ready) { message(g, "WEATHER", "WAITING FOR A REPORT"); return; }
  g.fill(BG);
  rim(g);
  drawPlain(g, s, {F(plex, 11), F(plexb, 22), F(plex, 13), F(plexb, 34), F(plex, 13), GREY, WHITE, WHITE, AMBER});
}
}  // namespace tower
