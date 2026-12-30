#pragma once
// One entry point for every screen in every theme.
#include "th_phosphor.h"
#include "th_tower.h"
#include "th_glass.h"
#include "th_night.h"
#include "th_warbird.h"

// Rotate keeps the number 0 so that screens can be added after the others.
enum Screen { SCREEN_ROTATE, SCREEN_RADAR, SCREEN_CLOCK, SCREEN_CARD, SCREEN_LOOKUP, SCREEN_WIND, SCREEN_LOG, SCREEN_REPORT, SCREEN_RAW, SCREEN_PLAIN, SCREEN_END };
static constexpr int ALL_SCREENS = ((1 << SCREEN_END) - 1) & ~1;
enum ThemeId { THEME_PHOSPHOR, THEME_TOWER, THEME_GLASS, THEME_NIGHT, THEME_WARBIRD, THEME_COUNT };

struct ThemeDraw {
  void (*screen[SCREEN_END - 1])(Ink &, const Scene &);
  void (*message)(Ink &, const char *, const char *);
};
static const ThemeDraw THEMES[THEME_COUNT] = {
    {{phosphor::radar, phosphor::clock, phosphor::card, phosphor::lookUp, phosphor::wind, phosphor::log, phosphor::report, phosphor::raw, phosphor::plain}, phosphor::message},
    {{tower::radar, tower::clock, tower::card, tower::lookUp, tower::wind, tower::log, tower::report, tower::raw, tower::plain}, tower::message},
    {{glass::radar, glass::clock, glass::card, glass::lookUp, glass::wind, glass::log, glass::report, glass::raw, glass::plain}, glass::message},
    {{night::radar, night::clock, night::card, night::lookUp, night::wind, night::log, night::report, night::raw, night::plain}, night::message},
    {{warbird::radar, warbird::clock, warbird::card, warbird::lookUp, warbird::wind, warbird::log, warbird::report, warbird::raw, warbird::plain}, warbird::message}};
