#pragma once
// Turns a weather report into words for the two METAR screens.
#include "draw_common.h"

static const char *visibilityText(const Sky &k) { return k.visibility[0] ? fmt("%s SM", k.visibility) : "--"; }
// The lowest cloud that makes a ceiling, or else the lowest cloud.
static const char *cloudText(const Sky &k) {
  if (!k.layers) return "CLEAR";
  int at = 0;
  for (int i = k.layers - 1; i >= 0; i--)
    if (!strcmp(k.layer[i].cover, "BKN") || !strcmp(k.layer[i].cover, "OVC")) at = i;
  const char *c = k.layer[at].cover;
  const char *word = !strcmp(c, "FEW") ? "FEW" : !strcmp(c, "SCT") ? "SCATTERED" : !strcmp(c, "BKN") ? "BROKEN"
                     : !strcmp(c, "OVC") ? "OVERCAST" : !strcmp(c, "CLR") || !strcmp(c, "SKC") ? "CLEAR" : "HIDDEN";
  if (!strcmp(word, "CLEAR") || k.layer[at].base < 0) return word;
  return fmt("%s %s FT", word, thousands(k.layer[at].base));
}
// "-RA BR" becomes "LIGHT RAIN, MIST".
static const char *weatherText(const Sky &k) {
  static char out[48];
  out[0] = 0;
  struct W { const char *code, *word; };
  static const W WORDS[] = {{"TS", "STORM"}, {"DZ", "DRIZZLE"}, {"RA", "RAIN"}, {"SN", "SNOW"}, {"SG", "SNOW GRAINS"},
                            {"PL", "ICE PELLETS"}, {"GR", "HAIL"}, {"GS", "SMALL HAIL"}, {"BR", "MIST"}, {"FG", "FOG"},
                            {"HZ", "HAZE"}, {"FU", "SMOKE"}, {"DU", "DUST"}, {"SA", "SAND"}, {"VA", "ASH"},
                            {"SQ", "SQUALL"}, {"FC", "FUNNEL CLOUD"}, {"UP", "PRECIPITATION"}};
  const char *p = k.weather;
  for (int group = 0; group < 2 && *p; group++) {
    char part[32] = "";
    auto add = [&](const char *word) {
      const size_t n = strlen(part);
      snprintf(part + n, sizeof(part) - n, "%s%s", n ? " " : "", word);
    };
    if (*p == '-') { add("LIGHT"); p++; }
    else if (*p == '+') { add("HEAVY"); p++; }
    bool near = false;
    while (*p && *p != ' ') {
      if (!strncmp(p, "VC", 2)) near = true;
      else if (!strncmp(p, "SH", 2)) { if (!p[2] || p[2] == ' ') add("SHOWERS"); }
      else if (!strncmp(p, "FZ", 2)) add("FREEZING");
      else if (!strncmp(p, "BL", 2)) add("BLOWING");
      else
        for (const W &w : WORDS)
          if (!strncmp(p, w.code, 2)) add(w.word);
      p += p[1] ? 2 : 1;
    }
    if (near) add("NEARBY");
    while (*p == ' ') p++;
    if (!part[0]) continue;
    const size_t n = strlen(out);
    snprintf(out + n, sizeof(out) - n, "%s%s", n ? ", " : "", part);
  }
  // A long description keeps its first part; the METAR screen has the rest.
  if (strlen(out) > 22)
    if (char *comma = strchr(out, ',')) *comma = 0;
  return out;
}
static const char *reportAge(const Scene &s) {
  if (s.reportAge < 0) return "";
  if (s.reportAge < 90) return fmt("%d MIN AGO", s.reportAge);
  return fmt("%d HOURS AGO", s.reportAge / 60);
}
static const char *reportZulu(const Sky &k) {
  return fmt("%02u%02uZ", (unsigned)(k.observed % 86400 / 3600), (unsigned)(k.observed % 3600 / 60));
}

static constexpr int RAW_LINES = 9, RAW_CHARS = 40;
// Breaks the report between its groups to fit the width. Returns -1 if it does not all fit.
static int wrapReport(const char *text, const Font &font, int width, int most, char (*line)[RAW_CHARS]) {
  int n = 0;
  line[0][0] = 0;
  while (*text) {
    const char *end = strchr(text, ' ');
    const int len = end ? (int)(end - text) : (int)strlen(text);
    char tried[RAW_CHARS];
    snprintf(tried, sizeof(tried), "%s%s%.*s", line[n], line[n][0] ? " " : "", len, text);
    if (line[n][0] && (Ink::width(font, tried) > width || strlen(line[n]) + len + 2 > RAW_CHARS)) {
      if (n + 1 >= most) return -1;
      line[++n][0] = 0;
      continue;
    }
    strlcpy(line[n], tried, RAW_CHARS);
    text += len;
    while (*text == ' ') text++;
  }
  return n + 1;
}
// The report itself, centred between two heights, in the larger type when it fits.
static void drawReport(Ink &g, const Sky &k, const Font &big, int bigStep, const Font &small, int smallStep,
                       uint16_t colour, int top, int bottom, int width) {
  char line[RAW_LINES][RAW_CHARS];
  const Font *font = &big;
  int step = bigStep;
  int n = wrapReport(k.raw, big, width, (bottom - top) / bigStep, line);
  if (n < 0) {
    font = &small;
    step = smallStep;
    const int most = (bottom - top) / smallStep < RAW_LINES ? (bottom - top) / smallStep : RAW_LINES;
    n = wrapReport(k.raw, small, width, most, line);
    if (n < 0) n = most;  // a very long report loses its end
  }
  const int first = (top + bottom - n * step) / 2 + step - 4;
  for (int i = 0; i < n; i++) g.text(*font, 120, first + i * step, line[i], colour);
}

// ---- The same report in everyday words ----
// US units with miles and nautical miles, metric with kilometres.
static const char *plainSky(const Sky &k) {
  if (strstr(k.weather, "TS")) return "THUNDERSTORM";
  if (k.weather[0] && weatherText(k)[0]) return weatherText(k);
  int most = 0;
  for (int i = 0; i < k.layers; i++) {
    const char *c = k.layer[i].cover;
    const int much = !strcmp(c, "FEW") ? 1 : !strcmp(c, "SCT") ? 2 : !strcmp(c, "BKN") ? 3 : !strcmp(c, "OVC") ? 4
                     : !strcmp(c, "CLR") || !strcmp(c, "SKC") || !strcmp(c, "CAVOK") ? 0 : 5;
    if (much > most) most = much;
  }
  static const char *WORDS[] = {"CLEAR SKY", "MOSTLY CLEAR", "PARTLY CLOUDY", "MOSTLY CLOUDY", "CLOUDY", "SKY HIDDEN"};
  return WORDS[most];
}
static const char *plainTemperature(float c, int units) {
  if (isnan(c)) return "--";
  return units == 2 ? fmt("%.0f°C", c) : fmt("%.0f°F", c * 9 / 5 + 32);
}
static const char *plainWindFrom(const Sky &k) {
  if (!k.windKt) return "NO WIND";
  if (k.windDir < 0) return "SHIFTING WIND";
  return fmt("WIND FROM THE %s", compassWord(k.windDir));
}
static const char *plainWindSpeed(const Sky &k, int units) {
  if (!k.windKt) return "CALM AIR";
  const float to = units == 2 ? 1.852f : 1.15078f;
  const char *unit = units == 2 ? "KM/H" : "MPH";
  if (k.gustKt) return fmt("%.0f %s, GUSTS %.0f", k.windKt * to, unit, k.gustKt * to);
  return fmt("%.0f %s", k.windKt * to, unit);
}
static const char *plainView(const Sky &k, int units) {
  if (!k.visibility[0]) return "";
  const float miles = atof(k.visibility);
  const char *more = strchr(k.visibility, '+') ? "+" : "";
  if (units == 2) {
    const float km = miles * 1.609344f;
    return fmt(km < 3 ? "CAN SEE %.1f%s KM" : "CAN SEE %.0f%s KM", km, more);
  }
  return fmt("CAN SEE %g%s MILE%s", miles, more, miles > 1 ? "S" : "");
}
static const char *plainHumidity(const Sky &k) {
  if (isnan(k.tempC) || isnan(k.dewC)) return "";
  const float h = 100 * exp(17.625f * k.dewC / (243.04f + k.dewC)) / exp(17.625f * k.tempC / (243.04f + k.tempC));
  return fmt("HUMIDITY %.0f%%", h > 100 ? 100 : h);
}
// How well a pilot can see to fly: cloud height and visibility only, not wind.
static const char *plainFlying(const Sky &k) {
  return !strcmp(k.category, "VFR") ? "PILOTS: GOOD VIEW" : !strcmp(k.category, "MVFR") ? "PILOTS: FAIR VIEW"
         : !strcmp(k.category, "IFR") ? "PILOTS: POOR VIEW" : !strcmp(k.category, "LIFR") ? "PILOTS: VERY POOR" : "";
}

struct PlainStyle {
  const Font &title, &head, &headSmall, &large, &line;
  uint16_t titleColour, headColour, textColour, noteColour;
};
static void drawPlain(Ink &g, const Scene &s, const PlainStyle &p) {
  const Sky &k = s.sky;
  g.text(p.title, 120, 35, "IN PLAIN WORDS", p.titleColour);
  const char *head = plainSky(k);
  g.text(Ink::width(p.head, head) > 184 ? p.headSmall : p.head, 120, 63, head, p.headColour);
  g.text(p.large, 120, 100, plainTemperature(k.tempC, s.units), p.headColour);
  g.text(p.line, 120, 123, plainWindFrom(k), p.textColour);
  g.text(p.line, 120, 140, plainWindSpeed(k, s.units), p.textColour);
  g.text(p.line, 120, 160, plainView(k, s.units), p.textColour);
  g.text(p.line, 120, 177, plainHumidity(k), p.textColour);
  g.text(p.line, 120, 198, plainFlying(k), p.noteColour);
  g.text(p.title, 120, 215, reportAge(s), p.titleColour);
}
