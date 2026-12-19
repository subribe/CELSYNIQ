/* CELSYNIQ HYST 2.0 RC1 — Copyright (C) 2026 subribe <subribe@gmail.com> */
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef CELSYNIQ_BENCH_ONLY
#define CELSYNIQ_BENCH_ONLY 1
#endif
#if CELSYNIQ_BENCH_ONLY
#define CELSYNIQ_VERSION "HYST-2.0-RC1-BENCH"
#else
#define CELSYNIQ_VERSION "HYST-2.0-RC1-CO"
#endif
constexpr int PIN_SDA=8, PIN_SCL=9;
constexpr int PIN_CS=10, PIN_MOSI=11, PIN_SCK=12, PIN_DC=13, PIN_RST=14, PIN_BL=21;
constexpr int PIN_RELAY=16, PIN_CLK=4, PIN_DT=5, PIN_SW=6, PIN_WIFI_RESET=7;
constexpr bool RELAY_ACTIVE_HIGH=true;

