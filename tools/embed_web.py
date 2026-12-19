#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
root = Path(__file__).resolve().parents[1]
source = (root / "web/index.html").read_text(encoding="utf-8")
assert ')CELSHTML"' not in source
(root / "CELSYNIQ/WebPage.h").write_text('/* CELSYNIQ HYST 2.0 RC1 — Copyright (C) 2026 subribe <subribe@gmail.com> */\n// SPDX-License-Identifier: GPL-3.0-or-later\n// Wygenerowano z web/index.html.\n#pragma once\n#include <Arduino.h>\nstatic const char WEB_PAGE[] PROGMEM = R"CELSHTML(' + source + ')CELSHTML";\n', encoding="utf-8")
