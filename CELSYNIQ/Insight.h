// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace insight {
inline float clip(float x, float lo, float hi) {
  return std::isfinite(x) ? std::min(hi, std::max(lo, x)) : 0;
}
struct Display {
  float avg = NAN, shown = NAN, candidate = NAN;
  uint32_t last = 0, since = 0;
  float read(float v, uint32_t now) {
    if (!std::isfinite(v)) {
      avg = shown = candidate = NAN;
      return NAN;
    }
    if (!std::isfinite(avg) || now - last > 15000 || std::fabs(v - avg) > .45f) {
      avg = v;
      last = since = now;
      return shown = candidate = std::round(v * 10) / 10;
    }
    uint32_t elapsed = now - last;
    last = now;
    avg += (v - avg) * (1 - std::exp(-float(elapsed) / 5000.0f));
    float next = std::fabs(avg - shown) >= .07999f ? std::round(avg * 10) / 10 : shown;
    if (next != candidate) {
      candidate = next;
      since = now;
    }
    if (now - since >= 3000)
      shown = candidate;
    return shown;
  }
};
} // namespace insight
