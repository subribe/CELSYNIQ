// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
struct Service {
  enum Action { None, Wifi, Factory };
  uint8_t page = 0;
  Action choice = None;
  bool confirm = false, yes = false;
  void hold() { *this = Service{uint8_t(page ? 0 : 1)}; }
  void turn(int d) {
    if (!d || page != 4) return;
    if (confirm) yes = d > 0;
    else if (d > 0) choice = choice == None ? Wifi : Factory;
    else choice = choice == Factory ? Wifi : None;
  }
  Action click() {
    if (!page) return None;
    if (confirm) {
      Action result = yes ? choice : None;
      *this = {};
      return result;
    }
    if (choice != None) { confirm = true; yes = false; }
    else page = page % 4 + 1;
    return None;
  }
};
