// SPDX-License-Identifier: GPL-3.0-or-later
#include "Service.h"
#include <cstring>
#include <new>
#include <cstddef>
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Adafruit_SHT4x.h>
#include <RTClib.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <esp_task_wdt.h>
#include <driver/gpio.h>
#include <cstddef>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <time.h>
#include <sys/time.h>
#include <atomic>
#include <cstdlib>
#include <cerrno>
#include "App.h"
#include "BuildConfig.h"
#include "Insight.h"
#include "ControlRules.h"
#include "WebPage.h"
#include "Screen.h"
#include "Week.h"
#include <esp_sntp.h>
namespace {
constexpr uint32_t SEC = 1000, MINUTE = 60000;
constexpr int SCHED_LEN = 1800, HIST_LEN = 720;
constexpr char TZ_DEFAULT[] = "CET-1CEST,M3.5.0/2,M10.5.0/3";
constexpr char DEFAULT_SCHEDULE[] =
    "00:00-06:00,19,1\n06:00-08:00,21,1\n08:00-16:00,19,1\n16:00-22:30,21,1\n22:30-00:00,19,1";

enum class Mode : uint8_t { Normal, Manual, Off };
enum class Reg : uint8_t { Normal, Failure, Off, Vent, SensorError };
const char *modeName(Mode m) {
  return m == Mode::Normal ? "Harmonogram" : m == Mode::Manual ? "Manualny" : "OFF";
}
struct Settings {
  Mode mode = Mode::Normal, previous = Mode::Normal;
  float manual = 21, hysteresis = 0.3, tempCorrection = 0, humidityCorrection = 0, outCorrection = 0,
        ventDrop = 2;
  uint16_t timeout = 300, maxAge = 30, minOff = 5, minOn = 1, ventWindow = 10, ventDuration = 60,
           ventRecover = 15;
  uint8_t brightness = 80, standbyBrightness = 10, standbyMinutes = 5, telemetry = 2;
  bool external = false, ventEnable = true, ntp = true, manualTimeOverride = false;
  char outdoorTopic[160] = "celsyniq/outdoor/set", haEntity[120] = "sensor.temperatura_zewnetrzna",
       tz[80] = "CET-1CEST,M3.5.0/2,M10.5.0/3";
  char schedule[SCHED_LEN] = {};
};
struct NetworkInfo {
  bool wifi = false, ap = false, mqtt = false, haOnline = false;
  int rssi = 0;
  uint32_t wifiDrops = 0, mqttDrops = 0;
  char ip[40] = "—", ssid[40] = "", password[20] = "", base[200] = "";
};
struct Command {
  char key[32];
  char value[4096];
};
struct Outdoor {
  float temp = NAN;
  bool valid = false;
  uint32_t received = 0;
  int64_t measured = 0;
};
struct Snapshot {
  Settings cfg;
  Mode mode = Mode::Normal;
  Reg reg = Reg::Normal;
  float temp = NAN, hum = NAN, out = NAN, target = 21, hyst = 1;
  bool ventSuspect = false;
  uint32_t ventExtension = 0;
  bool sensor = false, rtc = false, timeOk = false, relay = false, physical = false, outOk = false,
       encoderOffPending = false;
  Service menu{};
  uint32_t lockLeft = 0;
  uint32_t cycles = 0, day = 0, relaySince = 0, heatingSec = 0, blockSec = 0, ventSec = 0, ventCount = 0,
           outAge = 0, outRxAge = 0, sensorErrors = 0, seq = 0;
  int force = 0;
  uint32_t forceSec = 0;
  bool saved = true;
  uint32_t logBytes = 0, logEvents = 0;
  bool logReady = false;
  uint32_t commandSeq = 0, encoderOffRemaining = 0;
  bool commandOk = true;
  char commandMsg[120] = "Gotowy", reason[120] = "Uruchamianie", clock[16] = "--:--", dateTime[24] = "";
  int64_t epochTime = 0;
};

struct History {
  int64_t epoch;
  float t, h, out, target, hyst;
  uint32_t uptime, cycles, heatingSec, block, vent;
  bool relay;
  Mode mode;
  char reason[120];
};
struct PersistSettings {
  Settings cfg;
  uint32_t crc;
};
bool freshInstall = false;
Settings cfg;
Schedule schedule;
Snapshot live, shared;
NetworkInfo networkShared;
std::atomic<uint32_t> uiActivityAt{0};
uint32_t bootCount = 0;
std::atomic<bool> watchdogConfigured{false};
constexpr int DECISION_LOG_LEN = 80;
constexpr size_t DECISION_LOG_MAX_BYTES = 64UL * 1024UL;
struct DecisionEvent {
  int64_t epoch = 0;
  uint32_t uptime = 0;
  char action[32] = {};
  char reason[128] = {};
};
DecisionEvent decisionLog[DECISION_LOG_LEN];
uint16_t decisionHead = 0, decisionCount = 0;
QueueHandle_t decisionQueue = nullptr;
portMUX_TYPE decisionMux = portMUX_INITIALIZER_UNLOCKED;
Outdoor outdoor;
rules::Ventilation vent;
rules::EncoderOffDelay encoderOff;
Preferences controlPrefs;
QueueHandle_t commands = nullptr, outdoorQueue = nullptr;
SemaphoreHandle_t snapshotMutex = nullptr, networkMutex = nullptr, historyMutex = nullptr;

History *history = nullptr;
int histHead = 0, histSize = 0, historyCapacity = 0;
std::atomic<bool> wifiReset{false}, requestNtp{false};
uint16_t lastCycleRunMinutes = 0, lastOffDurationMinutes = 0;
bool decisionFsReady = false;
uint32_t decisionLogBytes = 0, decisionLogEvents = 0, lastDecisionPrune = 0;
Adafruit_SHT4x sht;
RTC_DS3231 rtc;
bool rtcPresent = false, rtcValid = false;
Adafruit_ST7789 tft(&SPI, PIN_CS, PIN_DC, PIN_RST);
GFXcanvas16 *canvas = nullptr;
uint32_t lastOff = 0, lastOn = 0, lastSense = 0, lastMinute = 0, lastClock = 0, lastSnapshot = 0,
         lastSave = 0, lastRtcSync = 0, menuAt = 0;
bool dirty = false;
uint32_t sensorLastOk = 0, lastVentSample = 0;
int localMinute = 0;
uint32_t lastStats = 0, relaySecRemainder = 0;
bool ntpSyncPending = true;
char suffix[13] = {};
portMUX_TYPE encoderMux = portMUX_INITIALIZER_UNLOCKED;
volatile int32_t encDelta = 0;
volatile int8_t encAccumulator = 0;
volatile uint8_t encOld = 0;
const int8_t DRAM_ATTR transition[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
uint32_t crc32(const void *ptr, size_t n) {
  uint32_t c = 0xffffffff;
  const uint8_t *p = (const uint8_t *)ptr;
  while (n--) {
    c ^= *p++;
    for (int i = 0; i < 8; i++)
      c = (c >> 1) ^ (0xedb88320UL & -(int32_t)(c & 1));
  }
  return ~c;
}
void copyText(char *out, size_t n, const String &v) {
  if (n)
    snprintf(out, n, "%s", v.c_str());
}
bool finiteRange(float f, float lo, float hi) { return std::isfinite(f) && f >= lo && f <= hi; }
bool strictFloat(String v, float &out) {
  v.trim();
  if (!v.length())
    return false;
  char *end = nullptr;
  errno = 0;
  out = strtof(v.c_str(), &end);
  return end && *end == '\0' && end != v.c_str() && !errno && std::isfinite(out);
}
bool parseBool(String s, bool &v) {
  s.trim();
  s.toLowerCase();
  if (s == "1" || s == "on" || s == "true") {
    v = true;
    return true;
  }
  if (s == "0" || s == "off" || s == "false") {
    v = false;
    return true;
  }
  return false;
}
bool validTopic(const String &s) {
  if (!s.length() || s.length() >= 160 || s.indexOf('+') >= 0 || s.indexOf('#') >= 0)
    return false;
  for (unsigned i = 0; i < s.length(); i++)
    if ((uint8_t)s[i] < 33)
      return false;
  return true;
}
bool validEntity(const String &s) {
  if (!s.startsWith("sensor.") || s.length() < 8 || s.length() >= 120)
    return false;
  for (unsigned i = 7; i < s.length(); i++)
    if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '_'))
      return false;
  return true;
}
String fmt(float n, int places = 1) { return std::isfinite(n) ? String(n, places) : String("—"); }
String fmtPl(float n, int places = 1) {
  String s = fmt(n, places);
  s.replace('.', ',');
  return s;
}
void feed() {
  if (esp_task_wdt_status(nullptr) == ESP_OK)
    esp_task_wdt_reset();
}
void addWdt() { esp_task_wdt_add(nullptr); }
Snapshot getSnapshot() {
  Snapshot s;
  if (xSemaphoreTake(snapshotMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    s = shared;
    xSemaphoreGive(snapshotMutex);
  }
  return s;
}
NetworkInfo getNetwork() {
  NetworkInfo n;
  if (xSemaphoreTake(networkMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    n = networkShared;
    xSemaphoreGive(networkMutex);
  }
  return n;
}
void setNetwork(const NetworkInfo &n) {
  if (xSemaphoreTake(networkMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    networkShared = n;
    xSemaphoreGive(networkMutex);
  }
}
void setSnapshot() {
  live.cfg = cfg;
  if (xSemaphoreTake(snapshotMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    shared = live;
    xSemaphoreGive(snapshotMutex);
  }
}
void logDecision(const char *action, const char *reason) {
  DecisionEvent event{};
  event.epoch = live.epochTime;
  event.uptime = millis() / 1000;
  snprintf(event.action, sizeof(event.action), "%s", action ? action : "");
  snprintf(event.reason, sizeof(event.reason), "%s", reason ? reason : "");
  portENTER_CRITICAL(&decisionMux);
  if (decisionCount) {
    auto &prev = decisionLog[(decisionHead + DECISION_LOG_LEN - 1) % DECISION_LOG_LEN];
    if (event.uptime - prev.uptime < 60 && !strcmp(event.action, prev.action) &&
        !strcmp(event.reason, prev.reason)) {
      portEXIT_CRITICAL(&decisionMux);
      return;
    }
  }
  decisionLog[decisionHead] = event;
  decisionHead = (decisionHead + 1) % DECISION_LOG_LEN;
  if (decisionCount < DECISION_LOG_LEN)
    decisionCount++;
  portEXIT_CRITICAL(&decisionMux);
  if (decisionQueue)
    xQueueSend(decisionQueue, &event, 0);
}
void relayWrite(bool on, uint32_t now) {
  if (on == live.relay) {
    if (!on) {
      digitalWrite(PIN_RELAY, RELAY_ACTIVE_HIGH ? LOW : HIGH);
      live.physical = false;
    }
    return;
  }
  live.relay = on;
  if (on) {
    lastOffDurationMinutes = (uint16_t)std::min<uint32_t>(65535, (now - lastOff) / MINUTE);
    lastOn = now;
    live.cycles++;
  } else {
    lastCycleRunMinutes = (uint16_t)std::min<uint32_t>(65535, (now - lastOn) / MINUTE);
    lastOff = now;
  }
  // Jedyne miejsce sterujące fizycznym wyjściem po setup().
  bool physical = on;
  digitalWrite(PIN_RELAY, (physical == RELAY_ACTIVE_HIGH) ? HIGH : LOW);
  live.physical = physical;
  logDecision(on ? "Żądanie grzania ON" : "Żądanie grzania OFF", live.reason);
}
void markDirty() {
  dirty = true;
  lastSave = millis();
}

int weekdayNow = 0;
uint32_t forceAt = 0;
std::atomic<bool> synced{false}, syncSeen{false};
void saveSettings() {
  PersistSettings v{cfg, 0};
  v.crc = crc32(&v.cfg, sizeof(Settings));
  live.saved = controlPrefs.putBytes("cfg", &v, sizeof v) == sizeof v;
  dirty = !live.saved;
  lastSave = millis();
  if (dirty)
    logDecision("NVS", "Błąd zapisu ustawień");
}
bool loadSettings() {
  if (!controlPrefs.begin("classic1", false))
    return false;
  freshInstall = !controlPrefs.isKey("cfg");
  if (freshInstall) {
    strcpy(cfg.schedule, DEFAULT_SCHEDULE);
    // Only copy validated settings. Never import an override or an active output.
    cfg.mode = Mode::Off;
    Preferences old;
    if (old.begin("celsyniq2", true)) {
      static struct Legacy {
        uint32_t version;
        uint8_t modes[3];
        float manual, hyst, temp, humidity, out, unused, drop;
        uint16_t timeout, age, minimum, reserved[3], window, duration, recovery;
        uint8_t brightness, dim, delay, telemetry, external, skip[2], vent, ntp, manualClock;
        uint32_t counters[2];
        char topic[160], entity[120], tz[80], plan[1800];
        uint32_t crc;
      } v{};
      static_assert(sizeof(v) == 2236);
      if (old.getBytes("settings", &v, sizeof v) == sizeof v && v.version == 3 &&
          v.crc == crc32(&v, offsetof(Legacy, crc))) {
        if (!v.plan[1799] && schedule.parse(v.plan))
          strcpy(cfg.schedule, v.plan);
        if (finiteRange(v.manual, 5, 35))
          cfg.manual = v.manual;
        if (finiteRange(v.hyst, .1, 5))
          cfg.hysteresis = v.hyst;
        if (finiteRange(v.temp, -5, 5))
          cfg.tempCorrection = v.temp;
        if (finiteRange(v.humidity, -20, 20))
          cfg.humidityCorrection = v.humidity;
        if (finiteRange(v.out, -5, 5))
          cfg.outCorrection = v.out;
        if (finiteRange(v.drop, .5, 5))
          cfg.ventDrop = v.drop;
        if (v.minimum >= 1 && v.minimum <= 120)
          cfg.minOff = v.minimum;
        if (v.window >= 2 && v.window <= 60)
          cfg.ventWindow = v.window;
        if (v.duration >= 5 && v.duration <= 60)
          cfg.ventDuration = v.duration;
        if (v.recovery >= 5 && v.recovery <= 60)
          cfg.ventRecover = v.recovery;
        if (v.age >= 1 && v.age <= 1440)
          cfg.maxAge = v.age;
        if (v.timeout >= 60)
          cfg.timeout = v.timeout;
        cfg.ventEnable = v.vent;
        cfg.ntp = v.ntp;
        cfg.external = v.external;
        if (!v.topic[159] && validTopic(v.topic))
          strcpy(cfg.outdoorTopic, v.topic);
        if (!v.entity[119] && validEntity(v.entity))
          strcpy(cfg.haEntity, v.entity);
        if (!v.tz[79] && v.tz[0])
          strcpy(cfg.tz, v.tz);
        if (v.brightness >= 5 && v.brightness <= 100)
          cfg.brightness = v.brightness;
        if (v.dim <= 100)
          cfg.standbyBrightness = v.dim;
        if (v.delay <= 120)
          cfg.standbyMinutes = v.delay;
        if (v.telemetry <= 2)
          cfg.telemetry = v.telemetry;
      }
      old.end();
    } else if (old.begin("thermostat", true)) {
      String plan = old.getString("schedule", "");
      if (plan.length() < SCHED_LEN && schedule.parse(plan.c_str()))
        strcpy(cfg.schedule, plan.c_str());
      float t = old.getFloat("lastSet", 21), h = old.getFloat("manHyst", .3);
      if (finiteRange(t, 5, 35))
        cfg.manual = t;
      if (finiteRange(h, .1, 5))
        cfg.hysteresis = h;
      cfg.ntp = old.getBool("ntp", true);
      cfg.brightness = std::clamp<int>(old.getUChar("bright", 80), 5, 100);
      old.end();
    }
    saveSettings();
  } else {
    PersistSettings v;
    if (controlPrefs.getBytes("cfg", &v, sizeof v) != sizeof v || v.crc != crc32(&v.cfg, sizeof(Settings)))
      return false;
    cfg = v.cfg;
  }
  if (!schedule.parse(cfg.schedule))
    return false;
  setenv("TZ", cfg.tz, 1);
  tzset();
  live.mode = cfg.mode;
  return true;
}
void changeMode(Mode m) {
  encoderOff.cancel();
  live.force = 0;
  if (m == Mode::Off) {
    if (cfg.mode != Mode::Off)
      cfg.previous = cfg.mode;
    vent.reset();
  }
  if (cfg.mode != m) {
    cfg.mode = m;
    markDirty();
    if (m == Mode::Off) {
      strcpy(live.reason, "Wyłączony");
      relayWrite(false, millis());
      saveSettings();
    }
    logDecision("Tryb", modeName(m));
  }
}
bool cancelEncoderOff(const char *reason) {
  if (!encoderOff.cancel())
    return false;
  logDecision("Anulowano odroczenie OFF", reason ? reason : "Anulowano");
  return true;
}
void requestEncoderOff(uint32_t now) {
  if (encoderOff.start(now)) {
    logDecision("Odroczone wyłączenie",
                "OFF z enkodera: 30 s na anulowanie; przekaźnik pozostaje w dotychczasowym stanie");
  }
}
void shortClick() {
  uint32_t now = millis();
  if (encoderOff.active) {
    cancelEncoderOff("Anulowano ponownym kliknięciem enkodera");
    return;
  }
  if (live.menu.page) {
    menuAt = now;
    auto action = live.menu.click();
    if (action == Service::Wifi) wifiReset.store(true);
    if (action == Service::Factory) {
      relayWrite(false, now);
      changeMode(Mode::Off);
      // Boot finishes cleanup before any task can load settings or reconnect.
      if (controlPrefs.putBool("wipe", true)) ESP.restart();
      else logDecision("Reset", "Błąd zapisu żądania resetu");
    }
    return;
  }
  if (vent.active || vent.suspect) {
    vent.end(now);
    logDecision("Wietrzenie", "Anulowano enkoderem");
    return;
  }
  if (cfg.mode == Mode::Manual) {
    changeMode(Mode::Normal);
    return;
  }
  if (cfg.mode == Mode::Off) {
    changeMode(cfg.previous);
    return;
  }
  requestEncoderOff(now);
}
void IRAM_ATTR encoderISR() {
  uint8_t next = (gpio_get_level((gpio_num_t)PIN_CLK) << 1) | gpio_get_level((gpio_num_t)PIN_DT);
  portENTER_CRITICAL_ISR(&encoderMux);
  encAccumulator += transition[(encOld << 2) | next];
  encOld = next;
  if (encAccumulator >= 2) {
    encDelta++;
    encAccumulator = 0;
  } else if (encAccumulator <= -2) {
    encDelta--;
    encAccumulator = 0;
  }
  portEXIT_CRITICAL_ISR(&encoderMux);
}
void encoderTick(uint32_t now) {
  static bool raw = false, stable = false, longDone = false, suppressReleaseClick = false;
  static uint32_t changed = 0, pressed = 0;
  bool r = digitalRead(PIN_SW) == LOW;
  if (r != raw) {
    raw = r;
    changed = now;
    uiActivityAt.store(now);
    // Naciśnięcie rozpoczęte przed terminem anuluje odroczenie. Pomijamy
    // odpowiadające mu zwolnienie, aby nie uruchomić od razu kolejnego OFF.
    if (r && encoderOff.active && (int32_t)(encoderOff.deadline - now) >= 0) {
      cancelEncoderOff("Anulowano naciśnięciem enkodera");
      suppressReleaseClick = true;
    } else if (!r && suppressReleaseClick && !stable) {
      suppressReleaseClick = false;
    }
  }
  if (encoderOff.expire(now)) {
    logDecision("Zakończono odroczenie OFF", "Upłynęło 30 s od kliknięcia enkodera");
    changeMode(Mode::Off);
  }
  portENTER_CRITICAL(&encoderMux);
  int32_t d = encDelta;
  encDelta = 0;
  portEXIT_CRITICAL(&encoderMux);
  if (d) {
    uiActivityAt.store(now);
    if (encoderOff.active)
      cancelEncoderOff("Anulowano obrotem enkodera");
    else if (live.menu.page) {
      menuAt = now;
      if (!r && !stable) live.menu.turn(d);
    } else if (cfg.mode != Mode::Off && !vent.active) {
      if (cfg.mode != Mode::Manual)
        cfg.manual = live.target;
      changeMode(Mode::Manual);
      cfg.manual = std::clamp<float>(cfg.manual + 0.5f * d, 5, 35);
      markDirty();
    }
  }
  if (r != stable && now - changed >= 35) {
    stable = r;
    if (r) {
      pressed = now;
      longDone = false;
    } else {
      if (!longDone && !suppressReleaseClick)
        shortClick();
      suppressReleaseClick = false;
    }
  }
  if (stable && !longDone && now - pressed >= (live.menu.page ? 2000U : 5000U)) {
    longDone = true;
    live.menu.hold();
    menuAt = now;
  }
  if (live.menu.page && !stable && !r && now - menuAt >= 30000)
    live.menu = {};
}
void readSensor(uint32_t now) {
  static bool initialized = false;
  static uint32_t retry = 0;
  if (!initialized) {
    if (retry && now - retry < 10000)
      return;
    retry = now;
    initialized = sht.begin(&Wire);
    if (initialized) {
      sht.setPrecision(SHT4X_HIGH_PRECISION);
      sht.setHeater(SHT4X_NO_HEATER);
    }
  }
  sensors_event_t h, t;
  if (initialized && sht.getEvent(&h, &t) && finiteRange(t.temperature, -20, 60) &&
      finiteRange(h.relative_humidity, 0, 100)) {
    live.sensor = true;
    live.temp = t.temperature + cfg.tempCorrection;
    live.hum = std::clamp<float>(h.relative_humidity + cfg.humidityCorrection, 0, 100);
    sensorLastOk = now;

  } else {
    live.sensorErrors++;
    live.sensor = false;
    live.temp = live.hum = NAN;
    initialized = false;
    retry = now;
  }
}
void updateClock(uint32_t now) {
  if (synced.exchange(false))
    ntpSyncPending = true;
  time_t sys = time(nullptr);
  bool systemOk = cfg.ntp && !cfg.manualTimeOverride && sys > 1700000000 && syncSeen.load();
  if (systemOk && rtcPresent && (ntpSyncPending || now - lastRtcSync >= 6UL * 60UL * MINUTE)) {
    struct tm tm {};
    localtime_r(&sys, &tm);
    rtc.adjust(DateTime(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec));
    rtcValid = true;
    lastRtcSync = now;
    ntpSyncPending = false;
  }
  DateTime dt(2000, 1, 1, 0, 0, 0);
  live.rtc = rtcPresent && rtcValid;
  if (live.rtc && !systemOk) {
    dt = rtc.now();
    if (!dt.isValid() || dt.year() < 2024 || dt.year() > 2099) {
      rtcValid = false;
      live.rtc = false;
    }
  }
  static uint32_t lastRtcValue = 0, lastRtcAdvance = 0;
  if (live.rtc && !systemOk) {
    uint32_t raw = dt.unixtime();
    if (lastRtcValue != raw) {
      lastRtcValue = raw;
      lastRtcAdvance = now;
    } else if (now - lastRtcAdvance > 5000) {
      rtcValid = false;
      live.rtc = false;
    }
  }
  if (live.rtc && !systemOk) {
    struct tm tm {};
    tm.tm_year = dt.year() - 1900;
    tm.tm_mon = dt.month() - 1;
    tm.tm_mday = dt.day();
    tm.tm_hour = dt.hour();
    tm.tm_min = dt.minute();
    tm.tm_sec = dt.second();
    tm.tm_isdst = -1;
    live.epochTime = mktime(&tm);
    live.timeOk = live.epochTime > 1700000000;
  } else if (systemOk) {
    struct tm tm {};
    localtime_r(&sys, &tm);
    dt = DateTime(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    live.epochTime = sys;
    live.timeOk = true;
  } else {
    live.timeOk = false;
    live.epochTime = 0;
  }
  if (live.timeOk) {
    weekdayNow = dt.dayOfTheWeek();
    localMinute = dt.hour() * 60 + dt.minute();
    snprintf(live.clock, sizeof(live.clock), "%02d:%02d", dt.hour(), dt.minute());
    snprintf(live.dateTime, sizeof(live.dateTime), "%04d-%02d-%02dT%02d:%02d", dt.year(), dt.month(),
             dt.day(), dt.hour(), dt.minute());
    uint32_t day = dt.unixtime() / 86400;
    if (live.day && day != live.day) {
      live.cycles = 0;
      live.heatingSec = 0;
      vent.events = 0;
    }
    live.day = day;
  } else {
    strcpy(live.clock, "--:--");
    live.dateTime[0] = '\0';
  }
}
void commandResult(bool ok, const char *msg) {
  live.commandSeq++;
  live.commandOk = ok;
  copyText(live.commandMsg, sizeof(live.commandMsg), msg);
}
struct Field {
  const char *key;
  const char *label;
  float lo, hi, step;
};
const Field fields[] = {{"manual", "Nastawa ręczna (°C)", 5, 35, .1},
                        {"hysteresis", "Histereza ręczna (°C)", .1, 5, .1},
                        {"minOff", "Minimalny postój (min)", 1, 120, 1},
                        {"minOn", "Minimalna praca (min)", 0, 30, 1},
                        {"tempCorrection", "Korekta temperatury (°C)", -5, 5, .1},
                        {"humidityCorrection", "Korekta wilgotności (%)", -20, 20, .1},
                        {"brightness", "Jasność (%)", 5, 100, 1},
                        {"standbyBrightness", "Jasność spoczynkowa (%)", 0, 100, 1},
                        {"standbyMinutes", "Przyciemnienie po (min, 0 wyłącza)", 0, 120, 1},
                        {"ventEnable", "Wykrywanie wietrzenia", 0, 1, 0},
                        {"ventWindow", "Okno analizy (min)", 2, 60, 1},
                        {"ventDuration", "Blokada (min)", 5, 60, 1},
                        {"ventDrop", "Próg spadku (°C)", .5, 5, .1},
                        {"ventRecover", "Przerwa po wietrzeniu (min)", 5, 60, 1},
                        {"external", "Temperatura z HA", 0, 1, 0},
                        {"maxAge", "Ważność pomiaru (min)", 1, 1440, 1},
                        {"timeout", "Limit ciszy MQTT (s)", 60, 65535, 1},
                        {"outCorrection", "Korekta zewnętrzna (°C)", -5, 5, .1},
                        {"ntp", "Zegar z internetu (NTP)", 0, 1, 0},
                        {"telemetry", "Telemetria MQTT (0/1/2 = 30/15/10 s)", 0, 2, 1}};
#define EACH(X)                                                                                              \
  X(manual)                                                                                                  \
  X(hysteresis) X(minOff) X(minOn) X(tempCorrection) X(humidityCorrection) X(brightness)                     \
      X(standbyBrightness) X(standbyMinutes) X(ventEnable) X(ventWindow) X(ventDuration) X(ventDrop)         \
          X(ventRecover) X(external) X(maxAge) X(timeout) X(outCorrection) X(ntp) X(telemetry)
void settingsDoc(JsonDocument &j, const Settings &c) {
#define SAVE(k) j[#k] = c.k;
  EACH(SAVE)
#undef SAVE
  j["schedule"] = c.schedule;
  j["outTopic"] = c.outdoorTopic;
  j["haEntity"] = c.haEntity;
  j["tz"] = c.tz;
}
bool edit(Settings &x, String k, String v) {
  if (k == "schedule") {
    Schedule test;
    if (v.length() >= SCHED_LEN || !test.parse(v.c_str()))
      return false;
    strcpy(x.schedule, v.c_str());
    return true;
  }
  if (k == "outTopic" && validTopic(v) && v != "homeassistant/status" && v.indexOf("/v2alpha1/") < 0 &&
      v.indexOf('"') < 0 && v.indexOf(char(92)) < 0) {
    strcpy(x.outdoorTopic, v.c_str());
    return true;
  }
  if (k == "haEntity" && validEntity(v)) {
    strcpy(x.haEntity, v.c_str());
    return true;
  }
  if (k == "tz" && v.length() && v.length() < 80) {
    strcpy(x.tz, v.c_str());
    return true;
  }
  for (auto &f : fields)
    if (k == f.key) {
      float n;
      bool b;
      if (!f.step) {
        if (!parseBool(v, b))
          return false;
        n = b;
      } else if (!strictFloat(v, n) || !finiteRange(n, f.lo, f.hi) || (f.step == 1 && floor(n) != n))
        return false;
#define SET(key)                                                                                             \
  if (k == #key) {                                                                                           \
    x.key = n;                                                                                               \
    return true;                                                                                             \
  }
      EACH(SET)
#undef SET
    }
  return false;
}
bool apply(const Command &c) {
  String k = c.key, v = c.value;
  uint32_t now = millis();
  if (k == "mode") {
    if (v == "off" || v == "OFF")
      changeMode(Mode::Off);
    else if (v == "auto" || v == "Harmonogram")
      changeMode(Mode::Normal);
    else if (v == "heat" || v == "Manualny" || v == "manual")
      changeMode(Mode::Manual);
    else
      return false;
    return true;
  }
  if (k == "relay_override") {
    if (v == "ON") {
      if (!live.sensor || cfg.mode == Mode::Off || vent.active || vent.suspect || encoderOff.active ||
          live.temp >= live.target + .5f || live.temp >= 35)
        return false;
      live.force = 1;
      forceAt = now;
    } else if (v == "OFF") {
      live.force = -1;
      encoderOff.cancel();
    } else if (v == "AUTO")
      live.force = 0;
    else
      return false;
    logDecision("Wymuszenie", c.value);
    return true;
  }
  if (k == "cancelVent") {
    if (!vent.active && !vent.suspect)
      return false;
    vent.end(now);
    logDecision("Wietrzenie", "Anulowano");
    return true;
  }
  if (k == "syncTime") {
    cfg.ntp = true;
    cfg.manualTimeOverride = false;
    syncSeen = false;
    requestNtp = true;
    markDirty();
    return true;
  }
  if (k == "clock") {
    int y, m, d, h, i, n = 0;
    if (!rtcPresent || sscanf(c.value, "%4d-%2d-%2dT%2d:%2d%n", &y, &m, &d, &h, &i, &n) != 5 || n != 16 ||
        v.length() != 16 || y < 2024 || y > 2099 || m < 1 || m > 12 || d < 1 || d > 31 || h < 0 || h > 23 ||
        i < 0 || i > 59)
      return false;
    DateTime dt(y, m, d, h, i, 0);
    if (!dt.isValid())
      return false;
    rtc.adjust(dt);
    rtcValid = true;
    cfg.ntp = false;
    cfg.manualTimeOverride = true;
    markDirty();
    updateClock(now);
    return true;
  }
  Settings x = cfg;
  if (k == "settings" || k == "restore") {
    JsonDocument j;
    if (deserializeJson(j, v) || !j.is<JsonObject>())
      return false;
    if (k == "restore" && (cfg.mode != Mode::Off || !j["schedule"].is<const char *>() ||
                           j.size() != sizeof(fields) / sizeof(fields[0]) + 4))
      return false;
    for (JsonPair kv : j.as<JsonObject>())
      if (!edit(x, kv.key().c_str(), kv.value().as<String>()))
        return false;
  } else if (!edit(x, k == "setpoint" ? "manual" : k, v))
    return false;
  bool timeChange = x.ntp != cfg.ntp || strcmp(x.tz, cfg.tz);
  if (strcmp(x.schedule, cfg.schedule))
    schedule.parse(x.schedule);
  if (strcmp(x.outdoorTopic, cfg.outdoorTopic))
    outdoor = Outdoor{};
  if (x.ventEnable != cfg.ventEnable || x.tempCorrection != cfg.tempCorrection)
    vent.reset();
  cfg = x;
  if (k == "setpoint")
    changeMode(Mode::Manual);
  if (timeChange) {
    syncSeen = false;
    cfg.manualTimeOverride = false;
    setenv("TZ", cfg.tz, 1);
    tzset();
    requestNtp = true;
  }
  markDirty();
  return true;
}
void applyCommand(const Command &c) {
  bool ok = apply(c);
  commandResult(ok, ok ? "Przyjęto" : "Błędne dane lub blokada regulatora");
}
void updateOutdoor(uint32_t now, const NetworkInfo &net) {
  Outdoor m;
  while (xQueueReceive(outdoorQueue, &m, 0) == pdTRUE)
    outdoor = m;
  bool old = live.outOk;
  live.outRxAge = outdoor.received ? (now - outdoor.received) / 1000 : 0;
  int64_t age = live.epochTime - outdoor.measured;
  live.outAge = (age >= 0 && age < INT32_MAX) ? (uint32_t)age : 0;
  live.outOk = cfg.external && net.wifi && net.mqtt && outdoor.valid && outdoor.received &&
               now - outdoor.received <= cfg.timeout * SEC && live.timeOk && outdoor.measured > 1700000000 &&
               age >= -120 && age <= (int64_t)cfg.maxAge * 60 && finiteRange(outdoor.temp, -50, 60);
  live.out = live.outOk ? outdoor.temp + cfg.outCorrection : NAN;
  if (old != live.outOk && cfg.external) {
    logDecision(live.outOk ? "Pogoda dostępna" : "Pogoda niedostępna",
                live.outOk ? "Odzyskano aktualny pomiar zewnętrzny" : "Brak aktualnych danych zewnętrznych");
  }
}
void controlTick(uint32_t now) {
  live.mode = cfg.mode;
  auto slot = live.timeOk && cfg.mode == Mode::Normal ? schedule.at(weekdayNow, localMinute) : nullptr;
  live.target = slot ? slot->t : cfg.manual;
  live.hyst = slot ? slot->h : cfg.hysteresis;
  bool valid = live.sensor && now - sensorLastOk < 8000 && finiteRange(live.temp, -25, 65);
  bool off = cfg.mode == Mode::Off;
  bool guard = valid && live.temp <= std::max(12.f, live.target - 3.f);
  if (!valid || off || !cfg.ventEnable)
    vent.reset();
  else {
    if (guard && (vent.active || vent.suspect))
      vent.end(now);
    if (now - lastVentSample >= 10000) {
      lastVentSample = now;
      if (vent.sample(live.temp, live.hum, now, cfg.ventWindow * MINUTE, cfg.ventDrop, !guard, 0))
        logDecision("Wietrzenie", "Wstrzymano CO");
    }
    vent.tick(now, cfg.ventDuration * MINUTE, cfg.ventRecover * MINUTE, guard);
  }
  live.ventSec = vent.remaining(now, cfg.ventDuration * MINUTE);
  live.ventSuspect = vent.suspect;
  live.ventCount = vent.events;
  live.encoderOffPending = encoderOff.active;
  live.encoderOffRemaining = encoderOff.remainingSeconds(now);
  if (live.force > 0 && (!valid || off || vent.active || vent.suspect || now - forceAt >= 10 * MINUTE ||
                         live.temp >= live.target + .5f || live.temp >= 35))
    live.force = 0;
  live.forceSec = live.force > 0 ? (10 * MINUTE - (now - forceAt) + 999) / 1000 : 0;
  uint32_t dt = now - lastStats;
  lastStats = now;
  if (live.relay) {
    relaySecRemainder += dt;
    live.heatingSec += relaySecRemainder / 1000;
    relaySecRemainder %= 1000;
  }
  bool want = rules::demand(live.temp, live.target, live.hyst, live.relay, valid, off,
                            vent.active || (!live.relay && vent.suspect), encoderOff.active, live.force,
                            now - lastOn, cfg.minOn * MINUTE);
  bool on = rules::relayAllowed(want, live.relay, now, lastOff, cfg.minOff * MINUTE, valid && !off);
  live.blockSec = want && !on ? (cfg.minOff * MINUTE - (now - lastOff) + 999) / 1000 : 0;
  live.reg = off                                 ? Reg::Off
             : !valid                            ? Reg::SensorError
             : vent.active                       ? Reg::Vent
             : !slot && cfg.mode == Mode::Normal ? Reg::Failure
                                                 : Reg::Normal;
  const char *msg = off                        ? "Wyłączony"
                    : !valid                   ? "Błąd SHT41"
                    : vent.active              ? "Wietrzenie"
                    : live.force < 0           ? "Blokada ręczna"
                    : live.blockSec            ? "Minimalny postój"
                    : encoderOff.active        ? "Odliczanie OFF"
                    : vent.suspect             ? "Podejrzenie wietrzenia"
                    : live.force > 0           ? "Wymuszenie ON"
                    : live.reg == Reg::Failure ? "Brak czasu • nastawa ręczna"
                    : on                       ? "Ogrzewanie"
                                               : "Oczekiwanie";
  if (strcmp(live.reason, msg)) {
    strcpy(live.reason, msg);
    logDecision("Regulacja", msg);
  }
  relayWrite(on, now);
  const uint32_t limit = uint32_t(on ? cfg.minOn : cfg.minOff) * MINUTE;
  const uint32_t elapsed = now - (on ? lastOn : lastOff);
  live.lockLeft = elapsed < limit ? (limit - elapsed + 999) / 1000 : 0;
  live.relaySince = (now - (on ? lastOn : lastOff)) / 1000;
  if (now - lastMinute >= MINUTE && history) {
    lastMinute = now;
    History h{live.epochTime, live.temp,   live.hum,        live.out,      live.target,  live.hyst,
              now / 1000,     live.cycles, live.heatingSec, live.blockSec, live.ventSec, on,
              cfg.mode,       {}};
    strcpy(h.reason, msg);
    if (xSemaphoreTake(historyMutex, 0)) {
      history[histHead] = h;
      histHead = (histHead + 1) % historyCapacity;
      if (histSize < historyCapacity)
        histSize++;
      xSemaphoreGive(historyMutex);
    }
  }
}
void taskControl(void *) {
  addWdt();
  lastStats = millis();
  lastOff = lastStats;
  lastOn = lastStats;
  lastMinute = lastStats;
  lastSense = lastStats - 2000;
  lastClock = lastStats - 1000;
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(100);
  rtcPresent = rtc.begin(&Wire);
  rtcValid = rtcPresent && !rtc.lostPower();
  for (;;) {
    uint32_t now = millis();
    Command c;
    if (xQueueReceive(commands, &c, 0) == pdTRUE)
      applyCommand(c);
    now = millis();
    encoderTick(now);
    if (now - lastSense >= 2000) {
      lastSense = now;
      readSensor(now);
    }
    if (now - lastClock >= 1000) {
      lastClock = now;
      updateClock(now);
    }
    now = millis();
    NetworkInfo net = getNetwork();
    updateOutdoor(now, net);
    controlTick(now);
    if (dirty && millis() - lastSave >= (live.saved ? 1200 : 30000))
      saveSettings();
    if (now - lastSnapshot >= 250) {
      lastSnapshot = now;
      setSnapshot();
    }
    feed();
    vTaskDelay(pdMS_TO_TICKS(30));
  }
}
// --------------------- Interfejs LCD (tylko rdzeń 0) ---------------------
// Własne, małe glify 5x8: polskie znaki, bez zewnętrznych plików czcionek.
struct PlGlyph {
  uint16_t code;
  uint8_t row[8];
};
constexpr PlGlyph glyphs[] = {
    {0x104, {14, 17, 17, 31, 17, 17, 2, 1}},  {0x105, {0, 0, 14, 1, 15, 17, 15, 2}},
    {0x106, {2, 4, 14, 17, 16, 16, 17, 14}},  {0x107, {2, 4, 14, 16, 16, 16, 14, 0}},
    {0x118, {31, 16, 16, 30, 16, 16, 31, 2}}, {0x119, {0, 0, 14, 17, 31, 16, 14, 2}},
    {0x141, {16, 16, 18, 28, 16, 16, 31, 0}}, {0x142, {8, 8, 10, 12, 8, 8, 4, 0}},
    {0x143, {2, 4, 17, 25, 21, 19, 17, 17}},  {0x144, {2, 4, 22, 25, 17, 17, 17, 0}},
    {0xd3, {2, 4, 14, 17, 17, 17, 17, 14}},   {0xf3, {2, 4, 14, 17, 17, 17, 14, 0}},
    {0x15a, {2, 4, 15, 16, 14, 1, 1, 30}},    {0x15b, {2, 4, 15, 16, 14, 1, 30, 0}},
    {0x179, {2, 4, 31, 2, 4, 8, 16, 31}},     {0x17a, {2, 4, 31, 2, 4, 8, 31, 0}},
    {0x17b, {4, 0, 31, 2, 4, 8, 16, 31}},     {0x17c, {4, 0, 31, 2, 4, 8, 31, 0}},
    {0xb0, {6, 9, 9, 6, 0, 0, 0, 0}},         {0x2014, {0, 0, 0, 31, 0, 0, 0, 0}},
    {0x2212, {0, 0, 0, 14, 0, 0, 0, 0}}};
uint16_t col(int r, int g, int b) { return tft.color565(r, g, b); }
uint16_t nextCode(const char *&p) {
  uint8_t a = *p++;
  if (a < 128)
    return a;
  if ((a & 0xe0) == 0xc0 && *p) {
    uint8_t b = *p++;
    return ((a & 31) << 6) | (b & 63);
  }
  if ((a & 0xf0) == 0xe0 && p[0] && p[1]) {
    uint8_t b = *p++, c = *p++;
    return ((a & 15) << 12) | ((b & 63) << 6) | (c & 63);
  }
  while ((*p & 0xc0) == 0x80)
    ++p;
  return '?';
}
int textWidth(const String &s, int scale) {
  const char *p = s.c_str();
  int n = 0;
  while (*p) {
    nextCode(p);
    n++;
  }
  return n * 6 * scale;
}
void pl(GFXcanvas16 &c, int x, int y, const String &s, uint16_t color, int scale = 1, int maxX = 320) {
  const char *p = s.c_str();
  while (*p && x + 6 * scale <= maxX) {
    uint16_t cp = nextCode(p);
    bool custom = false;
    for (const auto &g : glyphs)
      if (g.code == cp) {
        for (int a = 0; a < 8; a++)
          for (int b = 0; b < 5; b++)
            if (g.row[a] & (1 << (4 - b)))
              c.fillRect(x + b * scale, y + a * scale, scale, scale, color);
        custom = true;
        break;
      }
    if (!custom)
      c.drawChar(x, y, cp < 128 ? (unsigned char)cp : '?', color, color, scale);
    x += 6 * scale;
  }
}
void right(GFXcanvas16 &c, int x, int y, const String &s, uint16_t color, int size = 1) {
  pl(c, std::max(0, x - textWidth(s, size)), y, s, color, size, x + 1);
}
void renderLCD(const Snapshot &s, const NetworkInfo &n) {
  if (!canvas)
    return;
  GFXcanvas16 &c = *canvas;
  const uint16_t white = col(240, 245, 249), muted = col(151, 168, 181), panel = col(18, 26, 34),
                 line = col(39, 51, 60), green = col(92, 218, 180), blue = col(132, 188, 231),
                 orange = col(255, 172, 90), red = col(245, 103, 103), yellow = col(228, 186, 85);
  uint32_t now = millis();
  c.fillScreen(col(7, 11, 15));
  if (s.menu.page) {
    if (s.menu.page == 1) {
    pl(c, 9, 7, "INFORMACJE", white, 2);
    right(c, 311, 9, "SERWIS", muted);
    c.drawFastHLine(8, 27, 304, line);
    pl(c, 10, 33, n.wifi ? "ADRES IP - WI-FI" : n.ap ? "ADRES IP - HOTSPOT" : "ADRES IP - BRAK", muted);
    pl(c, 10, 49, n.ip, white, 2);
    c.drawFastHLine(8, 69, 304, line);
    pl(c, 10, 76, "Sieć", muted);
    right(c, 309, 76, n.ssid, white);
    pl(c, 10, 90, "Sygnał", muted);
    right(c, 309, 90,
          n.wifi ? String(n.rssi) + " dBm"
          : n.ap ? String("Punkt dostępowy")
                 : String("Brak połączenia"),
          blue);
    pl(c, 10, 104, "Home Assistant", muted);
    right(c, 309, 104, n.haOnline ? "Połączono" : "Brak sygnału", n.haOnline ? green : yellow);
    pl(c, 10, 118, n.ap ? "Hasło hotspotu" : "MQTT", muted);
    right(c, 309, 118, n.ap ? String(n.password) : String(n.mqtt ? "OK" : "Brak"), white);
    pl(c, 10, 132, "Data i godzina", muted);
    right(c, 309, 132,
          s.timeOk ? String(s.dateTime).substring(0, 10) + " " + s.clock : String("Nieustawiony"), white);
    } else {
      auto &m = s.menu;
      pl(c, 9, 7, m.page == 2 ? "OGRZEWANIE" : m.page == 3 ? "CELSYNIQ" : "RESET", white, 2);
      c.drawFastHLine(8, 27, 304, line);
      if (m.page == 2) {
        auto row = [&](int y, const char *label, String value, uint16_t color) {
          pl(c, 10, y, label, muted, 2);
          right(c, 310, y, value, color, 2);
        };
        char buf[24];
        snprintf(buf, sizeof buf, "%02lu:%02lu", (unsigned long)s.lockLeft/60, (unsigned long)s.lockLeft%60);
        row(34, "Blokada", buf, s.lockLeft ? yellow : green);
        row(56, "Przekaźnik", s.relay ? "ON" : "OFF", s.relay ? orange : blue);
        String h(s.hyst, 1); h.replace('.', ',');
        row(78, "Histereza", h + "°C", white);
        snprintf(buf, sizeof buf, "%luh %02lumin", (unsigned long)s.heatingSec/3600, (unsigned long)s.heatingSec/60%60);
        row(100, "Dziś grzanie", buf, white);
        row(122, "Dziś załączeń", String(s.cycles), white);
      } else if (m.page == 3) {
        right(c, 310, 10, CELSYNIQ_VERSION, blue);
        pl(c, 12, 39, "TWÓRCA", muted);
        pl(c, 12, 57, "subribe@gmail.com", white, 2);
        c.drawCircle(23, 108, 12, green);
        pl(c, 18, 101, "C", green, 2);
        pl(c, 47, 101, "GPL-3.0-or-later", green, 2);
      } else {
        const bool wifi = m.choice == Service::Wifi;
        auto button = [&](int x, int y, int w, const char *label, bool active, uint16_t color) {
          c.fillRoundRect(x,y,w,35,6,active ? color : panel);
          pl(c,x+10,y+10,label,active ? panel : white,2);
        };
        if (m.confirm) {
          pl(c, 11, 40, wifi ? "Usunąć dane Wi-Fi?" : "Przywrócić ustawienia", white, 2);
          pl(c, 11, 64, wifi ? "Uruchomi się hotspot." : "fabryczne?", wifi ? muted : red, wifi ? 1 : 2);
          button(10,95,144,"NIE",!m.yes,green);
          button(166,95,144,"TAK",m.yes,red);
        } else {
          button(10,37,300,"Reset Wi-Fi",wifi,blue);
          button(10,82,300,"Ustawienia fabryczne",m.choice==Service::Factory,red);
          pl(c, 11, 129, "Obróć, aby wybrać", muted);
        }
      }
    }
    c.drawFastHLine(8,146,304,line);
    pl(c,10,153,s.menu.choice == Service::None ? "Klik: dalej   2 s: wyjście" : "Klik: wybierz   2 s: wyjście",muted);
    right(c,310,153,String(s.menu.page)+"/4",blue);
  } else {
    static uint16_t *bg=[](){
      auto b=(uint16_t*)heap_caps_malloc(320*170*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
      if(b) lcd::Display::background(b);
      return b;
    }();
    lcd::Display display{c.getBuffer()};
    display.render(bg,now,s.sensor?s.temp:NAN,s.target,s.hyst,s.outOk?s.out:NAN,
       s.relay,s.mode==Mode::Manual,s.mode==Mode::Off,s.reg==Reg::Vent,n.wifi,n.haOnline,s.encoderOffPending);
  }
  tft.drawRGBBitmap(0, 0, c.getBuffer(), 320, 170);
}
void taskUI(void *) {
  addWdt();
  SPI.begin(PIN_SCK, -1, PIN_MOSI, PIN_CS);
  tft.init(170, 320);
  tft.setRotation(3);
  tft.invertDisplay(true);
  tft.setSPISpeed(40000000);
  tft.fillScreen(ST77XX_BLACK);
  canvas = new GFXcanvas16(320, 170);
  if (!canvas || !canvas->getBuffer()) {
    delete canvas;
    Serial.println("Brak bufora LCD; sterowanie działa niezależnie.");
    canvas = nullptr;
  }
  bool pwm = ledcAttach(PIN_BL, 25000, 8);
  if (!pwm) {
    pinMode(PIN_BL, OUTPUT);
    digitalWrite(PIN_BL, HIGH);
  }
  int bright = -1;
  insight::Display display41;
  for (;;) {
    Snapshot s = getSnapshot();
    s.temp = display41.read(s.sensor ? s.temp : NAN, millis());
    NetworkInfo n = getNetwork();
    bool standby = s.cfg.standbyMinutes > 0 &&
                   (millis() - uiActivityAt.load()) >= (uint32_t)s.cfg.standbyMinutes * MINUTE;
    int target = standby ? s.cfg.standbyBrightness : s.cfg.brightness;
    if (bright != target) {
      bright = target;
      if (pwm)
        ledcWrite(PIN_BL, bright * 255 / 100);
      else
        digitalWrite(PIN_BL, bright ? HIGH : LOW);
    }
    renderLCD(s, n);
    feed();
    vTaskDelay(pdMS_TO_TICKS(160));
  }
}
// --------------------- Sieć, WebGUI, MQTT (rdzeń 0) ---------------------
struct NetworkConfig {
  String name, ssid, pass, host, user, mqttPass, prefix, admin;
  uint16_t port = 1883;
  bool discovery = true;
};
NetworkConfig nc;
Preferences netPrefs;
WebServer http(80);
WiFiClient tcp;
PubSubClient mqtt(tcp);
NetworkInfo ni;
String subscribedOutdoor, csrfToken, haHeartbeatTopic;
uint32_t wifiStarted = 0, wifiTry = 0, connectedSince = 0, lastMqttTry = 0, lastPublish = 0, restartAt = 0,
         lastHaHeartbeat = 0;
bool wasWifi = false, wasMqtt = false, ap = false, mdns = false, networkChanged = false,
     mqttConfigChanged = false, discoveryPending = false, haOnline = false;
String uid() { return String("esp32s3_thermostat_") + suffix + "_v2alpha1"; }
String base() { return nc.prefix + "/esp32s3_thermostat_" + suffix + "/v2alpha1"; }
String apName() { return String("CELSYNIQ-") + suffix; }
String randomHex() {
  char b[17];
  snprintf(b, sizeof(b), "%08lX%08lX", (unsigned long)esp_random(), (unsigned long)esp_random());
  return b;
}
void saveNet() {
  netPrefs.putString("name", nc.name);
  netPrefs.putString("ssid", nc.ssid);
  netPrefs.putString("pass", nc.pass);
  netPrefs.putString("host", nc.host);
  netPrefs.putString("user", nc.user);
  netPrefs.putString("mqttPass", nc.mqttPass);
  netPrefs.putString("prefix", nc.prefix);
  netPrefs.putString("admin", nc.admin);
  netPrefs.putUShort("port", nc.port);
  netPrefs.putBool("discovery", nc.discovery);
  netPrefs.putBool("init", true);
}
void loadNet() {
  netPrefs.begin("celsyniqNet2", false);
  nc.name = String("CELSYNIQ-") + suffix;
  nc.prefix = "home/thermostat";
  if (!netPrefs.getBool("init", false)) {
    Preferences old;
    if (old.begin("thermostat", true)) {
      nc.name = old.getString("devName", nc.name);
      nc.ssid = old.getString("wifiSsid", "");
      nc.pass = old.getString("wifiPass", "");
      nc.host = old.getString("mqttHost", "");
      nc.user = old.getString("mqttUser", "");
      nc.mqttPass = old.getString("mqttPass", "");
      nc.prefix = old.getString("mqttPrefix", nc.prefix);
      nc.port = old.getUShort("mqttPort", 1883);
      nc.discovery = old.getBool("mqttDisc", true);
      old.end();
    }
    nc.admin = randomHex().substring(0, 12);
    saveNet();
  } else {
    nc.name = netPrefs.getString("name", nc.name);
    nc.ssid = netPrefs.getString("ssid", "");
    nc.pass = netPrefs.getString("pass", "");
    nc.host = netPrefs.getString("host", "");
    nc.user = netPrefs.getString("user", "");
    nc.mqttPass = netPrefs.getString("mqttPass", "");
    nc.prefix = netPrefs.getString("prefix", nc.prefix);
    nc.port = netPrefs.getUShort("port", 1883);
    nc.discovery = netPrefs.getBool("discovery", true);
    nc.admin = netPrefs.getString("admin", "");
    if (nc.admin.length() < 8) {
      nc.admin = randomHex().substring(0, 12);
      saveNet();
    }
  }
  if (nc.name.endsWith(" (test 2.0)")) {
    nc.name.remove(nc.name.length() - 11);
    netPrefs.putString("name", nc.name);
  }
  if (!nc.name.length() || nc.name == String("CELSYNIQ-")+suffix){
    nc.name="CELSYNIQ CLASSIC";
    netPrefs.putString("name",nc.name);
  }
  if (!validTopic(nc.prefix))
    nc.prefix = "home/thermostat";
  csrfToken = randomHex();
  haHeartbeatTopic = base() + "/ha/heartbeat";
}
void fillInfo() {
  ni.wifi = WiFi.status() == WL_CONNECTED;
  ni.ap = ap;
  ni.mqtt = mqtt.connected();
  ni.haOnline = haOnline && lastHaHeartbeat && millis() - lastHaHeartbeat < 90000;
  ni.rssi = ni.wifi ? WiFi.RSSI() : 0;
  copyText(ni.ip, sizeof(ni.ip),
           ni.wifi ? WiFi.localIP().toString()
           : ap    ? WiFi.softAPIP().toString()
                   : String("—"));
  copyText(ni.ssid, sizeof(ni.ssid), ni.wifi ? WiFi.SSID() : ap ? apName() : String("Łączenie…"));
  copyText(ni.password, sizeof(ni.password), nc.admin);
  copyText(ni.base, sizeof(ni.base), base());
  setNetwork(ni);
}
void disconnectMqtt() {
  if (mqtt.connected()) {
    mqtt.publish((base() + "/availability").c_str(), "offline", true);
    mqtt.disconnect();
  }
  haOnline = false;
  lastHaHeartbeat = 0;
  subscribedOutdoor = "";
  Outdoor o;
  xQueueOverwrite(outdoorQueue, &o);
}
void startWifi() {
  disconnectMqtt();
  if (mdns) {
    MDNS.end();
    mdns = false;
  }
  WiFi.persistent(false);
  ap = false;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  WiFi.disconnect(false, false);
  wasWifi = false;
  if (nc.ssid.length())
    WiFi.begin(nc.ssid.c_str(), nc.pass.c_str());
  wifiStarted = wifiTry = millis();
  connectedSince = 0;
}
void startAP() {
  if (ap)
    return;
  WiFi.mode(WIFI_AP_STA);
  ap = WiFi.softAP(apName().c_str(), nc.admin.c_str());
}
void wifiTick(uint32_t now, const Snapshot &s) {
  if (networkChanged) {
    networkChanged = false;
    startWifi();
  }
  if (wifiReset.exchange(false)) {
    nc.ssid = "";
    nc.pass = "";
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, true);
    saveNet();
    Preferences legacy;
    if (legacy.begin("thermostat", false)) {
      legacy.remove("wifiSsid");
      legacy.remove("wifiPass");
      legacy.end();
    }
    startWifi();
  }
  bool ok = WiFi.status() == WL_CONNECTED;
  if (ok) {
    if (!wasWifi) {
      connectedSince = now;
      String host = String("celsyniq-") + suffix;
      host.toLowerCase();
      mdns = MDNS.begin(host.c_str());
      if (mdns)
        MDNS.addService("http", "tcp", 80);
      if (s.cfg.ntp)
        configTzTime(s.cfg.tz, "pool.ntp.org", "time.cloudflare.com");
    }
    if (ap && connectedSince && now - connectedSince >= 30000) {
      WiFi.softAPdisconnect(true);
      ap = false;
    }
  } else {
    if (wasWifi) {
      ni.wifiDrops++;
      wifiStarted = now;
      disconnectMqtt();
      if (mdns) {
        MDNS.end();
        mdns = false;
      }
    }
    if (!nc.ssid.length() || now - wifiStarted >= 20000)
      startAP();
    if (nc.ssid.length() && now - wifiTry >= 60000) {
      wifiTry = now;
      WiFi.begin(nc.ssid.c_str(), nc.pass.c_str());
    }
  }
  if (ok && s.cfg.ntp && requestNtp.exchange(false))
    configTzTime(s.cfg.tz, "pool.ntp.org", "time.cloudflare.com");
  if (haOnline && lastHaHeartbeat && now - lastHaHeartbeat >= 90000)
    haOnline = false;
  wasWifi = ok;
}
bool parseDecisionLine(const String &line, DecisionEvent &event) {
  long long epoch = 0;
  unsigned uptime = 0;
  char action[32] = {}, reason[128] = {};
  if (sscanf(line.c_str(), "%lld;%u;%31[^;];%127[^\r\n]", &epoch, &uptime, action, reason) < 3)
    return false;
  event.epoch = epoch;
  event.uptime = uptime;
  snprintf(event.action, sizeof(event.action), "%s", action);
  snprintf(event.reason, sizeof(event.reason), "%s", reason);
  return true;
}
void pruneDecisionLog() {
  if (!decisionFsReady)
    return;
  File src = LittleFS.open("/decisions.log", FILE_READ);
  if (!src) {
    decisionLogBytes = 0;
    decisionLogEvents = 0;
    return;
  }
  const size_t size = src.size();
  if (size > DECISION_LOG_MAX_BYTES) {
    // Zostaw 75% najnowszych wpisów. Zmiana nazwy dopiero po udanym zapisie.
    if (src.seek(size - 3 * DECISION_LOG_MAX_BYTES / 4, SeekSet)) {
      while (src.available() && src.read() != '\n') {
      }
      size_t remaining = size - src.position();
      File tmp = LittleFS.open("/decisions.tmp", FILE_WRITE);
      if (tmp) {
        uint8_t buf[512];
        while (remaining) {
          size_t n = src.read(buf, std::min(remaining, sizeof(buf)));
          if (!n || tmp.write(buf, n) != n)
            break;
          remaining -= n;
          feed();
        }
        tmp.flush();
        tmp.close();
        src.close();
        if (!remaining)
          LittleFS.rename("/decisions.tmp", "/decisions.log");
      }
    }
  }
  src.close();
  File finalFile = LittleFS.open("/decisions.log", FILE_READ);
  decisionLogBytes = finalFile ? finalFile.size() : 0;
  decisionLogEvents = 0;
  if (finalFile) {
    while (finalFile.available()) {
      String line = finalFile.readStringUntil('\n');
      DecisionEvent e{};
      if (parseDecisionLine(line, e))
        decisionLogEvents++;
    }
    finalFile.close();
  }
  lastDecisionPrune = millis();
}
void flushDecisionQueue() {
  if (!decisionQueue)
    return;
  DecisionEvent e{};
  bool wrote = false;
  uint32_t wroteCount = 0;
  while (xQueueReceive(decisionQueue, &e, 0) == pdTRUE) {
    if (decisionFsReady) {
      char line[220];
      for (char &c : e.action)
        if (c == ';' || c == '\n' || c == '\r')
          c = ' ';
      for (char &c : e.reason)
        if (c == ';' || c == '\n' || c == '\r')
          c = ' ';
      int n = snprintf(line, sizeof(line), "%lld;%lu;%s;%s\n", (long long)e.epoch, (unsigned long)e.uptime,
                       e.action, e.reason);
      if (n > 0) {
        File f = LittleFS.open("/decisions.log", FILE_APPEND);
        if (f) {
          f.write((const uint8_t *)line, std::min((size_t)n, sizeof(line) - 1));
          f.close();
          wrote = true;
          wroteCount++;
        }
      }
    }
  }
  if (decisionFsReady && (wrote || millis() - lastDecisionPrune > 6UL * 60UL * MINUTE)) {
    File f = LittleFS.open("/decisions.log", FILE_READ);
    size_t size = f ? f.size() : 0;
    if (f)
      f.close();
    if (wrote && size <= DECISION_LOG_MAX_BYTES) {
      decisionLogBytes = size;
      decisionLogEvents += wroteCount;
    } else
      pruneDecisionLog();
  }
}
String decisionsJson() {
  constexpr uint16_t LIMIT = 250;
  DecisionEvent *copy =
      (DecisionEvent *)heap_caps_malloc(sizeof(DecisionEvent) * LIMIT, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!copy)
    copy = (DecisionEvent *)malloc(sizeof(DecisionEvent) * LIMIT);
  if (!copy)
    return "{\"events\":[]}";
  uint16_t count = 0;
  if (decisionFsReady) {
    File f = LittleFS.open("/decisions.log", FILE_READ);
    if (f) {
      while (f.available()) {
        String line = f.readStringUntil('\n');
        DecisionEvent e{};
        if (parseDecisionLine(line, e)) {
          copy[count % LIMIT] = e;
          if (count < LIMIT)
            count++;
          else
            count = (uint16_t)(count + 1);
        }
        feed();
      }
      f.close();
    }
  }
  if (!decisionFsReady) {
    uint16_t n = 0, head = 0;
    portENTER_CRITICAL(&decisionMux);
    n = decisionCount;
    head = decisionHead;
    for (uint16_t i = 0; i < n; i++)
      copy[i] = decisionLog[(head + DECISION_LOG_LEN - n + i) % DECISION_LOG_LEN];
    portEXIT_CRITICAL(&decisionMux);
    count = std::min<uint16_t>(n, LIMIT);
  }
  JsonDocument j;
  JsonArray a = j["events"].to<JsonArray>();
  uint16_t start = count > LIMIT ? count % LIMIT : 0;
  uint16_t n = count > LIMIT ? LIMIT : count;
  for (uint16_t i = 0; i < n; i++) {
    DecisionEvent &e = copy[(start + n - 1 - i) % LIMIT];
    JsonObject o = a.add<JsonObject>();
    o["epoch"] = e.epoch;
    o["uptime"] = e.uptime;
    o["action"] = e.action;
    o["reason"] = e.reason;
  }
  free(copy);
  String out;
  serializeJson(j, out);
  return out;
}
bool publish(const String &t, const String &v, bool retain = true) {
  return mqtt.connected() && mqtt.publish(t.c_str(), v.c_str(), retain);
}
void commonDiscovery(JsonDocument &j, const String &key, const char *name) {
  j["name"] = name;
  j["unique_id"] = uid() + "_" + key;
  j["availability_topic"] = base() + "/availability";
  j["payload_available"] = "online";
  j["payload_not_available"] = "offline";
  JsonObject d = j["device"].to<JsonObject>();
  d["identifiers"].to<JsonArray>().add(uid());
  d["name"] = nc.name;
  d["manufacturer"] = "CELSYNIQ";
  d["model"] = "ESP32-S3 N16R8";
  d["sw_version"] = CELSYNIQ_VERSION;
  d["serial_number"] = suffix;
}
void discoverySend(const char *type, const String &key, JsonDocument &j) {
  String p;
  if (nc.discovery)
    serializeJson(j, p);
  publish(String("homeassistant/") + type + "/" + uid() + "_" + key + "/config", p);
  feed();
}
String jsonString(JsonDocument &j) {
  String out;
  serializeJson(j, out);
  return out;
}
struct Health {
  float cpu[2] = {NAN, NAN};
  uint32_t idle[2] = {}, stamp = 0, heapStamp = 0, base = 0;
  int declines = 0;
  void sample(uint32_t now) {
    if (now - stamp < 10000)
      return;
#if configGENERATE_RUN_TIME_STATS && configUSE_TRACE_FACILITY
    for (int i = 0; i < 2; i++) {
      TaskStatus_t t{};
      vTaskGetInfo(xTaskGetIdleTaskHandleForCore(i), &t, pdFALSE, eInvalid);
      uint32_t ticks = t.ulRunTimeCounter;
      if (stamp)
        cpu[i] = std::clamp(100.f - (ticks - idle[i]) * .1f / (now - stamp), 0.f, 100.f);
      idle[i] = ticks;
    }
#endif
    stamp = now;
    if (now - heapStamp >= 600000) {
      uint32_t free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      declines = base > free + 1024 ? std::min(6, declines + 1) : std::max(0, declines - 1);
      heapStamp = now;
      base = free;
    }
  }
} health;
String stateJson(const Snapshot &s) {
  JsonDocument j;
  settingsDoc(j, s.cfg);
  j.remove("schedule");
  j["version"] = CELSYNIQ_VERSION;
  j["mode"] = modeName(s.mode);
  j["temperature"] = roundf(s.temp*10)/10;
  j["humidity"] = roundf(s.hum*10)/10;
  j["outdoor"] = roundf(s.out*10)/10;
  j["measured"] = s.outOk ? s.epochTime - s.outAge : 0;
  j["outAge"] = s.outAge;
  j["received"] = s.outRxAge;
  j["target"] = s.target;
  j["activeHysteresis"] = s.hyst;
  j["relay"] = s.relay;
  j["force"] = s.force > 0 ? "ON" : s.force < 0 ? "OFF" : "AUTO";
  j["forceSec"] = s.forceSec;
  j["cycles"] = s.cycles;
  j["heatingSec"] = s.heatingSec;
  j["reason"] = s.reason;
  j["clock"] = s.dateTime;
  j["rtc"] = s.rtc;
  j["sensor"] = s.sensor;
  j["errors"] = s.sensorErrors;
  j["postoj"] = s.blockSec;
  j["vent"] = s.ventSec;
  j["suspect"] = s.ventSuspect;
  j["events"] = s.ventCount;
  j["pending"] = s.encoderOffRemaining;
  j["wifi"] = ni.wifi;
  j["mqtt"] = mqtt.connected();
  j["ha"] = ni.haOnline;
  j["rssi"] = ni.rssi;
  j["ip"] = ni.ip;
  j["base"] = base();
  j["wifiDrops"] = ni.wifiDrops;
  j["mqttDrops"] = ni.mqttDrops;
  j["heap"] = ESP.getFreeHeap();
  j["psram"] = ESP.getFreePsram();
  j["minHeap"] = ESP.getMinFreeHeap();
  j["maxBlock"] = ESP.getMaxAllocHeap();
  j["minPS"] = ESP.getMinFreePsram();
  j["cpu0"] = health.cpu[0];
  j["cpu1"] = health.cpu[1];
  j["decline"] = health.declines >= 4;
  j["relaySince"] = s.relaySince;
  j["uptime"] = millis() / 1000;
  j["boots"] = bootCount;
  j["reset"] = int(esp_reset_reason());
  j["wdt"] = watchdogConfigured.load();
  j["log"] = decisionLogBytes;
  j["fs"] = decisionFsReady;
  j["ntpSynced"] = s.cfg.ntp && syncSeen.load();
  j["saved"] = s.saved;
  j["sequence"] = s.commandSeq;
  j["ok"] = s.commandOk;
  j["message"] = s.commandMsg;
  return jsonString(j);
}
void discoveryAll() {
  if (!mqtt.connected())
    return;
  JsonDocument j;
  commonDiscovery(j, "mode", "Tryb pracy");
  j["state_topic"] = base() + "/state";
  j["value_template"] = "{{ value_json.mode }}";
  j["command_topic"] = base() + "/mode/set";
  j["retain"] = false;
  auto options = j["options"].to<JsonArray>();
  options.add("Harmonogram");
  options.add("Manualny");
  options.add("OFF");
  discoverySend("select", "mode", j);
  j.clear();
  commonDiscovery(j, "climate", "Termostat");
  j["current_temperature_topic"] = base() + "/temperature/state";
  j["current_humidity_topic"] = base() + "/humidity/state";
  j["temperature_state_topic"] = base() + "/setpoint/state";
  j["temperature_command_topic"] = base() + "/setpoint/set";
  j["mode_state_topic"] = base() + "/mode/state";
  j["mode_command_topic"] = base() + "/mode/set";
  j["action_topic"] = base() + "/action/state";
  j["temperature_unit"] = "C";
  j["min_temp"] = 5;
  j["max_temp"] = 35;
  j["temp_step"] = 0.1;
  j["retain"] = false;
  auto modes = j["modes"].to<JsonArray>();
  modes.add("auto");
  modes.add("heat");
  modes.add("off");
  discoverySend("climate", "climate", j);

  auto entity = [&](const char *type, const char *key, const char *name, const char *unit,
                    const Field *field = nullptr) {
    j.clear();
    commonDiscovery(j, key, name);
    if (!strcmp(key,"temperature")||!strcmp(key,"humidity")||!strcmp(key,"outdoor"))
      j["suggested_display_precision"]=1;
    if (strcmp(type, "button")) {
      j["state_topic"] = base() + "/state";
      j["value_template"] = String("{{ value_json.") + key + " }}";
      if (*unit)
        j["unit_of_measurement"] = unit;
    }
    if (!strcmp(type, "binary_sensor") || !strcmp(type, "switch"))
      j["value_template"] = String("{{ 'ON' if value_json.") + key + " else 'OFF' }}";
    if (field || !strcmp(type, "button") || !strcmp(type, "select"))
      j["command_topic"] =
          base() + "/" + (String(key) == "force" ? String("relay_override") : String(key)) + "/set";
    if (!strcmp(type, "button"))
      j["payload_press"] = "ON";
    if (!strcmp(type, "select")) {
      auto opts = j["options"].to<JsonArray>();
      opts.add("AUTO");
      opts.add("ON");
      opts.add("OFF");
    }
    if (field && field->step) {
      j["min"] = field->lo;
      j["max"] = field->hi;
      j["step"] = field->step;
      j["mode"] = "box";
    }
    discoverySend(type, key, j);
  };
  for (auto &f : fields)
    entity(f.step ? "number" : "switch", f.key, f.label, "", &f);
  entity("select", "force", "Wymuszenie", "");
  entity("button", "cancelVent", "Anuluj wietrzenie", "");
  entity("button", "syncTime", "Synchronizuj NTP", "");
  entity("button", "restart", "Restart w OFF", "");
  entity("sensor", "temperature", "Temperatura", "°C");
  entity("sensor", "humidity", "Wilgotność", "%");
  entity("sensor", "outdoor", "Na zewnątrz", "°C");
  entity("sensor", "cycles", "Cykle", "");
  entity("sensor", "heatingSec", "Czas grzania", "s");
  entity("sensor", "vent", "Wietrzenie", "s");
  entity("sensor", "postoj", "Blokada", "s");
  entity("sensor", "reason", "Stan regulacji", "");
  entity("sensor", "rssi", "Wi-Fi", "dBm");
  entity("sensor", "errors", "Błędy pomiaru", "");
  entity("sensor", "uptime", "Praca", "s");
  entity("binary_sensor", "relay", "Żądanie CO", "");
  entity("binary_sensor", "sensor", "Czujnik sprawny", "");
  entity("binary_sensor", "rtc", "Zegar RTC", "");
}
bool enqueue(const String &k, const String &v) {
  if (k.length() >= sizeof(Command::key) || v.length() >= sizeof(Command::value))
    return false;
  Command c{};
  copyText(c.key, sizeof(c.key), k);
  copyText(c.value, sizeof(c.value), v);
  if (k == "mode" && v.equalsIgnoreCase("off")) {
    xQueueReset(commands);
    return xQueueSendToFront(commands, &c, 0) == pdTRUE;
  }
  return xQueueSend(commands, &c, 0) == pdTRUE;
}
void mqttCallback(char *topic, uint8_t *payload, unsigned int length) {
  String t(topic);
  if (length >= SCHED_LEN + 256)
    return;
  String payloadText;
  payloadText.reserve(length + 1);
  for (unsigned int i = 0; i < length; i++)
    payloadText += (char)payload[i];
  payloadText.trim();
  if (t == "homeassistant/status") {
    if (payloadText.equalsIgnoreCase("online"))
      discoveryPending = true;
    else {
      haOnline = false;
      lastHaHeartbeat = 0;
    }
    return;
  }
  if (t == haHeartbeatTopic) {
    haOnline = payloadText.equalsIgnoreCase("online");
    if (haOnline)
      lastHaHeartbeat = millis();
    return;
  }

  if (t == subscribedOutdoor) {
    Outdoor o;
    o.received = millis();
    JsonDocument j;
    if (!deserializeJson(j, payloadText) && j["temperature"].is<float>() && j["measured_at"].is<int64_t>()) {
      o.temp = j["temperature"];
      o.measured = j["measured_at"];
      o.valid = j["valid"] | true;
    }
    xQueueOverwrite(outdoorQueue, &o);
    return;
  }
  String prefix = base() + "/";
  if (!t.startsWith(prefix) || !t.endsWith("/set"))
    return;
  String key = t.substring(prefix.length(), t.length() - 4), v = payloadText;
  if (key == "settings" || key == "restore")
    return;
  if (key == "ha_discovery") {
    discoveryPending = true;
    return;
  }
  if (key == "restart" && v == "ON") {
    if (getSnapshot().mode == Mode::Off)
      restartAt = millis() + 2000;
    return;
  }
  if (key == "deviceName") {
    if (v.length() && v.length() <= 48) {
      nc.name = v;
      if (nc.name.endsWith(" (test 2.0)"))
        nc.name.remove(nc.name.length() - 11);
      saveNet();
      discoveryPending = true;
      mqttConfigChanged = true;
    }
    return;
  }
  if (key == "wifiSsid") {
    if (v.length() <= 32) {
      nc.ssid = v;
      saveNet();
      networkChanged = true;
    }
    return;
  }
  if (key == "mqttHost") {
    if (v.length() <= 120) {
      nc.host = v;
      saveNet();
      mqttConfigChanged = true;
    }
    return;
  }
  if (key == "mqttPort") {
    float n = 0;
    if (strictFloat(v, n) && n >= 1 && n <= 65535) {
      nc.port = (uint16_t)n;
      saveNet();
      mqttConfigChanged = true;
    }
    return;
  }
  if (key == "mqttUser") {
    if (v.length() <= 80) {
      nc.user = v;
      saveNet();
      mqttConfigChanged = true;
    }
    return;
  }
  if (key == "mqttPrefix") {
    if (validTopic(v) && v.length() <= 100) {
      nc.prefix = v;
      saveNet();
      mqttConfigChanged = true;
      discoveryPending = true;
    }
    return;
  }
  if (key == "mqttDiscovery") {
    bool b = false;
    if (parseBool(v, b)) {
      nc.discovery = b;
      saveNet();
      mqttConfigChanged = true;
      discoveryPending = true;
    }
    return;
  }
  enqueue(key, v);
}
void mqttTick(uint32_t now, const Snapshot &s) {
  if (WiFi.status() != WL_CONNECTED || !nc.host.length()) {
    if (mqtt.connected())
      disconnectMqtt();
    return;
  }
  if (!mqtt.connected()) {
    haOnline = false;
    lastHaHeartbeat = 0;
    if (now - lastMqttTry < 5000)
      return;
    lastMqttTry = now;
    mqtt.setServer(nc.host.c_str(), nc.port);
    String lwt = base() + "/availability";
    bool ok = nc.user.length() ? mqtt.connect(uid().c_str(), nc.user.c_str(), nc.mqttPass.c_str(),
                                              lwt.c_str(), 1, true, "offline")
                               : mqtt.connect(uid().c_str(), lwt.c_str(), 1, true, "offline");
    if (!ok) {
      haOnline = false;
      return;
    }
    mqtt.subscribe((base() + "/+/set").c_str(), 1);
    mqtt.subscribe("homeassistant/status", 1);
    haHeartbeatTopic = base() + "/ha/heartbeat";
    mqtt.subscribe(haHeartbeatTopic.c_str(), 1);
    subscribedOutdoor = s.cfg.outdoorTopic;
    mqtt.subscribe(subscribedOutdoor.c_str(), 1);
    publish(lwt, "online");
    discoveryPending = true;
    lastPublish = 0;
  }
  if (subscribedOutdoor != s.cfg.outdoorTopic) {
    mqtt.unsubscribe(subscribedOutdoor.c_str());
    subscribedOutdoor = s.cfg.outdoorTopic;
    mqtt.subscribe(subscribedOutdoor.c_str(), 1);
    Outdoor o;
    xQueueOverwrite(outdoorQueue, &o);
  }
  mqtt.loop();
  if (discoveryPending) {
    discoveryPending = false;
    discoveryAll();
    lastPublish = 0;
  }
  static bool prevSensor = false, prevOut = false, prevRelay = false, prevOffPending = false;
  static Mode prevMode = Mode::Off;
  static uint32_t prevCmd = 0;
  static Reg prevReg = Reg::Off;
  static uint8_t prevOffBucket = 255;
  uint32_t period = s.cfg.telemetry == 0 ? 30000 : s.cfg.telemetry == 1 ? 15000 : 10000;
  uint8_t offBucket = s.encoderOffPending ? (uint8_t)((s.encoderOffRemaining + 4) / 5) : 0;
  if (!lastPublish || now - lastPublish >= period || s.relay != prevRelay || s.mode != prevMode ||
      s.commandSeq != prevCmd || s.sensor != prevSensor || s.outOk != prevOut || s.reg != prevReg ||
      s.encoderOffPending != prevOffPending || offBucket != prevOffBucket) {
    lastPublish = now;
    prevSensor = s.sensor;
    prevOut = s.outOk;
    prevRelay = s.relay;
    prevMode = s.mode;
    prevCmd = s.commandSeq;
    prevReg = s.reg;
    prevOffPending = s.encoderOffPending;
    prevOffBucket = offBucket;
    publish(base() + "/state", stateJson(s));
    publish(base() + "/temperature/state", std::isfinite(s.temp) ? String(s.temp, 1) : String("None"));
    publish(base() + "/humidity/state", std::isfinite(s.hum) ? String(s.hum, 1) : String("None"));
    publish(base() + "/setpoint/state", String(s.target, 2));
    publish(base() + "/mode/state", s.mode == Mode::Off ? "off" : s.mode == Mode::Manual ? "heat" : "auto");
    publish(base() + "/action/state", s.mode == Mode::Off ? "off" : s.relay ? "heating" : "idle");
  }
}
void reply(int status, String body) {
  http.sendHeader("Cache-Control", "no-store");
  http.send(status, "application/json; charset=utf-8", body);
}
void result(bool ok, String text) {
  JsonDocument j;
  j["ok"] = ok;
  j["message"] = text;
  reply(ok ? 200 : 400, jsonString(j));
}
bool post() {
  if (http.header("X-Token") == csrfToken && csrfToken.length())
    return true;
  result(false, "Odśwież stronę");
  return false;
}
void sendConfig() {
  Snapshot s = getSnapshot();
  JsonDocument j;
  settingsDoc(j, s.cfg);
  j["token"] = csrfToken;
  j["base"] = base();
  auto net = j["net"].to<JsonObject>();
  net["name"] = nc.name;
  net["ssid"] = nc.ssid;
  net["host"] = nc.host;
  net["port"] = nc.port;
  net["user"] = nc.user;
  net["prefix"] = nc.prefix;
  net["discovery"] = nc.discovery;
  auto arr = j["fields"].to<JsonArray>();
  for (auto &f : fields) {
    auto row = arr.add<JsonArray>();
    row.add(f.key);
    row.add(f.label);
    row.add(f.lo);
    row.add(f.hi);
    row.add(f.step);
  }
  reply(200, jsonString(j));
}
void networkEdit() {
  if (!post())
    return;
  NetworkConfig x = nc;
  x.name = http.arg("name");
  x.ssid = http.arg("ssid");
  x.host = http.arg("host");
  x.user = http.arg("user");
  x.prefix = http.arg("prefix");
  x.discovery = http.arg("discovery") == "true";
  float port;
  if (!strictFloat(http.arg("port"), port) || port < 1 || port > 65535 || floor(port) != port ||
      !x.name.length() || x.name.length() > 48 || x.ssid.length() > 32 || x.host.length() > 120 ||
      x.user.length() > 80 || !validTopic(x.prefix) || x.prefix.length() > 100 ||
      http.arg("pass").length() > 63 || http.arg("mqttPass").length() > 120) {
    result(false, "Sprawdź dane sieci");
    return;
  }
  x.port = port;
  if (http.arg("pass").length() || http.arg("clearWifi") == "true")
    x.pass = http.arg("pass");
  if (http.arg("mqttPass").length() || http.arg("clearMqtt") == "true")
    x.mqttPass = http.arg("mqttPass");
  if (http.arg("test") == "true") {
    if (!ni.wifi || !x.host.length()) {
      result(false, "Brak Wi-Fi lub adresu brokera");
      return;
    }
    WiFiClient sock;
    PubSubClient client(sock);
    client.setServer(x.host.c_str(), x.port);
    client.setSocketTimeout(3);
    bool ok = client.connect((uid() + "_check").c_str(), x.user.length() ? x.user.c_str() : nullptr,
                             x.mqttPass.c_str());
    result(ok, ok ? String("MQTT połączono") : "Błąd MQTT " + String(client.state()));
    client.disconnect();
    return;
  }
  networkChanged = x.ssid != nc.ssid || x.pass != nc.pass;
  disconnectMqtt();
  nc = x;
  saveNet();
  mqttConfigChanged = true;
  result(true, "Zapisano sieć");
}
void historyCsv() {
  http.sendHeader("Content-Disposition", "attachment; filename=CELSYNIQ.csv");
  http.setContentLength(CONTENT_LENGTH_UNKNOWN);
  http.send(200, "text/csv; charset=utf-8", "");
  http.sendContent("epoch;temperatura;wilgotnosc;zewnetrzna;zadana;histereza;uptime_s;cykle;grzanie_s;postoj_"
                   "s;wietrzenie_s;CO;tryb;powod\n");
  xSemaphoreTake(historyMutex, portMAX_DELAY);
  int count = histSize, head = histHead;
  xSemaphoreGive(historyMutex);
  for (int i = 0; i < count; i++) {
    xSemaphoreTake(historyMutex, portMAX_DELAY);
    History h = history[(head + historyCapacity - count + i) % historyCapacity];
    xSemaphoreGive(historyMutex);
    char b[320];
    snprintf(b, sizeof b, "%lld;%s;%s;%s;%.2f;%.2f;%lu;%lu;%lu;%lu;%lu;%d;%s;%s\n", (long long)h.epoch,
             fmt(h.t, 2).c_str(), fmt(h.h, 2).c_str(), fmt(h.out, 2).c_str(), h.target, h.hyst,
             (unsigned long)h.uptime, (unsigned long)h.cycles, (unsigned long)h.heatingSec,
             (unsigned long)h.block, (unsigned long)h.vent, h.relay, modeName(h.mode), h.reason);
    http.sendContent(b);
  }
  http.sendContent("");
}
void setupHttp() {
  const char *headers[] = {"X-Token"};
  http.collectHeaders(headers, 1);
  http.on("/", HTTP_GET, [] { http.send_P(200, "text/html; charset=utf-8", WEB); });
  http.on("/api/state", HTTP_GET, [] { reply(200, stateJson(getSnapshot())); });
  http.on("/api/config", HTTP_GET, sendConfig);
  http.on("/api/net", HTTP_POST, networkEdit);
  http.on("/api/history.csv", HTTP_GET, historyCsv);
  http.on("/api/decisions", HTTP_GET, [] { reply(200, decisionsJson()); });
  http.on("/api/set", HTTP_POST, [] {
    if (!post())
      return;
    String k = http.arg("key"), v = http.arg("value");
    if (k == "restart") {
      if (getSnapshot().mode != Mode::Off) {
        result(false, "Wymagany OFF");
        return;
      }
      restartAt = millis() + 2500;
      result(true, "Zaplanowano restart");
      return;
    }
    if (k == "discovery") {
      discoveryPending = true;
      result(true, "Zlecono wykrywanie");
      return;
    }
    if (k == "resetWifi") {
      wifiReset = true;
      result(true, "Reset Wi-Fi");
      return;
    }
    if (k == "syncTime" && !ni.wifi) {
      result(false, "Brak Wi-Fi");
      return;
    }
    if (!enqueue(k, v)) {
      result(false, "Zbyt długie dane lub zajęta kolejka");
      return;
    }
    result(true, "Przekazano do regulatora");
  });
  http.begin();
}
void taskNetwork(void *) {
  // Sieć jest opcjonalna; lokalny regulator działa niezależnie od Wi-Fi, MQTT i HA.
  sntp_set_time_sync_notification_cb([](struct timeval *) {
    synced = true;
    syncSeen = true;
  });
  loadNet();
  if (!mqtt.setBufferSize(12288))
    Serial.println("MQTT: nie udało się powiększyć bufora");
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(2);
  tcp.setTimeout(2000);
  mqtt.setCallback(mqttCallback);
  startWifi();
  if (!nc.ssid.length())
    startAP();
  fillInfo();
  setupHttp();
  for (;;) {
    uint32_t now = millis();
    Snapshot s = getSnapshot();
    health.sample(now);
    wifiTick(now, s);
    http.handleClient();
    flushDecisionQueue();
    if (mqttConfigChanged) {
      mqttConfigChanged = false;
      disconnectMqtt();
      discoveryPending = true;
    }
    mqttTick(now, s);
    bool current = mqtt.connected();
    if (wasMqtt && !current)
      ni.mqttDrops++;
    wasMqtt = current;
    fillInfo();
    if (restartAt && (int32_t)(now - restartAt) >= 0) {
      restartAt = 0;
      if (getSnapshot().mode == Mode::Off) {
        disconnectMqtt();
        ESP.restart();
      }
    }
    feed();
    vTaskDelay(pdMS_TO_TICKS(25));
  }
}
// Keep the marker until all other namespaces and log files have been cleared.
// Power loss during reset causes a retry on boot, before legacy migration.
bool finishFactoryReset() {
  Preferences current;
  if (!current.begin("classic1", false)) return false;
  if (!current.getBool("wipe", false)) return true;
  for (auto name : {"celsyniq2", "thermostat", "celsyniqNet2", "celsyniqDiag"}) {
    Preferences data;
    if (!data.begin(name, false) || !data.clear()) return false;
    data.end();
  }
  if (!LittleFS.begin(true)) return false;
  for (auto path : {"/decisions.log", "/decisions.tmp"})
    if (LittleFS.exists(path) && !LittleFS.remove(path)) return false;
  LittleFS.end();
  return current.clear();
}
} // namespace
void celsyniqSetup() {
  Serial.begin(115200);
  digitalWrite(PIN_RELAY, RELAY_ACTIVE_HIGH ? LOW : HIGH);
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, RELAY_ACTIVE_HIGH ? LOW : HIGH);
  pinMode(PIN_CLK, INPUT_PULLUP);
  pinMode(PIN_DT, INPUT_PULLUP);
  pinMode(PIN_SW, INPUT_PULLUP);

  encOld = (digitalRead(PIN_CLK) << 1) | digitalRead(PIN_DT);
  attachInterrupt(digitalPinToInterrupt(PIN_CLK), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_DT), encoderISR, CHANGE);

  uint64_t mac = ESP.getEfuseMac();
  for (int i = 0; i < 6; i++)
    snprintf(suffix + 2 * i, 3, "%02X", int((mac >> (8 * i)) & 255));
  snapshotMutex = xSemaphoreCreateMutex();
  networkMutex = xSemaphoreCreateMutex();
  historyMutex = xSemaphoreCreateMutex();
  commands = xQueueCreate(4, sizeof(Command));
  outdoorQueue = xQueueCreate(1, sizeof(Outdoor));
  decisionQueue = xQueueCreate(32, sizeof(DecisionEvent));
  if (!snapshotMutex || !networkMutex || !historyMutex || !commands || !outdoorQueue) {
    Serial.println("Brak zasobów RTOS — wyjście OFF.");
    return;
  }
  lastOff = lastOn = millis();
  if (!finishFactoryReset()) {
    Serial.println("Błąd resetu fabrycznego. CO wyłączone. Ponów restart.");
    return;
  }
  if (!loadSettings()) {
    Serial.println("NVS: błąd konfiguracji. CO OFF. Sprawdź ustawienia, nie kasuj Flash.");
    return;
  }
  live.cfg = cfg;
  shared = live;
  uiActivityAt.store(millis());
  // V3 zmienia początek partycji systemu plików. Jeżeli stary obraz nie montuje
  // się pod nowym offsetem, formatujemy wyłącznie partycję LittleFS (nie NVS).
  decisionFsReady = decisionQueue && LittleFS.begin(false);
  if (!decisionFsReady && decisionQueue && freshInstall) {
    Preferences v;
    bool existing = v.begin("celsyniq2", true);
    if (existing)
      v.end();
    if (!existing)
      decisionFsReady = LittleFS.begin(true);
  }
  if (!decisionFsReady && decisionQueue)
    Serial.println("LittleFS: montowanie nieudane; nie formatujemy automatycznie zapisanych danych.");
  if (decisionFsReady)
    pruneDecisionLog();
  else
    Serial.println("Dziennik trwały niedostępny — regulator działa, pozostaje dziennik RAM.");
  Preferences diag;
  diag.begin("celsyniqDiag", false);
  bootCount = diag.getUInt("boots", 0) + 1;
  diag.putUInt("boots", bootCount);
  diag.end();
  size_t available = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  constexpr size_t reserve = 2UL * 1024 * 1024;
  historyCapacity =
      available > reserve ? (int)std::min<size_t>(HIST_LEN, (available - reserve) / sizeof(History)) : 0;
  if (historyCapacity > 0)
    history =
        (History *)heap_caps_malloc(sizeof(History) * historyCapacity, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (history) {
    for (int i = 0; i < historyCapacity; i++)
      new (&history[i]) History{};
  } else {
    historyCapacity = 0;
    Serial.println("Brak PSRAM na historię CSV; regulator działa bez historii.");
  }
  esp_task_wdt_config_t w{};
  w.timeout_ms = 8000;
  w.idle_core_mask = 0;
  w.trigger_panic = true;
  esp_err_t r = esp_task_wdt_init(&w);
  if (r == ESP_ERR_INVALID_STATE)
    r = esp_task_wdt_reconfigure(&w);
  watchdogConfigured.store(r == ESP_OK);
  if (xTaskCreatePinnedToCore(taskControl, "sterowanie", 24576, nullptr, 4, nullptr, 1) != pdPASS) {
    Serial.println("Brak zadania sterowania — OFF.");
    return;
  }
  if (xTaskCreatePinnedToCore(taskUI, "LCD", 14336, nullptr, 2, nullptr, 0) != pdPASS)
    Serial.println("Brak zadania LCD.");
  if (xTaskCreatePinnedToCore(taskNetwork, "sieć", 32768, nullptr, 1, nullptr, 0) != pdPASS)
    Serial.println("Brak zadania sieci — praca lokalna.");
}
