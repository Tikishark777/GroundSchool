# Ground School

An aviation desk clock for an ESP32 with two round displays. **Version 1.0.0.**

**[Install it from your browser](https://tikishark777.github.io/GroundSchool/)** in Chrome or Edge on a computer.

> For interest only. Never use it for flying, navigation or air traffic decisions. Not every aircraft is received, and reports can be late.

## Screens

| Screen | What it shows |
| --- | --- |
| Radar | Aircraft around you with callsigns, altitude, trails and nearby airfields |
| Zulu clock | UTC and local time |
| Aircraft card | The nearest aircraft: type, route when known, altitude, speed, heading, squawk |
| Look Up | Which way to look and how high |
| Runway wind | The latest airport report over the runway, with crosswind and headwind |
| Spotter's log | Today's count, closest, highest, commonest and new types |
| Weather report | A pilot's summary: wind, visibility, cloud, temperature and altimeter |
| METAR as written | The report as pilots read it, without the remarks |
| METAR in plain words | The same report in everyday language: sky, temperature, wind, how far you can see |

Show one screen or rotate your own list on each side. An aircraft sending an emergency squawk (7500, 7600 or 7700) takes over the card and Look Up.

## Themes

Phosphor, Tower, Glass Cockpit, Night Red and Warbird 1944. Night mode can switch to Night Red, dim the screens or turn them off.

## Parts

- 30-pin ESP32 (ESP-WROOM-32) with a screw-terminal breakout board
- Two 1.28 inch 240x240 GC9A01 round displays, seven pin
- USB data cable

## Wiring

| Display pin | Left screen | Right screen |
| --- | --- | --- |
| VCC | 3V3 | 3V3 |
| GND | GND | GND |
| SCL | GPIO 18 | GPIO 18 |
| SDA | GPIO 23 | GPIO 23 |
| RST | GPIO 21 | GPIO 4 |
| DC | GPIO 17 | GPIO 2 |
| CS | GPIO 16 | GPIO 5 |

## Setting it up

1. Install from the web page above.
2. On your phone, join **GroundSchool-Setup** with the password on the right screen.
3. Open `http://192.168.4.1/`, choose your 2.4 GHz network on the Wi-Fi tab.
4. Open the address the clock shows, set your location, pick a theme and screens, and press **Save**.

Use your street address for the location, so that Look Up points the right way.

Set a page password on the Wi-Fi tab to allow updates over Wi-Fi. The sign-in name is `pilot`. Forgotten it? Hold the BOOT button for five seconds.

## The case (optional)

I designed a dual-display clock case with swappable faceplates, [free on MakerWorld](https://makerworld.com/en/models/3955491-esp32-dual-display-desk-clock-swappable-faceplate).

## Good to know

- Routes are looked up by callsign, so private flights usually have none and some can be out of date.
- Weather comes from the nearest airport that has reported in the last three hours.
- The runway shown is one of that airport's runways, not necessarily the one in use.

## More clocks

See [github.com/Tikishark777](https://github.com/Tikishark777), with many more to come.

## Credits

Created by John Christensen ([@Tikishark777](https://github.com/Tikishark777)), [MIT license](LICENSE). Data and fonts are listed in [THIRD_PARTY.md](THIRD_PARTY.md). The wiring layout follows [SkyOrb by GulfCoastMaker](https://github.com/GulfCoastMaker/SkyOrb).
