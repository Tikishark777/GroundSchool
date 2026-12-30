#!/usr/bin/env python3
"""Rebuild src/airports.h from OurAirports (public domain).

The generated file is already included, so this only needs running to refresh it.
    python scripts/generate_airports.py [folder-with-airports.csv-and-runways.csv]
Source: https://github.com/davidmegginson/ourairports-data
"""
import csv, io, re, sys, urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASE = "https://raw.githubusercontent.com/davidmegginson/ourairports-data/main/"
CODE = re.compile(r"^[A-Z0-9]{4}$")


def rows(name):
    if len(sys.argv) > 1:
        text = (Path(sys.argv[1]) / name).read_text(encoding="utf-8-sig")
    else:
        with urllib.request.urlopen(BASE + name, timeout=120) as r:
            text = r.read().decode("utf-8-sig")
    return csv.DictReader(io.StringIO(text))


def number(text, default=None):
    try:
        return float(text)
    except (TypeError, ValueError):
        return default


runways = {}
for r in rows("runways.csv"):
    if r["closed"] == "1":
        continue
    length = number(r["length_ft"], 0)
    ident = r["le_ident"].strip().upper()
    heading = number(r["le_heading_degT"])
    if heading is None:
        m = re.match(r"^(\d\d)", ident)
        heading = int(m.group(1)) * 10 if m else None
    if heading is None or not re.match(r"^\d\d[LRC]?$", ident):
        continue
    best = runways.get(r["airport_ident"])
    if not best or length > best[0]:
        runways[r["airport_ident"]] = (length, ident, round(heading) % 360)

found = {}
for a in rows("airports.csv"):
    kind, scheduled = a["type"], a["scheduled_service"] == "yes"
    if kind not in ("large_airport", "medium_airport") and not (kind == "small_airport" and scheduled):
        continue
    code = (a.get("icao_code") or "").strip().upper()
    if not CODE.match(code):
        code = a["ident"].strip().upper()
    lat, lon = number(a["latitude_deg"]), number(a["longitude_deg"])
    if not CODE.match(code) or lat is None or lon is None:
        continue
    length, ident, heading = runways.get(a["ident"], (0, "", 999))
    found[code] = (round(lat * 100000), round(lon * 100000), int(number(a["elevation_ft"], 0)), heading, ident)

if len(found) < 2000:
    raise SystemExit("Airport data looks incomplete: %d airports" % len(found))
out = ["// Generated from OurAirports (public domain). Do not edit.", "#pragma once", "#include <stdint.h>",
       "struct Airport { char code[5]; int32_t latE5, lonE5; int16_t elevFt; uint16_t heading; char runway[4]; };",
       "static const Airport AIRPORTS[] = {"]
out += ['{"%s",%d,%d,%d,%d,"%s"},' % ((c,) + v) for c, v in sorted(found.items())]
out += ["};", "static const int AIRPORT_COUNT = sizeof(AIRPORTS) / sizeof(AIRPORTS[0]);"]
(ROOT / "src" / "airports.h").write_text("\n".join(out) + "\n", encoding="utf-8")
print(len(found), "airports written")
