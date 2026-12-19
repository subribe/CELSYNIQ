# CELSYNIQ HYST 2.0 RC1

Termostat pokojowy z histerezą dla ESP32-S3 N16R8, SHT41, DS3231 i ST7789. Dostępne tryby to Harmonogram, Manualny i OFF. Sterownik działa lokalnie. Wi-Fi, MQTT i Home Assistant są opcjonalne.

**Zacznij od BENCH z odłączonym kotłem.** Wariant CO uruchamia fizyczne wyjście GPIO16. Przy porównywaniu urządzeń tylko jeden sterownik powinien być podłączony do kotła. Wersja wymaga sprawdzenia na sprzęcie.

| Wariant | CELSYNIQ_BENCH_ONLY | Plik dla zgodnej partycji factory |
|---|---|---|
| BENCH | 1 (domyślnie) | [Symulowane żądanie CO](firmware/BENCH/HYST_2.0_RC1_BENCH_APP_ONLY.bin) |
| CO | 0 | [Aktywne wyjście](firmware/CO/HYST_2.0_RC1_CO_APP_ONLY.bin) |

Na nowej płytce użyj [instalacji przez USB](INSTALACJA_ARDUINO_IDE_ESP32S3.txt). Obrazy APP_ONLY nie zawierają bootloadera ani tablicy partycji.

[Instrukcja](DOKUMENTACJA_CELSYNIQ.md) · [PDF](DOKUMENTACJA_CELSYNIQ.pdf) · [Pinout](docs/PINOUT.md) · [Home Assistant](home-assistant/) · [Kolumny CSV](docs/CSV_KOLUMNY.md) · [Testy](tests/RESULTS.txt)

## Testy lokalne

Uruchom `CHROMIUM=/usr/bin/chromium bash tests/run.sh` w katalogu repozytorium. Wymagane są Python 3, PyYAML, Playwright, Node.js i kompilator C++17 z ASan oraz UBSan. Test komunikatów MQTT działa bez brokera przez `python3 tests/discovery.py /ścieżka/do/ArduinoJson/src`. Do odczytu stanu z sieci lokalnej służy `python3 tools/monitor.py ADRES_IP`.

Licencja [GPL-3.0-or-later](LICENSE). Zobacz [komponenty zewnętrzne](THIRD_PARTY_NOTICES.txt).
