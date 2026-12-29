// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstring>
#include <cstdio>
#include <cmath>
#include <cstdlib>
struct Slot {
  int start, end;
  float t, h;
  unsigned days;
};
struct Schedule {
  Slot row[64];
  int count = 0;
  static bool clock(const char *&p, int &m) {
    int h = 0, n = 0;
    while (*p >= '0' && *p <= '9' && n < 2) {
      h = h * 10 + *p++ - '0';
      n++;
    }
    if (!n || *p++ != ':' || *p < '0' || *p > '5' || p[1] < '0' || p[1] > '9')
      return false;
    m = h * 60 + 10 * (p[0] - '0') + p[1] - '0';
    p += 2;
    return m <= 1440;
  }
  static bool number(const char *&p, float &v) {
    char *e;
    v = strtof(p, &e);
    if (e == p || !std::isfinite(v))
      return false;
    p = e;
    return true;
  }
  bool parse(const char *raw) {
    count = 0;
    while (*raw) {
      const char *e = strchr(raw, '\n');
      if (!e)
        e = raw + strlen(raw);
      const char *p = raw;
      raw = *e ? e + 1 : e;
      while (p < e && (*p == ' ' || *p == '\t'))
        ++p;
      if (p == e || *p == '#')
        continue;
      char l[128];
      int n = 0;
      while (p < e) {
        if (*p != ' ' && *p != '\t' && *p != '\r') {
          if (n >= 127)
            return false;
          l[n++] = *p;
        }
        ++p;
      }
      if (!n)
        continue;
      if (count >= 64)
        return false;
      l[n] = 0;
      p = l;
      auto &s = row[count++];
      s.days = 0;
      if (!clock(p, s.start) || s.start == 1440 || *p++ != '-' || !clock(p, s.end) || *p++ != ',' ||
          !number(p, s.t) || *p++ != ',' || !number(p, s.h) || s.t < 5 || s.t > 35 || s.h < .1f || s.h > 5)
        return false;
      s.end %= 1440;
      while (*p) {
        if (*p++ != ',')
          return false;
        const char *b = p;
        while (*p && *p != ',')
          ++p;
        const char *names[] = {"N", "P", "W", "Ś", "C", "PT", "S", "SR"};
        int i = 0;
        while (i < 8 && (strlen(names[i]) != size_t(p - b) || memcmp(names[i], b, p - b)))
          ++i;
        if (i == 8)
          return false;
        unsigned bit = 1u << (i == 7 ? 3 : i);
        if (s.days & bit)
          return false;
        s.days |= bit;
      }
    }
    // Bits for each day, independently for base and overrides.
    for (int m = 0; m < 1440; m++) {
      unsigned days = 0, base = 0;
      for (int i = 0; i < count; i++) {
        auto &s = row[i];
        if (!contains(s, m))
          continue;
        if (!s.days) {
          if (base++)
            return false;
          continue;
        }
        unsigned mask = maskAt(s, m);
        if (days & mask)
          return false;
        days |= mask;
      }
      if (!base && days != 127)
        return false;
    }
    return count > 0;
  }
  static bool contains(const Slot &s, int m) {
    return s.start < s.end ? (m >= s.start && m < s.end) : (m >= s.start || m < s.end);
  }
  static unsigned maskAt(const Slot &s, int m) {
    return s.start > s.end && m < s.end ? ((s.days << 1) & 127) | (s.days >> 6) : s.days;
  }
  const Slot *at(int day, int minute) const {
    const Slot *base = nullptr;
    for (int i = 0; i < count; i++) {
      auto &s = row[i];
      if (!contains(s, minute))
        continue;
      if (!s.days)
        base = &s;
      else if (maskAt(s, minute) & (1u << day))
        return &s;
    }
    return base;
  }
};
