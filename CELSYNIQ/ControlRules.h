/* CELSYNIQ 3.0.0 V3 FULL — Copyright (C) 2026 subribe <subribe@gmail.com> */
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
namespace rules {
inline uint32_t elapsed(uint32_t now, uint32_t then) { return now - then; }
inline bool hysteresis(float t, float target, float h, bool relay) {
  return std::isfinite(t) && (relay ? t < target : t <= target - h);
}
inline bool relayAllowed(bool desired, bool relay, uint32_t now, uint32_t lastOff, uint32_t minOffMs,
                         bool safe) {
  return safe && desired && (relay || elapsed(now, lastOff) >= minOffMs);
}
struct EncoderOffDelay {
  static constexpr uint32_t DURATION_MS = 30000UL;
  bool active = false;
  uint32_t deadline = 0;
  bool start(uint32_t now) {
    if (active)
      return false;
    active = true;
    deadline = now + DURATION_MS;
    return true;
  }
  bool cancel() {
    if (!active)
      return false;
    active = false;
    deadline = 0;
    return true;
  }
  bool expire(uint32_t now) {
    if (!active || (int32_t)(now - deadline) < 0)
      return false;
    cancel();
    return true;
  }
  uint32_t remainingSeconds(uint32_t now) const {
    if (!active)
      return 0;
    int32_t left = (int32_t)(deadline - now);
    return left > 0 ? (uint32_t(left) + 999U) / 1000U : 0;
  }
};
inline float absoluteHumidity(float temperature, float relativeHumidity) {
  if (!std::isfinite(temperature) || !std::isfinite(relativeHumidity) || temperature <= -40 ||
      temperature > 80 || relativeHumidity < 0 || relativeHumidity > 100)
    return NAN;
  const float vapor =
      6.112f * std::exp((17.67f * temperature) / (temperature + 243.5f)) * (relativeHumidity / 100.0f);
  return 216.7f * vapor / (273.15f + temperature);
}
inline float vaporPressure(float t, float rh) {
  if (!std::isfinite(absoluteHumidity(t, rh)))
    return NAN;
  return 6.112f * std::exp(17.67f * t / (t + 243.5f)) * rh / 100.0f;
}
struct Ventilation {
  static constexpr int CAP = 361;
  float history[CAP] = {}, humHistory[CAP] = {}, absHistory[CAP] = {};
  uint32_t stamps[CAP] = {};
  int size = 0, head = 0;
  uint32_t started = 0, cancelled = 0, stabilizedAt = 0;
  bool active = false, lockout = false, stabilizing = false, suspect = false;
  uint32_t events = 0, suspectAt = 0, suppressUntil = 0, extension = 0;
  float lastTempDrop = 0, lastHumidityDrop = 0, lastAbsoluteHumidityDrop = 0, fastRate = NAN,
        fastMoisture = NAN;
  bool evidence = false;
  void clearHistory() { size = head = 0; }
  void reset() {
    active = lockout = stabilizing = suspect = false;
    clearHistory();
    lastTempDrop = lastHumidityDrop = lastAbsoluteHumidityDrop = 0;
    extension = 0;
    suppressUntil = 0;
    fastRate = fastMoisture = NAN;
    evidence = false;
  }
  void end(uint32_t now) {
    active = false;
    suspect = false;
    lockout = true;
    cancelled = now;
    stabilizing = true;
    stabilizedAt = now;
    clearHistory();
    extension = 0;
    evidence = false;
  }
  void tick(uint32_t now, uint32_t duration, uint32_t recovery, bool comfortGuard = false) {
    if (suspect && elapsed(now, suspectAt) >= 120000) {
      suspect = false;
      suppressUntil = now + 120000;
    }
    if (active && (comfortGuard || elapsed(now, started) >= duration + extension)) {
      if (!comfortGuard && evidence && extension < 3600000UL)
        extension += 600000UL;
      else
        end(now);
    }
    if (lockout && elapsed(now, cancelled) >= recovery) {
      lockout = false;
      clearHistory();
    }
    if (stabilizing && elapsed(now, stabilizedAt) >= recovery)
      stabilizing = false;
  }
  bool sample(float t, float humidity, uint32_t now, uint32_t window, float threshold, bool enabled,
              float expectedRate) {
    if (!enabled || !std::isfinite(t)) {
      clearHistory();
      suspect = false;
      evidence = false;
      return false;
    }
    if (size && elapsed(now, stamps[(head + CAP - 1) % CAP]) > 120000)
      clearHistory();
    float best = t, bestHum = humidity, bestAbs = absoluteHumidity(t, humidity);
    uint32_t age = 0;
    float oldT = t, oldRh = humidity;
    uint32_t fastAge = 0;
    for (int i = 0; i < size; i++) {
      uint32_t a = elapsed(now, stamps[i]);
      if (a <= window && a >= 20000 && history[i] > best) {
        best = history[i];
        bestHum = humHistory[i];
        bestAbs = absHistory[i];
        age = a;
      }
      if (a >= 20000 && a <= 120000 && a > fastAge) {
        fastAge = a;
        oldT = history[i];
        oldRh = humHistory[i];
      }
    }
    history[head] = t;
    humHistory[head] = humidity;
    absHistory[head] = absoluteHumidity(t, humidity);
    stamps[head] = now;
    head = (head + 1) % CAP;
    if (size < CAP)
      size++;
    const float ahNow = absoluteHumidity(t, humidity), vp = vaporPressure(t, humidity),
                vpOld = vaporPressure(oldT, oldRh);
    const float drop = best - t, expected = std::fmax(0.0f, expectedRate) * age / 3600000.0f;
    const float rhDrop = std::isfinite(bestHum) && std::isfinite(humidity) ? bestHum - humidity : 0;
    const float ahDrop = std::isfinite(bestAbs) && std::isfinite(ahNow) ? bestAbs - ahNow : 0;
    lastTempDrop = drop;
    lastHumidityDrop = rhDrop;
    lastAbsoluteHumidityDrop = ahDrop;
    float fastDrop = oldT - t;
    float fastExpected = std::fmax(0.0f, expectedRate) * fastAge / 3600000.0f;
    fastRate = fastAge ? -(fastDrop * 3600000.0f / fastAge) : NAN;
    fastMoisture = std::isfinite(vp) && std::isfinite(vpOld) ? vp - vpOld : NAN;
    bool moist = rhDrop >= 7 || ahDrop >= 1.2f;
    evidence = fastAge >= 20000 && ((fastDrop >= 0.15f && fastDrop > fastExpected + 0.12f));
    if (active || lockout)
      return false;
    bool early = fastAge >= 20000 && ((fastDrop >= (moist ? .14f : .18f) && fastDrop > fastExpected + .09f));
    if (early && !suspect && (!suppressUntil || (int32_t)(now - suppressUntil) >= 0)) {
      suspect = true;
      suspectAt = now;
    }
    if (suspect && fastAge >= 60000 && !early && fastDrop < 0.05f)
      suspect = false;
    bool strong = age >= 20000 && drop >= threshold && drop > expected + 0.09f;
    bool supported =
        age >= 20000 && drop >= std::max(0.32f, threshold * 0.22f) && drop > expected + 0.23f && moist;
    if (strong || supported) {
      active = true;
      suspect = false;
      started = now;
      extension = 0;
      events++;
      return true;
    }
    return false;
  }
  bool sample(float t, uint32_t now, uint32_t window, float threshold, bool enabled, float expectedRate) {
    return sample(t, NAN, now, window, threshold, enabled, expectedRate);
  }
  uint32_t remaining(uint32_t now, uint32_t duration) const {
    return active && elapsed(now, started) < duration + extension
               ? (duration + extension - elapsed(now, started) + 999) / 1000
               : 0;
  }
};
} // namespace rules

namespace rules {
inline bool demand(float temp, float target, float h, bool relay, bool valid, bool off, bool inhibit,
                   bool pending, int force, uint32_t run, uint32_t minRun) {
  if (!valid || off || inhibit || force < 0 || !std::isfinite(temp) || temp >= 35 || temp >= target + 0.5f)
    return false;
  if (pending)
    return relay;
  if (force > 0)
    return true;
  return hysteresis(temp, target, h, relay) || (relay && run < minRun && temp < target + 0.2f);
}
} // namespace rules
