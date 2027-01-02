/*
 * Ground School v1.0.0 - an aviation desk clock on two round screens.
 * MIT License. Pin layout follows GulfCoastMaker's SkyOrb.
 * Data: ADSB.lol / adsb.fi (aircraft), adsbdb.com (routes), aviationweather.gov
 * (weather), Open-Meteo (time zone, sunrise), OurAirports, OpenStreetMap.
 * For interest only. Never use it for flying or air traffic decisions.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <SPI.h>
#include <Adafruit_GC9A01A.h>
#include <ArduinoJson.h>
#include <time.h>
#include "screens.h"
#include "airports.h"
#include "web_ui.h"

static const char VERSION[] = "1.0.0";
static const char AGENT[] = "GroundSchool/1.0.0 (+https://github.com/Tikishark777/GroundSchool)";

struct Settings {
  String site = "Seattle, WA", ssid, password, follow, station;
  double lat = 47.6062, lon = -122.3321;
  int rightScreen = SCREEN_RADAR, leftScreen = SCREEN_ROTATE;
  int rightMask = ALL_SCREENS, leftMask = ALL_SCREENS & ~(1 << SCREEN_RADAR);
  int rotateSeconds = 20, theme = THEME_PHOSPHOR;
  int units = 0, range = 25, tags = 1, maxAlt = 0;
  bool altColours = false, sweep = true, ground = false, clock24 = false, swap = false;
  bool nightOn = false;
  int nightStart = 22 * 60, nightEnd = 7 * 60, nightAction = 0;  // red theme, half, quarter, off
};

static Adafruit_GC9A01A rightTft(5, 2, 4);     // CS, DC, RES
static Adafruit_GC9A01A leftTft(16, 17, 21);
static WebServer server(80);
static DNSServer dns;
static Preferences prefs;
static SemaphoreHandle_t guard;      // settings and time zone
static SemaphoreHandle_t dataGuard;  // everything downloaded

static Settings settings;            // changed only by the main loop, under guard
static String zoneName = "";
static int zoneOffset = 0;
static float homeElevationFt = 0;
static String apPassword, pagePassword;
static volatile bool fetchWanted = true, zoneChanged = false, redraw = true;
static bool apMode = false;
static uint32_t connectedAt = 0;

static Settings snapshot() {
  xSemaphoreTake(guard, portMAX_DELAY);
  Settings s = settings;
  xSemaphoreGive(guard);
  return s;
}
struct Locked {
  SemaphoreHandle_t h;
  explicit Locked(SemaphoreHandle_t m) : h(m) { xSemaphoreTake(h, portMAX_DELAY); }
  ~Locked() { xSemaphoreGive(h); }
};

// ==== Drawing ====
static Ink ink;
static int brightness = 100;
static int tiltLeft = 0, tiltRight = 0;
static constexpr int TILT_MAX = 10, TILT_STRIP = 24, TILT_WINDOW = 3 * TILT_STRIP;
static uint16_t *tiltBuffer = nullptr;  // only claimed if a screen is tilted
static bool tiltReady() {
  if (!tiltBuffer) tiltBuffer = (uint16_t *)malloc(TILT_WINDOW * Ink::SIZE * 2);
  return tiltBuffer != nullptr;
}
static inline void dimPixels(uint16_t *px, int count) {
  if (brightness >= 100) return;
  for (int i = 0; i < count; i++) {
    const uint16_t c = px[i];
    px[i] = (((c >> 11) * brightness / 100) << 11) | ((((c >> 5) & 63) * brightness / 100) << 5) | ((c & 31) * brightness / 100);
  }
}
static inline uint32_t spread(uint16_t c) { return (c | ((uint32_t)c << 16)) & 0x07E0F81F; }
static inline uint32_t mix(uint32_t a, uint32_t b, uint32_t f) { return ((a * (32 - f) + b * f) >> 5) & 0x07E0F81F; }
// Strip-by-strip drawing turned about the centre of the screen. The last three
// strips are kept so that each finished row can be sampled from them.
template <typename Draw>
static void presentTilted(Adafruit_GC9A01A &tft, Draw draw, int degrees) {
  const int SIZE = Ink::SIZE, ROWS = Ink::ROWS;
  const float angle = degrees * PI / 180.0f, co = cosf(angle), si = sinf(angle);
  const int32_t stepX = lroundf(co * 65536), stepY = lroundf(-si * 65536);
  uint16_t *out = ink.pixels();
  int row = 0;
  for (int top = 0; top < SIZE; top += TILT_STRIP) {
    ink.startBand(top, tiltBuffer + (top % TILT_WINDOW) * SIZE, TILT_STRIP);
    draw(ink);
    const int ready = top + TILT_STRIP - 1;
    for (; row < SIZE; row++) {
      const float dy = row - 119.5f;
      if (min((int)floorf(co * dy + fabsf(si) * 119.5f + 119.5f) + 1, SIZE - 1) > ready) break;
      int32_t x = lroundf((-co * 119.5f + si * dy + 119.5f) * 65536);
      int32_t y = lroundf((si * 119.5f + co * dy + 119.5f) * 65536);
      uint16_t *line = out + (row % ROWS) * SIZE;
      for (int col = 0; col < SIZE; col++, x += stepX, y += stepY) {
        const int ix = x >> 16, iy = y >> 16;
        auto at = [&](int px, int py) -> uint32_t {
          if (px < 0 || px >= SIZE || py < 0 || py >= SIZE) return 0;
          return spread(tiltBuffer[(py % TILT_WINDOW) * SIZE + px]);
        };
        const uint32_t fx = (x >> 11) & 31, fy = (y >> 11) & 31;
        const uint32_t v = mix(mix(at(ix, iy), at(ix + 1, iy), fx), mix(at(ix, iy + 1), at(ix + 1, iy + 1), fx), fy);
        line[col] = (uint16_t)(v | (v >> 16));
      }
      if (row % ROWS == ROWS - 1) {
        dimPixels(out, SIZE * ROWS);
        tft.drawRGBBitmap(0, row - ROWS + 1, out, SIZE, ROWS);
      }
    }
  }
}
template <typename Draw>
static void present(Adafruit_GC9A01A &tft, Draw draw) {
  const int tilt = &tft == &leftTft ? tiltLeft : tiltRight;
  if (tilt && tiltReady()) { presentTilted(tft, draw, tilt); return; }
  for (int top = 0; top < Ink::SIZE; top += Ink::ROWS) {
    ink.startBand(top);
    draw(ink);
    dimPixels(ink.pixels(), Ink::SIZE * Ink::ROWS);
    tft.drawRGBBitmap(0, top, ink.pixels(), Ink::SIZE, Ink::ROWS);
  }
}
static void drawSetup(Ink &g) {
  g.fill(phosphor::BG);
  phosphor::rim(g);
  g.text(F(mono, 22), 120, 56, "SETUP", phosphor::ON);
  g.text(F(mono, 13), 120, 84, "JOIN THIS WI-FI", phosphor::MID);
  g.text(F(mono, 18), 120, 106, "GroundSchool-Setup", phosphor::ON);
  g.text(F(mono, 13), 120, 134, "PASSWORD", phosphor::MID);
  g.text(F(mono, 22), 120, 158, apPassword.c_str(), phosphor::ALERT);
  g.text(F(mono, 13), 120, 186, "THEN OPEN", phosphor::MID);
  g.text(F(mono, 15), 120, 204, "192.168.4.1", phosphor::ON);
}

// ==== Time zones ====
// Daylight-saving rules for common zones; others use the current offset.
struct Rule { const char *zone, *posix; };
static const Rule RULES[] = {
    {"America/Los_Angeles", "PST8PDT,M3.2.0,M11.1.0"}, {"America/Vancouver", "PST8PDT,M3.2.0,M11.1.0"},
    {"America/Denver", "MST7MDT,M3.2.0,M11.1.0"}, {"America/Phoenix", "MST7"},
    {"America/Chicago", "CST6CDT,M3.2.0,M11.1.0"}, {"America/New_York", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Detroit", "EST5EDT,M3.2.0,M11.1.0"}, {"America/Toronto", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Halifax", "AST4ADT,M3.2.0,M11.1.0"}, {"America/St_Johns", "NST3:30NDT,M3.2.0,M11.1.0"},
    {"America/Anchorage", "AKST9AKDT,M3.2.0,M11.1.0"}, {"America/Juneau", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"Pacific/Honolulu", "HST10"}, {"America/Puerto_Rico", "AST4"}, {"Pacific/Guam", "ChST-10"},
    {"Europe/London", "GMT0BST,M3.5.0/1,M10.5.0"}, {"Europe/Dublin", "GMT0IST,M3.5.0/1,M10.5.0"},
    {"Europe/Lisbon", "WET0WEST,M3.5.0/1,M10.5.0"}, {"Europe/Paris", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Berlin", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Europe/Madrid", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Rome", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Europe/Amsterdam", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Stockholm", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Europe/Oslo", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Copenhagen", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Europe/Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4"}, {"Asia/Tokyo", "JST-9"},
    {"Asia/Kolkata", "IST-5:30"}, {"Australia/Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Australia/Melbourne", "AEST-10AEDT,M10.1.0,M4.1.0/3"}, {"Australia/Brisbane", "AEST-10"},
    {"Australia/Perth", "AWST-8"}, {"Pacific/Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"}};
static String shownZone;  // main loop's copy of zoneName
static void applyZone() {
  String name;
  int offset;
  {
    Locked lock(guard);
    name = zoneName;
    offset = zoneOffset;
  }
  shownZone = name;
  String rule;
  for (const Rule &r : RULES)
    if (name == r.zone) rule = r.posix;
  if (!rule.length()) {  // POSIX offsets count the other way round
    char b[24];
    const int a = abs(offset);
    snprintf(b, sizeof(b), "LCL%c%d:%02d", offset >= 0 ? '-' : '+', a / 3600, (a % 3600) / 60);
    rule = b;
  }
  setenv("TZ", rule.c_str(), 1);
  tzset();
}

// ==== Saved settings ====
static const char *INTS[] = {"right", "left", "rmask", "lmask", "period", "theme", "units", "range", "tags", "maxalt",
                             "nstart", "nend", "naction"};
static int *intSetting(Settings &s, int i) {
  int *all[] = {&s.rightScreen, &s.leftScreen, &s.rightMask, &s.leftMask, &s.rotateSeconds, &s.theme, &s.units, &s.range,
                &s.tags, &s.maxAlt, &s.nightStart, &s.nightEnd, &s.nightAction};
  return all[i];
}
static const char *BOOLS[] = {"altcol", "sweep", "ground", "clock24", "swap", "night"};
static bool *boolSetting(Settings &s, int i) {
  bool *all[] = {&s.altColours, &s.sweep, &s.ground, &s.clock24, &s.swap, &s.nightOn};
  return all[i];
}
static void savePrefs() {
  Settings s = snapshot();
  prefs.putString("site", s.site); prefs.putString("ssid", s.ssid); prefs.putString("password", s.password);
  prefs.putString("follow", s.follow); prefs.putString("station", s.station);
  prefs.putDouble("lat", s.lat); prefs.putDouble("lon", s.lon);
  for (int i = 0; i < 13; i++) prefs.putInt(INTS[i], *intSetting(s, i));
  for (int i = 0; i < 6; i++) prefs.putBool(BOOLS[i], *boolSetting(s, i));
  prefs.putInt("tiltl", tiltLeft); prefs.putInt("tiltr", tiltRight);
}
static int rangeChoice(int r) { return r == 5 || r == 10 || r == 50 || r == 100 ? r : 25; }
static void tidy(Settings &s) {
  s.rightScreen = constrain(s.rightScreen, 0, SCREEN_END - 1);
  s.leftScreen = constrain(s.leftScreen, 0, SCREEN_END - 1);
  s.rightMask &= ALL_SCREENS; s.leftMask &= ALL_SCREENS;
  s.rotateSeconds = constrain(s.rotateSeconds, 10, 60);
  s.theme = constrain(s.theme, 0, THEME_COUNT - 1);
  s.units = constrain(s.units, 0, 2); s.range = rangeChoice(s.range); s.tags = constrain(s.tags, 0, 3);
  s.maxAlt = constrain(s.maxAlt, 0, 60000);
  s.nightStart = constrain(s.nightStart, 0, 1439); s.nightEnd = constrain(s.nightEnd, 0, 1439);
  s.nightAction = constrain(s.nightAction, 0, 3);
}
static void loadPrefs() {
  prefs.begin("gschool", false);
  Settings &s = settings;
  s.site = prefs.getString("site", s.site); s.ssid = prefs.getString("ssid", ""); s.password = prefs.getString("password", "");
  s.follow = prefs.getString("follow", "");
  s.station = prefs.getString("station", "");
  s.lat = prefs.getDouble("lat", s.lat); s.lon = prefs.getDouble("lon", s.lon);
  for (int i = 0; i < 13; i++) *intSetting(s, i) = prefs.getInt(INTS[i], *intSetting(s, i));
  for (int i = 0; i < 6; i++) *boolSetting(s, i) = prefs.getBool(BOOLS[i], *boolSetting(s, i));
  tidy(s);
  tiltLeft = constrain(prefs.getInt("tiltl", 0), -TILT_MAX, TILT_MAX);
  tiltRight = constrain(prefs.getInt("tiltr", 0), -TILT_MAX, TILT_MAX);
  zoneName = prefs.getString("zone", ""); zoneOffset = prefs.getInt("zoneoff", 0);
  homeElevationFt = prefs.getFloat("elev", 0);
  apPassword = prefs.getString("appass", ""); pagePassword = prefs.getString("webpass", "");
}
static float rangeMiles(const Settings &s) { return s.range / inUnits(1, s.units); }

// ==== Downloaded data (guarded by dataGuard) ====
struct Tracked {
  Plane p;
  float age = 0;  // seconds old when it arrived
  float hlat[TRAIL], hlon[TRAIL];
  uint8_t history = 0;
};
static Tracked live[MAX_PLANES];
static int liveCount = 0;
static uint32_t liveAt = 0;
static char feedNote[24] = "WAITING";
static Route routes[8];
static int routeNext = 0;
static char wantedRoute[10] = "";
static Sky skyNow;
static char sunriseNow[6] = "", sunsetNow[6] = "";

// ==== Spotter's log (network task only, read under dataGuard) ====
static Tally tally;
static uint32_t seenToday[600];
static int seenCount = 0, tallyDay = -1;
struct TypeCount { char code[5]; uint16_t n; };
static TypeCount typesToday[40];
static String knownTypes = ",";
static bool typesChanged = false;
static void noteSightings() {
  const time_t now = time(nullptr);
  if (now < 1700000000) return;
  struct tm t;
  localtime_r(&now, &t);
  if (t.tm_yday != tallyDay) {
    tallyDay = t.tm_yday;
    tally = Tally();
    seenCount = 0;
    memset(typesToday, 0, sizeof(typesToday));
  }
  for (int i = 0; i < liveCount; i++) {
    const Plane &p = live[i].p;
    if (p.ground) continue;
    if (tally.closest < 0 || p.miles < tally.closest) tally.closest = p.miles;
    if (p.alt > tally.highest && p.alt < 70000) tally.highest = p.alt;
    const uint32_t id = strtoul(p.hex[0] == '~' ? p.hex + 1 : p.hex, nullptr, 16);
    bool seen = false;
    for (int k = 0; k < seenCount && !seen; k++) seen = seenToday[k] == id;
    if (seen || seenCount >= 600) continue;
    seenToday[seenCount++] = id;
    tally.seen++;
    tally.hours[t.tm_hour]++;
    if (!p.type[0]) continue;
    for (TypeCount &c : typesToday) {
      if (!c.n) strlcpy(c.code, p.type, sizeof(c.code));
      if (!strcmp(c.code, p.type)) { c.n++; break; }
    }
    const String key = String(",") + p.type + ",";
    if (knownTypes.indexOf(key) < 0 && knownTypes.length() < 1200) {
      knownTypes += String(p.type) + ",";
      typesChanged = true;
      tally.newTypes++;
    }
  }
  int best = 0;
  for (const TypeCount &c : typesToday)
    if (c.n > best) { best = c.n; strlcpy(tally.topType, c.code, sizeof(tally.topType)); }
}

// ==== Downloads (network task only) ====
// While someone is using the settings page, the downloads wait.
static volatile uint32_t pageUsedAt = 0;
static void pageUsed() { pageUsedAt = millis() | 1; }
static bool pageBusy() { return pageUsedAt && millis() - pageUsedAt < 20000UL; }
// Reads a download while letting the rest of the chip run, and gives up if the
// connection closes, goes silent, takes too long or the settings page needs it.
struct Patient {
  WiFiClientSecure &c;
  uint32_t began = millis(), taken = 0;
  int held = -1;
  explicit Patient(WiFiClientSecure &client) : c(client) {}
  bool chunked = false;  // some servers send the list in numbered pieces
  long left = 0;
  int next() {
    if (!chunked) return raw();
    while (left == 0) {
      int x = raw(), digits = 0;
      while (x == '\r' || x == '\n') x = raw();
      for (; x >= 0 && isxdigit(x); x = raw(), digits++) left = left * 16 + (isdigit(x) ? x - '0' : (x | 32) - 'a' + 10);
      while (x >= 0 && x != '\n') x = raw();
      if (x < 0 || !digits || !left) return -1;
    }
    left--;
    return raw();
  }
  int raw() {
    for (const uint32_t since = millis();;) {
      if (pageBusy() || millis() - began > 30000UL) return -1;
      if (c.available() > 0) {
        if (!(++taken & 511)) delay(1);
        return c.read();
      }
      if (!c.connected() || millis() - since > 8000UL) return -1;
      delay(2);
    }
  }
  int peek() { if (held < 0) held = next(); return held; }
  int read() { const int x = peek(); held = -1; return x; }
  size_t readBytes(char *out, size_t n) {
    size_t k = 0;
    while (k < n) {
      const int x = read();
      if (x < 0) break;
      out[k++] = x;
    }
    return k;
  }
};
// Opens a secure connection. These are public, read-only lists, so the server's
// certificate is not checked.
static int openUrl(WiFiClientSecure &client, HTTPClient &http, const String &url) {
  client.setInsecure();
  client.setTimeout(10);
  http.setTimeout(10000);
  http.useHTTP10(true);  // lets the data be read straight from the connection
  if (!http.begin(client, url)) return -99;
  http.setUserAgent(AGENT);
  http.addHeader("Accept-Encoding", "identity");
  static const char *WANTED[] = {"Transfer-Encoding"};
  http.collectHeaders(WANTED, 1);
  return http.GET();
}
static bool getJson(const String &url, JsonDocument &doc, JsonDocument *filter = nullptr, int *status = nullptr) {
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClientSecure client;
  HTTPClient http;
  const int code = openUrl(client, http, url);
  if (status) *status = code;
  bool ok = false;
  if (code == 200) {
    Patient in(client);
    in.chunked = http.header("Transfer-Encoding").indexOf("chunked") >= 0;
    ok = !(filter ? deserializeJson(doc, in, DeserializationOption::Filter(*filter)) : deserializeJson(doc, in));
  }
  http.end();
  Serial.printf("[HTTP] %d %s\n", code, ok ? "ok" : url.c_str());
  return ok;
}

static void copyText(char *to, size_t size, const char *from) {
  strlcpy(to, from ? from : "", size);
  for (int i = (int)strlen(to) - 1; i >= 0 && to[i] == ' '; i--) to[i] = 0;
}
static Tracked staging[MAX_PLANES];
static int stagingCount = 0;
static void keepNearest(const Tracked &t) {
  int at = stagingCount;
  while (at > 0 && staging[at - 1].p.miles > t.p.miles) at--;
  if (at >= MAX_PLANES) return;
  if (stagingCount < MAX_PLANES) stagingCount++;
  for (int i = stagingCount - 1; i > at; i--) staging[i] = staging[i - 1];
  staging[at] = t;
}
// Reads the aircraft one at a time, so that a busy sky does not fill the memory.
static bool readAircraft(const String &url, const Settings &s, float reach) {
  WiFiClientSecure client;
  HTTPClient http;
  const int code = openUrl(client, http, url);
  bool complete = false;
  stagingCount = 0;
  if (code == 200) {
    Patient in(client);
    in.chunked = http.header("Transfer-Encoding").indexOf("chunked") >= 0;
    // Find the start of the list, named "ac" or "aircraft".
    char recent[13] = "";
    bool found = false;
    for (int x; !found && (x = in.read()) >= 0;) {
      if (isspace(x)) continue;
      memmove(recent, recent + 1, 11);
      recent[11] = x;
      found = !memcmp(recent + 6, "\"ac\":[", 6) || !memcmp(recent, "\"aircraft\":[", 12);
    }
    JsonDocument filter, doc;
    for (const char *k : {"hex", "flight", "r", "t", "lat", "lon", "alt_baro", "gs", "track", "baro_rate", "squawk", "category", "dbFlags", "seen_pos"})
      filter[k] = true;
    while (found) {
      while (in.peek() >= 0 && isspace(in.peek())) in.read();
      if (in.peek() == ']') { complete = true; break; }
      if (deserializeJson(doc, in, DeserializationOption::Filter(filter))) break;
      Tracked t;
      Plane &p = t.p;
      t.age = doc["seen_pos"] | 0.0f;
      p.lat = doc["lat"] | 999.0f;
      p.lon = doc["lon"] | 999.0f;
      if (fabsf(p.lat) <= 90 && fabsf(p.lon) <= 180 && t.age < 60) {
        p.miles = milesBetween(s.lat, s.lon, p.lat, p.lon);
        copyText(p.hex, sizeof(p.hex), doc["hex"] | "");
        copyText(p.call, sizeof(p.call), doc["flight"] | "");
        copyText(p.reg, sizeof(p.reg), doc["r"] | "");
        copyText(p.type, sizeof(p.type), doc["t"] | "");
        copyText(p.squawk, sizeof(p.squawk), doc["squawk"] | "");
        p.ground = doc["alt_baro"].is<const char *>();
        p.alt = p.ground ? 0 : doc["alt_baro"] | 0.0f;
        p.speed = doc["gs"] | 0.0f;
        p.track = doc["track"] | 0.0f;
        p.climb = doc["baro_rate"] | 0.0f;
        p.heli = !strcmp(doc["category"] | "", "A7");
        p.military = (doc["dbFlags"] | 0) & 1;
        if (p.miles <= reach) keepNearest(t);
      }
      while (in.peek() >= 0 && isspace(in.peek())) in.read();
      const int sep = in.read();
      if (sep == ']') { complete = true; break; }
      if (sep != ',') break;
    }
  }
  http.end();
  Serial.printf("[Aircraft] %d %s, %d kept\n", code, complete ? "ok" : "failed", stagingCount);
  if (!complete) {
    Locked lock(dataGuard);
    if (code < 0) snprintf(feedNote, sizeof(feedNote), "NO CONNECTION");
    else if (code != 200) snprintf(feedNote, sizeof(feedNote), "FEED ERROR %d", code);
    else snprintf(feedNote, sizeof(feedNote), "FEED CUT OFF");
  }
  return complete;
}
static bool fetchAircraft() {
  const Settings s = snapshot();
  // Always look at least 10 miles out, for Look Up and the log.
  const float reach = max(rangeMiles(s), 10.0f);
  const int nm = constrain((int)ceilf(reach * 0.869f), 5, 100);
  const String lat(s.lat, 4), lon(s.lon, 4);
  if (!readAircraft("https://api.adsb.lol/v2/point/" + lat + "/" + lon + "/" + nm, s, reach)) {
    if (pageBusy() ||
        !readAircraft("https://opendata.adsb.fi/api/v3/lat/" + lat + "/lon/" + lon + "/dist/" + nm, s, reach))
      return false;
  }
  const Settings after = snapshot();
  if (s.lat != after.lat || s.lon != after.lon || s.range != after.range || s.units != after.units) return false;
  Locked lock(dataGuard);
  for (int i = 0; i < stagingCount; i++) {
    Tracked &t = staging[i];
    for (int k = 0; k < liveCount; k++) {
      if (strcmp(live[k].p.hex, t.p.hex)) continue;
      const Tracked &old = live[k];
      t.hlat[0] = old.p.lat; t.hlon[0] = old.p.lon;
      t.history = old.history < TRAIL ? old.history + 1 : TRAIL;
      for (int h = 1; h < t.history; h++) { t.hlat[h] = old.hlat[h - 1]; t.hlon[h] = old.hlon[h - 1]; }
      break;
    }
  }
  for (int i = 0; i < stagingCount; i++) live[i] = staging[i];
  liveCount = stagingCount;
  liveAt = millis();
  noteSightings();
  redraw = true;
  return true;
}

// Looks up where the chosen flight is going. Each callsign is asked about once.
static void fetchRoute() {
  char call[10];
  {
    Locked lock(dataGuard);
    strlcpy(call, wantedRoute, sizeof(call));
    for (const Route &r : routes)
      if (!strcmp(r.call, call)) return;
  }
  // Airline flights are three letters then a number; private registrations have no route.
  if (strlen(call) < 4 || !isalpha(call[0]) || !isalpha(call[1]) || !isalpha(call[2]) || !isdigit(call[3])) return;
  JsonDocument doc;
  int status = 0;
  const bool ok = getJson(String("https://api.adsbdb.com/v0/callsign/") + call, doc, nullptr, &status);
  if (!ok && status != 404) return;  // try again later
  Route r;
  strlcpy(r.call, call, sizeof(r.call));
  JsonVariant f = doc["response"]["flightroute"];
  if (ok && !f.isNull()) {
    copyText(r.from, sizeof(r.from), f["origin"]["iata_code"] | "");
    copyText(r.to, sizeof(r.to), f["destination"]["iata_code"] | "");
    copyText(r.fromCity, sizeof(r.fromCity), f["origin"]["municipality"] | "");
    copyText(r.toCity, sizeof(r.toCity), f["destination"]["municipality"] | "");
    for (char *p = r.fromCity; *p; p++) *p = toupper(*p);
    for (char *p = r.toCity; *p; p++) *p = toupper(*p);
    if (!r.from[0] || !r.to[0]) r.from[0] = r.to[0] = 0;
  }
  Locked lock(dataGuard);
  routes[routeNext] = r;
  routeNext = (routeNext + 1) % 8;
  redraw = true;
}

static bool fetchWeather() {
  const Settings s = snapshot();
  // The ten nearest airports with a proper four-letter code.
  struct Near { int index; float miles; } best[10];
  int n = 0;
  for (int i = 0; i < AIRPORT_COUNT; i++) {
    const Airport &a = AIRPORTS[i];
    if (!isalpha(a.code[1]) || !isalpha(a.code[2]) || !isalpha(a.code[3])) continue;
    const float lat = a.latE5 * 1e-5f;
    if (fabsf(lat - (float)s.lat) > 2.5f) continue;
    const float miles = milesBetween(s.lat, s.lon, lat, a.lonE5 * 1e-5f);
    int at = n;
    while (at > 0 && best[at - 1].miles > miles) at--;
    if (at >= 10 || miles > 150) continue;
    if (n < 10) n++;
    for (int k = n - 1; k > at; k--) best[k] = best[k - 1];
    best[at] = {i, miles};
  }
  // A chosen station goes first; the nearest ones stand in if it has no report.
  struct Wanted { char code[5]; int index; } want[11];
  int wanted = 0;
  if (s.station.length()) {
    strlcpy(want[0].code, s.station.c_str(), sizeof(want[0].code));
    want[0].index = -1;
    for (int i = 0; i < AIRPORT_COUNT && want[0].index < 0; i++)
      if (s.station == AIRPORTS[i].code) want[0].index = i;
    wanted = 1;
  }
  for (int i = 0; i < n; i++) {
    if (s.station == AIRPORTS[best[i].index].code) continue;
    strlcpy(want[wanted].code, AIRPORTS[best[i].index].code, sizeof(want[0].code));
    want[wanted++].index = best[i].index;
  }
  if (!wanted) return true;
  String ids;
  for (int i = 0; i < wanted; i++) ids += String(i ? "," : "") + want[i].code;
  JsonDocument filter, doc;
  for (const char *k : {"icaoId", "obsTime", "temp", "dewp", "wdir", "wspd", "wgst", "visib", "altim", "fltCat", "cover",
                        "clouds", "rawOb", "wxString"})
    filter[0][k] = true;
  if (!getJson("https://aviationweather.gov/api/data/metar?format=json&ids=" + ids, doc, &filter)) return false;
  const time_t now = time(nullptr);
  Sky sky;
  for (int i = 0; i < wanted && !sky.ready; i++) {
    const Airport *a = want[i].index < 0 ? nullptr : &AIRPORTS[want[i].index];
    for (JsonObject o : doc.as<JsonArray>()) {
      if (strcmp(o["icaoId"] | "", want[i].code) || now - (time_t)(o["obsTime"] | 0L) > 3 * 3600) continue;
      sky.ready = true;
      sky.observed = o["obsTime"] | 0L;
      strlcpy(sky.station, want[i].code, sizeof(sky.station));
      if (a) strlcpy(sky.runway, a->runway, sizeof(sky.runway));
      sky.runwayHeading = a && a->heading < 360 ? a->heading : -1;
      const char *raw = o["rawOb"] | "";
      if (!strncmp(raw, "METAR ", 6) || !strncmp(raw, "SPECI ", 6)) raw += 6;
      strlcpy(sky.raw, raw, sizeof(sky.raw));
      if (char *remarks = strstr(sky.raw, " RMK")) *remarks = 0;
      strlcpy(sky.weather, o["wxString"] | "", sizeof(sky.weather));
      if (o["visib"].is<const char *>()) strlcpy(sky.visibility, o["visib"].as<const char *>(), sizeof(sky.visibility));
      else if (!o["visib"].isNull()) snprintf(sky.visibility, sizeof(sky.visibility), "%g", o["visib"].as<float>());
      sky.windDir = o["wdir"].is<int>() ? o["wdir"].as<int>() : -1;
      sky.windKt = o["wspd"] | 0;
      sky.gustKt = o["wgst"] | 0;
      sky.tempC = o["temp"].isNull() ? NAN : o["temp"].as<float>();
      sky.dewC = o["dewp"].isNull() ? NAN : o["dewp"].as<float>();
      sky.altimeterHpa = o["altim"].isNull() ? NAN : o["altim"].as<float>();
      for (JsonObject layer : o["clouds"].as<JsonArray>()) {
        const char *cover = layer["cover"] | "";
        if (sky.layers < 3) {
          strlcpy(sky.layer[sky.layers].cover, cover, sizeof(sky.layer[0].cover));
          sky.layer[sky.layers++].base = layer["base"] | -1;
        }
        if ((!strcmp(cover, "BKN") || !strcmp(cover, "OVC")) && sky.ceilingFt < 0) sky.ceilingFt = layer["base"] | -1;
      }
      const char *cat = o["fltCat"] | "";
      if (cat[0]) strlcpy(sky.category, cat, sizeof(sky.category));
      else {
        const float vis = o["visib"].is<const char *>() ? atof(o["visib"].as<const char *>()) : o["visib"] | 10.0f;
        const int ceiling = sky.ceilingFt < 0 ? 99999 : sky.ceilingFt;
        strlcpy(sky.category, ceiling < 500 || vis < 1 ? "LIFR" : ceiling < 1000 || vis < 3 ? "IFR"
                              : ceiling <= 3000 || vis <= 5 ? "MVFR" : "VFR", sizeof(sky.category));
      }
      break;
    }
  }
  const Settings after = snapshot();
  if (s.lat == after.lat && s.lon == after.lon) {
    Locked lock(dataGuard);
    skyNow = sky;
    redraw = true;
  }
  return true;
}
// Time zone, field elevation and today's sunrise and sunset.
static bool fetchZone() {
  const Settings s = snapshot();
  JsonDocument doc;
  if (!getJson("https://api.open-meteo.com/v1/forecast?latitude=" + String(s.lat, 4) + "&longitude=" + String(s.lon, 4) +
                   "&daily=sunrise,sunset&forecast_days=1&timezone=auto", doc))
    return false;
  const String zone = doc["timezone"] | "";
  if (!zone.length()) return false;
  const int offset = doc["utc_offset_seconds"] | 0;
  const float elevation = (doc["elevation"] | 0.0f) * 3.28084f;
  const Settings after = snapshot();
  if (s.lat != after.lat || s.lon != after.lon) return false;
  {
    Locked lock(dataGuard);
    const char *up = doc["daily"]["sunrise"][0] | "", *down = doc["daily"]["sunset"][0] | "";
    if (strlen(up) >= 16) strlcpy(sunriseNow, up + 11, sizeof(sunriseNow));
    if (strlen(down) >= 16) strlcpy(sunsetNow, down + 11, sizeof(sunsetNow));
  }
  Locked lock(guard);
  homeElevationFt = elevation;
  if (zone != zoneName || offset != zoneOffset) {
    zoneName = zone;
    zoneOffset = offset;
    zoneChanged = true;
  }
  return true;
}
// Runs beside the main loop, so the screens and settings page never wait.
static void networkTask(void *) {
  uint32_t planesNext = 0, weatherNext = 0, zoneNext = 0, routeAt = 0;
  for (;;) {
    if (fetchWanted) {
      fetchWanted = false;
      planesNext = weatherNext = zoneNext = millis();
    }
    if (time(nullptr) > 1700000000 && WiFi.status() == WL_CONNECTED && !pageBusy()) {
      if ((int32_t)(millis() - zoneNext) >= 0) zoneNext = millis() + (fetchZone() ? 30UL : 2UL) * 60000UL;
      if ((int32_t)(millis() - planesNext) >= 0) planesNext = millis() + (fetchAircraft() ? 10000UL : 30000UL);
      if ((int32_t)(millis() - weatherNext) >= 0) weatherNext = millis() + (fetchWeather() ? 10UL : 2UL) * 60000UL;
      if (millis() - routeAt > 3000UL) { routeAt = millis(); fetchRoute(); }
    }
    vTaskDelay(pdMS_TO_TICKS(250));
  }
}

// ==== Wi-Fi ====
static void startAP() {
  if (apMode) return;
  WiFi.mode(WIFI_AP_STA);
  if (apPassword.length() < 8) {  // made once, unique to this clock
    static const char LETTERS[] = "abcdefghjkmnpqrstuvwxyz23456789";
    apPassword = "";
    for (int i = 0; i < 8; i++) apPassword += LETTERS[esp_random() % (sizeof(LETTERS) - 1)];
    prefs.putString("appass", apPassword);
  }
  if (WiFi.softAP("GroundSchool-Setup", apPassword.c_str())) {
    apMode = true;
    dns.start(53, "*", WiFi.softAPIP());
    Serial.printf("[Setup] GroundSchool-Setup / %s / http://192.168.4.1/\n", apPassword.c_str());
  }
}
static void stopAP() {
  if (!apMode) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apMode = false;
}
static void connectHome() {
  const Settings s = snapshot();
  if (s.ssid.length()) WiFi.begin(s.ssid.c_str(), s.password.c_str());
}
static void keepNetwork() {
  static uint32_t lastCheck = 0, lostSince = 0, retried = 0;
  static bool online = false;
  const uint32_t now = millis();
  if (now - lastCheck < 1000) return;
  lastCheck = now;
  if (WiFi.status() == WL_CONNECTED) {
    lostSince = 0;
    if (!online) {
      online = true;
      connectedAt = now;
      fetchWanted = redraw = true;
      MDNS.end();
      if (MDNS.begin("groundschool")) MDNS.addService("http", "tcp", 80);
      Serial.printf("[WiFi] http://%s/\n", WiFi.localIP().toString().c_str());
    }
    if (apMode && now - connectedAt > 10UL * 60000UL) stopAP();
  } else {
    online = false;
    if (!lostSince) lostSince = now;
    // A router may take minutes to come back after a power cut: keep trying.
    if (now - retried > 30000UL) { retried = now; connectHome(); }
    if (!apMode && (!settings.ssid.length() || now - lostSince > 60000UL)) startAP();
  }
}

// ==== Settings page ====
static void reply(JsonDocument &d, int code = 200) {
  String out;
  serializeJson(d, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", out);
}
static void fail(const String &message, int code = 400) { JsonDocument d; d["error"] = message; reply(d, code); }
static void done(const String &message) { JsonDocument d; d["message"] = message; reply(d); }
static bool signedIn() {
  if (!pagePassword.length() || server.authenticate("pilot", pagePassword.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "Ground School", "Password needed");
  return false;
}
// Changes must come from our own page. Other websites cannot add this header.
static bool ownPage() {
  if (!signedIn()) return false;
  if (server.header("X-School") == "1") return true;
  fail("Reload the settings page and try again", 403);
  return false;
}
static String clockText(int m) { char b[16]; snprintf(b, sizeof(b), "%02d:%02d", m / 60, m % 60); return b; }
static void sendState() {
  Settings s = snapshot();
  JsonDocument d;
  const bool online = WiFi.status() == WL_CONNECTED;
  d["version"] = VERSION; d["connected"] = online; d["ip"] = online ? WiFi.localIP().toString() : String("192.168.4.1");
  d["network"] = online ? WiFi.SSID() : String(""); d["locked"] = pagePassword.length() > 0;
  d["siteName"] = s.site; d["lat"] = s.lat; d["lon"] = s.lon; d["follow"] = s.follow; d["station"] = s.station;
  d["rightScreen"] = s.rightScreen; d["leftScreen"] = s.leftScreen; d["rightMask"] = s.rightMask; d["leftMask"] = s.leftMask;
  d["rotateSeconds"] = s.rotateSeconds; d["theme"] = s.theme; d["units"] = s.units; d["range"] = s.range;
  d["tags"] = s.tags; d["maxAlt"] = s.maxAlt;
  d["altColours"] = s.altColours; d["sweep"] = s.sweep; d["ground"] = s.ground; d["clock24"] = s.clock24; d["swap"] = s.swap;
  d["nightOn"] = s.nightOn; d["nightStart"] = clockText(s.nightStart); d["nightEnd"] = clockText(s.nightEnd);
  d["nightAction"] = s.nightAction; d["tiltLeft"] = tiltLeft; d["tiltRight"] = tiltRight;
  {
    Locked lock(dataGuard);
    const bool fresh = liveAt && millis() - liveAt < 60000UL;
    d["feed"] = fresh ? String("Live") : String(feedNote);
    d["nearby"] = fresh ? liveCount : 0;
    d["today"] = tally.seen;
    if (fresh && liveCount) {
      d["closest"] = String(live[0].p.name());
      d["closestMiles"] = serialized(String(live[0].p.miles, 1));
    }
    if (skyNow.ready) d["weather"] = String(skyNow.station) + " " + skyNow.category;
  }
  reply(d);
}
static bool flag(const char *name, bool old) { return server.hasArg(name) ? server.arg(name) == "1" : old; }
static int pick(const char *name, int old) { return server.hasArg(name) ? (int)server.arg(name).toInt() : old; }
static int minutesArg(const char *name, int old) {
  int h, m;
  return server.hasArg(name) && sscanf(server.arg(name).c_str(), "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60
             ? h * 60 + m : old;
}
static void saveSettings() {
  Settings s = snapshot();
  const Settings before = s;
  if (server.hasArg("lat") || server.hasArg("lon")) {
    const double lat = server.arg("lat").toDouble(), lon = server.arg("lon").toDouble();
    if (!server.arg("lat").length() || !server.arg("lon").length() || !isfinite(lat) || !isfinite(lon) ||
        fabs(lat) > 90 || fabs(lon) > 180) { fail("Check the latitude and longitude"); return; }
    s.lat = lat; s.lon = lon;
  }
  if (server.hasArg("siteName")) {
    String name = server.arg("siteName");
    name.trim();
    if (!name.length()) { fail("Give the location a name"); return; }
    s.site = name.substring(0, 64);
  }
  if (server.hasArg("follow")) {
    String f = server.arg("follow");
    f.trim();
    f.toUpperCase();
    s.follow = f.substring(0, 9);
  }
  if (server.hasArg("station")) {
    String code = server.arg("station");
    code.trim();
    code.toUpperCase();
    bool fine = !code.length() || (code.length() >= 3 && code.length() <= 4);
    for (unsigned i = 0; i < code.length(); i++) fine = fine && isalnum(code[i]);
    if (!fine) { fail("Use an airport code such as KSEA, or leave it empty"); return; }
    s.station = code;
  }
  s.rightScreen = pick("rightScreen", s.rightScreen); s.leftScreen = pick("leftScreen", s.leftScreen);
  s.rightMask = pick("rightMask", s.rightMask); s.leftMask = pick("leftMask", s.leftMask);
  s.rotateSeconds = pick("rotateSeconds", s.rotateSeconds); s.theme = pick("theme", s.theme);
  s.units = pick("units", s.units); s.range = pick("range", s.range); s.tags = pick("tags", s.tags);
  s.maxAlt = pick("maxAlt", s.maxAlt); s.nightAction = pick("nightAction", s.nightAction);
  s.altColours = flag("altColours", s.altColours); s.sweep = flag("sweep", s.sweep); s.ground = flag("ground", s.ground);
  s.clock24 = flag("clock24", s.clock24); s.swap = flag("swap", s.swap); s.nightOn = flag("nightOn", s.nightOn);
  s.nightStart = minutesArg("nightStart", s.nightStart); s.nightEnd = minutesArg("nightEnd", s.nightEnd);
  tidy(s);
  if ((s.rightScreen == SCREEN_ROTATE && !s.rightMask) || (s.leftScreen == SCREEN_ROTATE && !s.leftMask)) {
    fail("Tick at least one screen to rotate");
    return;
  }
  tiltLeft = constrain(pick("tiltLeft", tiltLeft), -TILT_MAX, TILT_MAX);
  tiltRight = constrain(pick("tiltRight", tiltRight), -TILT_MAX, TILT_MAX);
  const bool moved = s.lat != before.lat || s.lon != before.lon;
  const bool reach = moved || s.range != before.range || s.units != before.units;
  {
    Locked lock(guard);
    settings = s;
    if (moved) { zoneName = ""; zoneOffset = 0; homeElevationFt = 0; zoneChanged = true; }
  }
  {
    Locked lock(dataGuard);
    if (reach) { liveCount = 0; liveAt = 0; strlcpy(feedNote, "WAITING", sizeof(feedNote)); }
    if (moved || s.station != before.station) skyNow = Sky();
    if (moved) sunriseNow[0] = sunsetNow[0] = 0;
  }
  savePrefs();
  if (reach || s.station != before.station) fetchWanted = true;
  redraw = true;
  done("Saved. No restart needed.");
}
static void searchPlaces() {
  static uint32_t last = 0;
  String q = server.arg("q");
  q.trim();
  if (q.length() < 3 || q.length() > 100) { fail("Type at least three letters"); return; }
  if (WiFi.status() != WL_CONNECTED) { fail("Connect to Wi-Fi first", 503); return; }
  if (last && millis() - last < 1500) { fail("One moment, then search again", 429); return; }
  last = millis();
  // The phone normally does this itself. The clock only helps if it cannot.
  fail("Place search is not available just now. Type the latitude and longitude instead.", 502);
}
static void scanNetworks() {
  if (WiFi.status() != WL_CONNECTED) WiFi.disconnect(false, false);
  const int n = WiFi.scanNetworks(false, false);
  if (n < 0) { fail("Scan failed. Try again or type the name.", 503); return; }
  JsonDocument d;
  JsonArray list = d["networks"].to<JsonArray>();
  for (int i = 0; i < n && list.size() < 30; i++) {
    const String name = WiFi.SSID(i);
    bool seen = !name.length();
    for (JsonObject o : list) seen = seen || o["ssid"].as<String>() == name;
    if (seen) continue;
    JsonObject o = list.add<JsonObject>();
    o["ssid"] = name; o["rssi"] = WiFi.RSSI(i);
  }
  WiFi.scanDelete();
  reply(d);
}
static void saveWifi() {
  String ssid = server.arg("ssid"), pw = server.arg("password");
  if (!ssid.length() || ssid.length() > 32 || pw.length() > 63 || (pw.length() && pw.length() < 8)) {
    fail("Enter the network name and its password (8 characters or more)");
    return;
  }
  {
    Locked lock(guard);
    settings.ssid = ssid;
    settings.password = pw;
  }
  savePrefs();
  done("Saved. Connecting now. The address for this page will appear on the clock.");
  delay(300);
  WiFi.disconnect(false, false);
  connectHome();
}
static void savePassword() {
  const String next = server.arg("password");
  if (next.length() && (next.length() < 6 || next.length() > 32)) { fail("Use 6 to 32 characters"); return; }
  for (unsigned i = 0; i < next.length(); i++)
    if (next[i] < 33 || next[i] > 126) { fail("Use letters, numbers and symbols, without spaces"); return; }
  pagePassword = next;
  prefs.putString("webpass", pagePassword);
  done(next.length() ? "Password saved. Sign in with the name pilot." : "Password removed.");
}
// Updating over Wi-Fi is only allowed once a page password has been set.
static bool updateAllowed() {
  return pagePassword.length() && server.authenticate("pilot", pagePassword.c_str()) && server.header("X-School") == "1";
}
static bool updateGood = false;
static void receiveUpdate() {
  HTTPUpload &u = server.upload();
  pageUsed();
  if (u.status == UPLOAD_FILE_START) updateGood = updateAllowed() && Update.begin(UPDATE_SIZE_UNKNOWN);
  else if (u.status == UPLOAD_FILE_WRITE) { if (updateGood && Update.write(u.buf, u.currentSize) != u.currentSize) updateGood = false; }
  else if (u.status == UPLOAD_FILE_END) { if (updateGood) updateGood = Update.end(true); }
  else { Update.abort(); updateGood = false; }
}
static void finishUpdate() {
  if (!ownPage()) return;
  if (!pagePassword.length()) { fail("Set a page password first", 403); return; }
  if (!updateGood) { Update.abort(); fail("That file could not be installed. Choose the firmware.bin file."); return; }
  done("Installed. The clock is restarting.");
  delay(800);
  ESP.restart();
}
static void initWeb() {
  server.on("/", HTTP_GET, []() { pageUsed(); if (signedIn()) server.send_P(200, "text/html; charset=utf-8", WEB_UI); });
  server.on("/setup", HTTP_GET, []() { pageUsed(); if (signedIn()) server.send_P(200, "text/html; charset=utf-8", WEB_UI); });
  server.on("/api/state", HTTP_GET, []() { if (signedIn()) sendState(); });
  server.on("/api/search", HTTP_GET, []() { pageUsed(); if (signedIn()) searchPlaces(); });
  server.on("/api/wifi/scan", HTTP_GET, []() { pageUsed(); if (signedIn()) scanNetworks(); });
  server.on("/api/settings", HTTP_POST, []() { pageUsed(); if (ownPage()) saveSettings(); });
  server.on("/api/wifi", HTTP_POST, []() { pageUsed(); if (ownPage()) saveWifi(); });
  server.on("/api/password", HTTP_POST, []() { pageUsed(); if (ownPage()) savePassword(); });
  server.on("/api/update", HTTP_POST, finishUpdate, receiveUpdate);
  server.onNotFound([]() {
    if (apMode && server.client().localIP() == WiFi.softAPIP()) {
      server.sendHeader("Location", "http://192.168.4.1/", true);
      server.send(302, "text/plain", "");
    } else server.send(404, "text/plain", "Not found");
  });
  static const char *headers[] = {"X-School"};
  server.collectHeaders(headers, 1);
  server.begin();
}

// ==== Building the picture ====
static bool isNight(time_t now, const Settings &s) {
  if (!s.nightOn || now < 1700000000 || s.nightStart == s.nightEnd) return false;
  struct tm t;
  localtime_r(&now, &t);
  const int m = t.tm_hour * 60 + t.tm_min;
  return s.nightStart < s.nightEnd ? m >= s.nightStart && m < s.nightEnd : m >= s.nightStart || m < s.nightEnd;
}
static Scene scene;
static void placeFields(const Settings &s) {
  const float range = rangeMiles(s), span = range / 69.0f + 0.1f;
  float miles[MAX_FIELDS];
  int n = 0;
  for (int i = 0; i < AIRPORT_COUNT; i++) {
    const Airport &a = AIRPORTS[i];
    const float lat = a.latE5 * 1e-5f;
    if (fabsf(lat - (float)s.lat) > span) continue;
    float bearing;
    const float d = milesBetween(s.lat, s.lon, lat, a.lonE5 * 1e-5f, &bearing);
    if (d > range * 0.97f) continue;
    int at = n;
    while (at > 0 && miles[at - 1] > d) at--;
    if (at >= MAX_FIELDS) continue;
    if (n < MAX_FIELDS) n++;
    for (int k = n - 1; k > at; k--) { miles[k] = miles[k - 1]; scene.field[k] = scene.field[k - 1]; }
    miles[at] = d;
    const Pt p = polar(bearing, d / range * RADAR_R);
    strlcpy(scene.field[at].code, a.code, sizeof(scene.field[at].code));
    scene.field[at].x = p.x; scene.field[at].y = p.y; scene.field[at].heading = a.heading;
  }
  scene.fields = n;
}
static bool follows(const Plane &p, const String &wanted) {
  return wanted.length() && (wanted.equalsIgnoreCase(p.call) || wanted.equalsIgnoreCase(p.reg));
}
// Moves each aircraft along its track since it was last heard from, then
// chooses the one the card and Look Up describe.
static void buildScene(const Settings &s, uint32_t ms, time_t now) {
  const float range = rangeMiles(s);
  scene.range = s.range; scene.units = s.units; scene.tags = s.tags; scene.altitudeColours = s.altColours;
  scene.clock24 = s.clock24;
  scene.sweep = s.sweep ? (ms % 6000) * 0.06f : -1;
  Time &t = scene.time;
  t.ready = now > 1700000000;
  if (t.ready) {
    struct tm local, utc;
    localtime_r(&now, &local);
    gmtime_r(&now, &utc);
    t.hour = local.tm_hour; t.minute = local.tm_min; t.second = local.tm_sec; t.day = local.tm_mday;
    t.month = local.tm_mon; t.weekday = local.tm_wday; t.yearDay = local.tm_yday + 1;
    t.utcHour = utc.tm_hour; t.utcMinute = utc.tm_min; t.utcSecond = utc.tm_sec;
  }
  float elevationFt;
  {
    Locked lock(guard);
    elevationFt = homeElevationFt;
  }
  Locked lock(dataGuard);
  scene.sky = skyNow;
  scene.reportAge = skyNow.ready && now > (time_t)skyNow.observed ? (int)((now - skyNow.observed) / 60) : -1;
  scene.tally = tally;
  memcpy(scene.sunrise, sunriseNow, sizeof(scene.sunrise));
  memcpy(scene.sunset, sunsetNow, sizeof(scene.sunset));
  scene.feedOk = liveAt && ms - liveAt < 60000UL;
  scene.note = feedNote;
  int n = 0;
  const float since = scene.feedOk ? (ms - liveAt) / 1000.0f : 0;
  for (int i = 0; scene.feedOk && i < liveCount; i++) {
    const Tracked &k = live[i];
    Plane p = k.p;
    if ((p.ground && !s.ground && !follows(p, s.follow)) || (s.maxAlt && p.alt > s.maxAlt && !follows(p, s.follow))) continue;
    const float seconds = min(since + k.age, 45.0f);
    if (!p.ground && p.speed > 30) {
      const float degrees = p.speed * seconds / 3600.0f / 60.0f;
      p.lat += degrees * cosf(radians(p.track));
      p.lon += degrees * sinf(radians(p.track)) / max(0.1f, cosf(radians(p.lat)));
    }
    p.miles = milesBetween(s.lat, s.lon, p.lat, p.lon, &p.bearing);
    p.inRange = p.miles <= range;
    if (!p.inRange && !follows(p, s.follow)) continue;
    const Pt at = polar(p.bearing, p.miles / range * RADAR_R);
    p.x = at.x; p.y = at.y;
    p.trailCount = 0;
    for (int h = 0; h < k.history; h++) {
      float bearing;
      const float d = milesBetween(s.lat, s.lon, k.hlat[h], k.hlon[h], &bearing);
      if (d > range) continue;
      const Pt q = polar(bearing, d / range * RADAR_R);
      p.trail[p.trailCount][0] = q.x;
      p.trail[p.trailCount][1] = q.y;
      p.trailCount++;
    }
    int where = n;
    while (where > 0 && scene.plane[where - 1].miles > p.miles) { scene.plane[where] = scene.plane[where - 1]; where--; }
    scene.plane[where] = p;
    n++;
  }
  scene.count = n;
  // An emergency comes first, then the one being followed, then the nearest in the air.
  int target = -1;
  for (int i = 0; i < n && target < 0; i++)
    if (scene.plane[i].emergency()) target = i;
  for (int i = 0; i < n && target < 0; i++)
    if (follows(scene.plane[i], s.follow)) target = i;
  for (int i = 0; i < n && target < 0; i++)
    if (!scene.plane[i].ground) target = i;
  scene.target = target;
  scene.route = Route();
  if (target >= 0) {
    const Plane &p = scene.plane[target];
    strlcpy(wantedRoute, p.call, sizeof(wantedRoute));
    for (const Route &r : routes)
      if (p.call[0] && !strcmp(r.call, p.call)) scene.route = r;
    const float up = p.alt - elevationFt, along = p.miles * 5280.0f;
    scene.elevation = constrain(degrees(atan2f(up, max(along, 1.0f))), 0.0f, 90.0f);
  }
}
// The screen a side shows now. Rotation skips whatever the other side shows.
static int chosenScreen(int fixed, int mask, int seconds, int avoid) {
  if (fixed != SCREEN_ROTATE) return fixed;
  int list[SCREEN_END], n = 0;
  for (int i = 1; i < SCREEN_END; i++)
    if ((mask & (1 << i)) && i != avoid) list[n++] = i;
  if (n) return list[(millis() / (seconds * 1000UL)) % n];
  return avoid ? avoid : SCREEN_CLOCK;
}
static void updateScreens() {
  static uint32_t lastLeft = 0, lastRight = 0, lastOnline = 0, secondLeft = 0, secondRight = 0;
  static int lastLeftScreen = -1, lastRightScreen = -1;
  static bool setupShown = false;
  static double fieldLat = 999, fieldLon = 999;
  static int fieldRange = 0, fieldUnits = -1;
  const Settings s = snapshot();
  const uint32_t ms = millis();
  const time_t now = time(nullptr);
  if (zoneChanged) {
    zoneChanged = false;
    applyZone();
    int offset;
    float elevation;
    {
      Locked lock(guard);
      offset = zoneOffset;
      elevation = homeElevationFt;
    }
    prefs.putString("zone", shownZone);
    prefs.putInt("zoneoff", offset);
    prefs.putFloat("elev", elevation);
    redraw = true;
  }
  if (s.lat != fieldLat || s.lon != fieldLon || s.range != fieldRange || s.units != fieldUnits) {
    fieldLat = s.lat; fieldLon = s.lon; fieldRange = s.range; fieldUnits = s.units;
    placeFields(s);
    redraw = true;
  }
  if (WiFi.status() == WL_CONNECTED) lastOnline = ms;
  const bool needSetup = apMode && WiFi.status() != WL_CONNECTED && (!s.ssid.length() || ms - lastOnline > 120000UL);
  const bool night = isNight(now, s);
  const int theme = night && s.nightAction == 0 ? THEME_NIGHT : s.theme;
  const int level = !night || s.nightAction == 0 ? 100 : s.nightAction == 1 ? 50 : s.nightAction == 2 ? 25 : 0;
  const bool relight = level != brightness;
  brightness = level;
  // A fixed screen wins; a rotating side steps round it.
  int rightScreen, leftScreen;
  if (s.rightScreen != SCREEN_ROTATE) {
    rightScreen = s.rightScreen;
    leftScreen = chosenScreen(s.leftScreen, s.leftMask, s.rotateSeconds, rightScreen);
  } else {
    leftScreen = s.leftScreen;
    rightScreen = chosenScreen(s.rightScreen, s.rightMask, s.rotateSeconds, leftScreen);
    leftScreen = chosenScreen(s.leftScreen, s.leftMask, s.rotateSeconds, rightScreen);
  }
  Adafruit_GC9A01A &right = s.swap ? leftTft : rightTft, &left = s.swap ? rightTft : leftTft;
  const bool force = redraw || relight;
  redraw = false;
  const bool sweeping = s.sweep && theme != THEME_NIGHT;
  auto due = [&](int screen, uint32_t last, uint32_t second) {
    if (screen == SCREEN_RADAR) return ms - last >= (sweeping ? 120UL : 1000UL);
    return (uint32_t)now != second;
  };
  const bool drawRight = force || rightScreen != lastRightScreen || needSetup != setupShown || (!needSetup && due(rightScreen, lastRight, secondRight));
  const bool drawLeft = force || leftScreen != lastLeftScreen || due(leftScreen, lastLeft, secondLeft);
  if (!drawRight && !drawLeft) return;
  buildScene(s, ms, now);
  if (!sweeping) scene.sweep = -1;
  const ThemeDraw &look = THEMES[theme];
  if (drawLeft) {
    lastLeft = ms; lastLeftScreen = leftScreen; secondLeft = now;
    // For half a minute after joining, show where the settings page is.
    static char address[24];
    address[0] = 0;
    if (WiFi.status() == WL_CONNECTED && ms - connectedAt < 30000UL)
      strlcpy(address, WiFi.localIP().toString().c_str(), sizeof(address));
    if (address[0]) present(left, [&](Ink &g) { look.message(g, address, "SETTINGS PAGE"); });
    else present(left, [&](Ink &g) { look.screen[leftScreen - 1](g, scene); });
  }
  if (drawRight) {
    lastRight = ms; lastRightScreen = rightScreen; secondRight = now; setupShown = needSetup;
    if (needSetup) present(right, [](Ink &g) { drawSetup(g); });
    else present(right, [&](Ink &g) { look.screen[rightScreen - 1](g, scene); });
  }
}
// Holding the BOOT button for five seconds removes a forgotten page password.
static void checkResetButton() {
  static uint32_t since = 0;
  static bool finished = false;
  if (digitalRead(0) == HIGH) { since = 0; finished = false; return; }
  if (!since) { since = millis(); return; }
  if (finished || millis() - since < 5000UL) return;
  finished = true;
  pagePassword = "";
  prefs.remove("webpass");
  present(rightTft, [](Ink &g) { phosphor::message(g, "PASSWORD", "REMOVED"); });
  delay(3000);
  redraw = true;
}
// The list of types seen before survives a restart, saved now and then.
static void keepTypes() {
  static uint32_t last = 0;
  if (millis() - last < 15UL * 60000UL) return;
  last = millis();
  String copy;
  {
    Locked lock(dataGuard);
    if (!typesChanged) return;
    typesChanged = false;
    copy = knownTypes;
  }
  prefs.putString("types", copy);
}

void setup() {
  Serial.begin(115200);
  delay(250);
  guard = xSemaphoreCreateMutex();
  dataGuard = xSemaphoreCreateMutex();
  loadPrefs();
  knownTypes = prefs.getString("types", ",");
  pinMode(0, INPUT_PULLUP);
  SPI.begin(18, -1, 23, -1);
  pinMode(5, OUTPUT); pinMode(16, OUTPUT);
  digitalWrite(5, HIGH); digitalWrite(16, HIGH);
  rightTft.begin(27000000);
  leftTft.begin(27000000);
  present(rightTft, [](Ink &g) { phosphor::message(g, "GROUND", "SCHOOL"); });
  present(leftTft, [](Ink &g) { phosphor::message(g, "GROUND", "SCHOOL"); });
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  // Time sync is started no matter what, so it recovers whenever Wi-Fi does.
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  applyZone();
  connectHome();
  if (!settings.ssid.length()) startAP();
  initWeb();
  xTaskCreatePinnedToCore(networkTask, "network", 16384, nullptr, 1, nullptr, 0);
}
void loop() {
  server.handleClient();
  if (apMode) dns.processNextRequest();
  checkResetButton();
  keepNetwork();
  updateScreens();
  keepTypes();
  delay(2);
}
