#pragma once
#include "Pixels.h"
#include <cmath>
#include <cstdio>
#include <cstring>
namespace lcd {
constexpr int W = 320, H = 170;
struct Color {
  int r, g, b;
};
constexpr Color white{250, 252, 255}, cyan{100, 222, 255}, red{255, 113, 113}, blue{123, 211, 255},
    green{146, 250, 156};
inline uint16_t rgb(Color c) { return (c.r >> 3) << 11 | (c.g >> 2) << 5 | (c.b >> 3); }
struct Display {
  uint16_t *p;
  void pixel(int x, int y, Color c, int a = 255) {
    if (unsigned(x) >= W || unsigned(y) >= H || !a)
      return;
    auto &v = p[y * W + x];
    if (a < 255) {
      int b = 255 - a;
      c = {(c.r * a + (v >> 11) * 8 * b) / 255, (c.g * a + ((v >> 5) & 63) * 4 * b) / 255,
           (c.b * a + (v & 31) * 8 * b) / 255};
    }
    v = rgb(c);
  }
  static void background(uint16_t *buf) {
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int v = std::max(0, 164 - x - 2 * y);
        int q = std::max(0, x + 2 * y - 480);
        int edge = (x + (y * 3) + y * y / 50 < 86 ? 9 : 0) + (x + 2 * y > 573 ? 5 : 0);
        int k = v / 4 + q / 18 + edge;
        buf[y * W + x] = rgb({4 + k / 2, 10 + k, 16 + 3 * k / 2});
      }
  }
  void image(Asset a, int x, int y, int glow = 0) {
    auto b = a.data;
    for (int j = 0; j < a.h; ++j)
      for (int i = 0; i < a.w; ++i, b += 3) {
        if (b[0] < 26 && b[1] < 40 && b[2] < 58)
          continue;
        pixel(x + i, y + j, {b[0], std::min(255, b[1] + glow), b[2]});
      }
  }
  int mask(Asset a, int x, int y, Color c) {
    for (int j = 0; j < a.h; j++)
      for (int i = 0; i < a.w; i++)
        pixel(x + i, y + j, c, a.data[j * a.w + i]);
    return a.w;
  }
  int stringAt(const Asset *font, const char *s, int x, int y, Color c, bool measure = false) {
    int w = 0;
    const char *codes = "0123456789,-*CFO";
    while (*s) {
      auto pos = strchr(codes, *s++);
      if (!pos)
        continue;
      Asset a = font[pos - codes];
      if (!measure)
        mask(a, x + w, y, c);
      w += a.w;
    }
    return w;
  }
  void reading(float t, int cx, int cy, Asset icon, Color c, bool large = false, bool off = false) {
    char b[20];
    if (off)
      strcpy(b, "OFF");
    else
      snprintf(b, sizeof b, "%.1f*C", t);
    for (char &ch : b)
      if (ch == '.')
        ch = ',';
    auto font = large ? vent : small;
    int x = cx - (icon.w + 4 + stringAt(font, b, 0, 0, c, true)) / 2;
    image(icon, x, cy - icon.h / 2);
    stringAt(font, b, x + icon.w + 4, cy - font[0].h / 2, c);
  }
  void status(int x, int y, bool heat, bool off, bool manualMode, uint32_t now) {
    if (off) {
      image(power, x - 15, y - 16);
      return;
    }
    if (manualMode) {
      image(hand, x + 4, y - 15);
      x -= 15;
    }
    if (heat) {
      float f = sinf(now * .009f) + .6f * sinf(now * .017f);
      image(flame, x - 15, y - 20 + int(f * 1.6f), 15 + int(9 * f));
      for (int j = 0; j < 10; j++) {
        int r = (9 - j) / 3;
        for (int i = -r; i <= r; i++)
          pixel(x + i + int(f * j * .18f), y + 15 - j, {255, 235, 77}, 200);
      }
    } else
      for (int i = 0; i < 8; i++) {
        float a = .785398f * i;
        int l = 138 + int(48 * sinf(now * .0025f - i * .78f));
        for (int r = 7; r <= 12; r++)
          for (int dx = -1; dx <= 1; dx++)
            for (int dy = -1; dy <= 1; dy++)
              pixel(x + int(roundf(cosf(a) * r)) + dx, y + int(roundf(sinf(a) * r)) + dy, {l, l, l + 5});
      }
  }
  void render(const uint16_t *bg, uint32_t now, float t, float target, float hysteresis, float out, bool heat,
              bool manualMode, bool off, bool airing, bool wifi, bool ha, bool pending = false) {
    if (bg)
      memcpy(p, bg, W * H * 2);
    else
      background(p);
    bool ext = std::isfinite(out);
    if (airing && std::isfinite(t)) {
      image(windowPic, 104, 3);
      for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 32; j++) {
          int x = 65 + ((now / 35 + i * 21 + j) % 63);
          int y = 38 + i * 10 + int(3 * sinf(x * .09f + i));
          int a = std::min(j, 31 - j) * 14;
          pixel(x, y, cyan, a);
          pixel(x, y + 1, cyan, a);
        }
      }
      mask(hint0, 31, 96, white);
      reading(t, ext ? 79 : 160, 142, home, white, true);
      if (ext)
        reading(out, 238, 142, outside, cyan, true);
      return;
    }
    if (wifi)
      image(wifiMark, 282, 9);
    if (ha)
      image(haMark, 244, 6);
    char b[20] = {};
    Color color = red;
    if (std::isfinite(t)) {
      snprintf(b, sizeof b, "%.1f", t);
      for (char &ch : b)
        if (ch == '.')
          ch = ',';
      color = t <= target - hysteresis + .0001f ? blue : t > target + hysteresis + .0001f ? red : green;
    } else
      strcpy(b, "--,-");
    int w = stringAt(big, b, 0, 0, color, true);
    int x = (W - w - unit0.w) / 2;
    stringAt(big, b, x, 30, color);
    mask(unit0, x + w, 38, color);
    static bool wasPending = false;
    static uint32_t since = 0;
    if (pending && !wasPending) since = now;
    wasPending = pending;
    if (!pending || (now - since) % 1000 < 600)
      reading(target, ext ? 65 : 97, 143, setIcon, white, false, off || pending);
    if (!std::isfinite(t)) {
      int cx = ext ? 160 : 224;
      for (int y = 0; y < 27; y++)
        for (int x = -y / 2; x <= y / 2; x++)
          pixel(cx + x, 128 + y, red);
      for (int y = 137; y <= 151; y++)
        if (y != 147 && y != 148)
          for (int x = -1; x <= 1; x++)
            pixel(cx + x, y, {0, 0, 0});
    } else
      status(ext ? 160 : 224, 143, heat, off, manualMode, now);
    if (ext)
      reading(out, 255, 143, outside, cyan);
  }
};
} // namespace lcd
