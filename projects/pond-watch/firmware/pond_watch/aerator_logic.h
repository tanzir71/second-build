// When should the air pump run? No Arduino code in here, so a normal computer
// can test it: see ../../test/test_aerator.cpp
#pragma once
#include <math.h>
#include <stdint.h>

struct PondRules {
  int startMin = 22 * 60;      // night run, start and stop, minutes after midnight
  int stopMin = 8 * 60;
  int dawnStartMin = 3 * 60;   // always runs here, whatever the oxygen probe says
  int dawnStopMin = 7 * 60;
  float oxygenOn = 4.0f;       // mg/L. Below this the pump starts
  float oxygenOff = 5.0f;      // mg/L. Above this it may stop
  uint32_t minRunSec = 30 * 60;
};

struct PondInput {
  bool clockOk = false;
  int minute = 0;              // minutes after midnight
  bool oxygenFitted = false;
  bool oxygenOk = false;       // the reading makes sense
  float oxygen = NAN;          // mg/L
};

enum class Manual : uint8_t { Auto, On, Off };

enum class Why : uint8_t { ClockUnknown, Night, BeforeDawn, LowOxygen, MinimumRun, Day, OxygenGood, ByHandOn, ByHandOff };

inline const char *whyText(Why w) {
  switch (w) {
    case Why::ClockUnknown: return "The clock is not set, so the pump stays on";
    case Why::Night: return "Night hours";
    case Why::BeforeDawn: return "The hours before dawn, when oxygen is lowest";
    case Why::LowOxygen: return "Oxygen is low";
    case Why::MinimumRun: return "Finishing a 30 minute run";
    case Why::Day: return "Day hours";
    case Why::OxygenGood: return "Oxygen is good";
    case Why::ByHandOn: return "Switched on by hand";
    case Why::ByHandOff: return "Switched off by hand";
  }
  return "";
}

inline bool inWindow(int minute, int start, int stop) {
  if (start == stop) return false;
  return start < stop ? (minute >= start && minute < stop) : (minute >= start || minute < stop);
}

class Aerator {
 public:
  bool on = true;              // start in the safe state
  Why why = Why::ClockUnknown;

  // A hand setting always runs out. "Off" is short, because a forgotten "off" kills fish.
  void byHand(Manual m, uint32_t now) {
    manual_ = m;
    manualUntil_ = now + (m == Manual::Off ? 2u : 12u) * 3600u;
  }

  uint32_t manualLeft(uint32_t now) const {
    return manual_ != Manual::Auto && (int32_t)(manualUntil_ - now) > 0 ? manualUntil_ - now : 0;
  }

  void update(uint32_t now, const PondInput &in, const PondRules &r) {
    if (manual_ != Manual::Auto && manualLeft(now) == 0) manual_ = Manual::Auto;

    if (manual_ == Manual::On) return set(true, Why::ByHandOn, now);
    if (manual_ == Manual::Off) return set(false, Why::ByHandOff, now);

    const bool oxygen = in.oxygenFitted && in.oxygenOk;
    if (oxygen && (in.oxygen < r.oxygenOn || (on && why == Why::LowOxygen && in.oxygen < r.oxygenOff)))
      return set(true, Why::LowOxygen, now);
    if (!in.clockOk) return set(true, Why::ClockUnknown, now);
    if (inWindow(in.minute, r.dawnStartMin, r.dawnStopMin)) return set(true, Why::BeforeDawn, now);
    if (!oxygen && inWindow(in.minute, r.startMin, r.stopMin)) return set(true, Why::Night, now);

    if (on && !handChange() && now - since_ < r.minRunSec) { why = Why::MinimumRun; return; }
    set(false, oxygen ? Why::OxygenGood : Why::Day, now);
  }

 private:
  Manual manual_ = Manual::Auto;
  uint32_t manualUntil_ = 0;
  uint32_t since_ = 0;

  bool handChange() const { return why == Why::ByHandOn; }

  void set(bool next, Why w, uint32_t now) {
    if (next != on) since_ = now;
    on = next;
    why = w;
  }
};

// Most oxygen that fresh water can hold at sea level, mg/L (Benson and Krause, used by USGS DOTABLES).
inline float oxygenFull(float celsius) {
  const double t = celsius + 273.15;
  return (float)exp(-139.34411 + 1.575701e5 / t - 6.642308e7 / (t * t) + 1.243800e10 / (t * t * t) -
                    8.621949e11 / (t * t * t * t));
}

// Galvanic probe: the voltage in air-soaked water at the calibration temperature sets the scale.
// 35 mV per degree is the maker's temperature correction for this probe.
inline float oxygenFromMillivolts(float mv, float celsius, float calMv, float calCelsius) {
  const float fullMv = calMv + 35.0f * (celsius - calCelsius);
  if (fullMv < 50) return NAN;
  return mv * oxygenFull(celsius) / fullMv;
}

inline bool temperatureOk(float c) { return c > -10 && c < 60 && c != 85.0f; }  // 85.0 is the probe's power-up value
