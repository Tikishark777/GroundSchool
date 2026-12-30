#pragma once
// What the screens are drawn from. Nothing here touches the hardware.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static constexpr int MAX_PLANES = 40, TRAIL = 8, MAX_FIELDS = 8;

struct Plane {
  char hex[8] = "", call[10] = "", reg[10] = "", type[6] = "", squawk[5] = "";
  float lat = 0, lon = 0;
  float alt = 0;     // feet; only meaningful when not on the ground
  float speed = 0;   // knots
  float track = 0;   // degrees
  float climb = 0;   // feet per minute
  bool ground = false, heli = false, military = false;
  // Worked out before drawing:
  float miles = 0, bearing = 0, x = 0, y = 0;
  bool inRange = false;
  uint8_t trailCount = 0;
  int16_t trail[TRAIL][2] = {};  // newest first, screen position
  bool emergency() const { return !strcmp(squawk, "7500") || !strcmp(squawk, "7600") || !strcmp(squawk, "7700"); }
  const char *name() const { return call[0] ? call : reg[0] ? reg : hex; }
};

struct Route {
  char call[10] = "", from[5] = "", to[5] = "", fromCity[20] = "", toCity[20] = "", airline[28] = "";
};

struct Sky {  // the weather report nearest home
  bool ready = false;
  char station[5] = "", category[5] = "", runway[4] = "", cover[4] = "";
  int windDir = -1, windKt = 0, gustKt = 0, runwayHeading = -1, ceilingFt = -1;
  float tempC = NAN, dewC = NAN, altimeterHpa = NAN;
  char visibility[8] = "";
  uint32_t observed = 0;
  char raw[180] = "";     // the report as written, without its remarks
  char weather[12] = "";  // codes such as "-RA BR"
  uint8_t layers = 0;
  struct Layer { char cover[4]; int base; } layer[3] = {};
};

struct Tally {  // what has been seen since local midnight
  int seen = 0, newTypes = 0;
  float closest = -1, highest = 0;
  char topType[6] = "";
  uint16_t hours[24] = {};
};

struct Field { char code[5]; float x, y; int heading; };

struct Time {  // broken-down time for the faces
  bool ready = false;
  int hour = 0, minute = 0, second = 0, day = 1, month = 0, weekday = 0, yearDay = 1;
  int utcHour = 0, utcMinute = 0, utcSecond = 0;
};

struct Scene {
  Plane plane[MAX_PLANES];
  int count = 0;
  int target = -1;         // the aircraft the card and Look Up follow
  float elevation = 0;     // degrees above the horizon to the target
  Route route;
  Sky sky;
  Tally tally;
  Field field[MAX_FIELDS];
  int fields = 0;
  Time time;
  char sunrise[6] = "", sunset[6] = "";
  int range = 25;          // in the chosen unit
  int units = 0;           // 0 statute miles, 1 nautical, 2 kilometres
  int tags = 1;            // 0 none, 1 callsign and altitude, 2 callsign only, 3 altitude only
  bool altitudeColours = false, clock24 = false;
  int reportAge = -1;      // minutes since the weather report was made
  float sweep = -1;        // degrees; negative when the sweep is off
  bool feedOk = false;     // aircraft data is current
  const char *note = "WAITING";
  const Plane *chosen() const { return target >= 0 && target < count ? &plane[target] : nullptr; }
};

static const char *unitName(int units) { return units == 1 ? "NM" : units == 2 ? "KM" : "MI"; }
static float inUnits(float miles, int units) { return units == 1 ? miles * 0.868976f : units == 2 ? miles * 1.609344f : miles; }
static const char *compass8(float deg) {
  static const char *N[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return N[((int)floorf(deg / 45.0f + 0.5f)) & 7];
}
static const char *compassWord(float deg) {
  static const char *N[] = {"NORTH", "NORTHEAST", "EAST", "SOUTHEAST", "SOUTH", "SOUTHWEST", "WEST", "NORTHWEST"};
  return N[((int)floorf(deg / 45.0f + 0.5f)) & 7];
}
static const char *MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
static const char *DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

// Common type codes spelled out. Others show as the code itself.
static const char *typeName(const char *code) {
  struct T { const char *code, *name; };
  static const T LIST[] = {
      {"A20N", "AIRBUS A320NEO"}, {"A21N", "AIRBUS A321NEO"}, {"A319", "AIRBUS A319"}, {"A320", "AIRBUS A320"},
      {"A321", "AIRBUS A321"}, {"A332", "AIRBUS A330"}, {"A333", "AIRBUS A330"}, {"A339", "AIRBUS A330NEO"},
      {"A359", "AIRBUS A350"}, {"A388", "AIRBUS A380"}, {"AT76", "ATR 72"}, {"B38M", "BOEING 737 MAX 8"},
      {"B39M", "BOEING 737 MAX 9"}, {"B712", "BOEING 717"}, {"B737", "BOEING 737-700"}, {"B738", "BOEING 737-800"},
      {"B739", "BOEING 737-900"}, {"B744", "BOEING 747-400"}, {"B748", "BOEING 747-8"}, {"B752", "BOEING 757-200"},
      {"B763", "BOEING 767-300"}, {"B772", "BOEING 777-200"}, {"B77L", "BOEING 777"}, {"B77W", "BOEING 777-300"},
      {"B788", "BOEING 787-8"}, {"B789", "BOEING 787-9"}, {"BCS3", "AIRBUS A220"}, {"BE20", "KING AIR 200"},
      {"BE36", "BEECH BONANZA"}, {"C130", "C-130 HERCULES"}, {"C17", "C-17"}, {"C172", "CESSNA 172"},
      {"C182", "CESSNA 182"}, {"C208", "CESSNA CARAVAN"}, {"C25A", "CITATION CJ2"}, {"C56X", "CITATION EXCEL"},
      {"C68A", "CITATION LATITUDE"}, {"CL35", "CHALLENGER 350"}, {"CRJ2", "CRJ-200"}, {"CRJ7", "CRJ-700"},
      {"CRJ9", "CRJ-900"}, {"DH8D", "DASH 8 Q400"}, {"DHC2", "DHC-2 BEAVER"}, {"DHC6", "TWIN OTTER"},
      {"E145", "EMBRAER 145"}, {"E170", "EMBRAER 170"}, {"E75L", "EMBRAER 175"}, {"E75S", "EMBRAER 175"},
      {"E190", "EMBRAER 190"}, {"EC35", "EC135"}, {"G280", "GULFSTREAM 280"}, {"GLF6", "GULFSTREAM 650"},
      {"H60", "BLACK HAWK"}, {"MD11", "MD-11"}, {"P28A", "PIPER CHEROKEE"}, {"PA32", "PIPER SARATOGA"},
      {"PC12", "PILATUS PC-12"}, {"R44", "ROBINSON R44"}, {"SR22", "CIRRUS SR22"}};
  for (const T &t : LIST)
    if (!strcmp(code, t.code)) return t.name;
  return code[0] ? code : "TYPE UNKNOWN";
}

// Distance in statute miles and bearing from one place to another.
static float milesBetween(float lat1, float lon1, float lat2, float lon2, float *bearing = nullptr) {
  float dLon = lon2 - lon1;
  while (dLon > 180) dLon -= 360;
  while (dLon < -180) dLon += 360;
  const float north = (lat2 - lat1) * 69.05f;
  const float east = dLon * 69.17f * cosf((lat1 + lat2) * 0.5f * 0.01745329252f);
  if (bearing) *bearing = fmodf(atan2f(east, north) * 57.29578f + 360.0f, 360.0f);
  return sqrtf(north * north + east * east);
}
// Head (or tail, when negative) and cross components of the wind on a runway.
static void windOnRunway(const Sky &s, int &head, int &cross) {
  if (s.windDir < 0 || s.runwayHeading < 0) { head = cross = 0; return; }
  const float a = (s.windDir - s.runwayHeading) * 0.01745329252f;
  head = (int)lroundf(s.windKt * cosf(a));
  cross = (int)lroundf(fabsf(s.windKt * sinf(a)));
}
