# CELSYNIQ NEURON 2.0 RC1 • SYNAPSE

Termostat pokojowy na ESP32-S3 N16R8. Działa lokalnie, także bez routera i Home Assistanta. Model SYNAPSE uczy się reakcji cieplnej domu, a sterownik MPC wykorzystuje prognozę do planowania grzania.

**[Pobierz CELSYNIQ_2_0_RC1.zip](https://github.com/subribe/CELSYNIQ/releases/download/2.0_RC1/CELSYNIQ_2_0_RC1.zip)** · [Pierwsze uruchomienie](START_TUTAJ.txt) · [Dokumentacja](DOKUMENTACJA_CELSYNIQ.md) · [PDF](DOKUMENTACJA_CELSYNIQ.pdf) · [Audyt](audyt/AUDYT.md)

> **Wydanie testowe bez potwierdzenia na fizycznym sprzęcie.** Przed próbą ustaw OFF i odłącz sterowanie kotła. Urządzenie po aktualizacji może wznowić poprzedni tryb. Sprawdź stan styków przekaźnika.

## Wybór firmware

| Katalog | Działanie |
| --- | --- |
| [TEST](firmware/TEST) | BENCH wymusza nieaktywne wyjście CO przy polaryzacji HIGH. Zacznij od tego wariantu. |
| [CO](firmware/CO) | CO ACTIVE może załączyć przekaźnik. Pierwsze próby grzania wymagają nadzoru. |

Obrazy `APP_ONLY` zawierają samą aplikację dla zgodnej partycji factory pod adresem `0x10000`. Nie służą do zapisu całej pamięci od zera.

## Konfiguracja i migracja

1. Zachowaj poprzedni firmware, konfigurację i historię CSV. Chroń kopię konfiguracji, ponieważ zawiera hasła.
2. Połącz telefon z hotspotem termostatu. Adres IP i kod serwisowy znajdziesz w menu enkodera.
3. W panelu WWW sprawdź czujnik, zegar DS3231 i stan wyjścia. W zakładce Harmonogram ustaw czas i temperatury dnia oraz nocy. Zatwierdzenie szybkiej konfiguracji włącza tryb inteligentny.

SYNAPSE zaczyna naukę od zera. Wagi 1.x są niezgodne. RC1 dodaje pamięć sezonową, zapis modelu A/B i diagnostykę. Przywracanie konfiguracji zeruje uczenie. [Lista zmian](CHANGELOG.md)

## Rozwój na gałęzi main

Otwórz [CELSYNIQ.ino](CELSYNIQ/CELSYNIQ.ino) w Arduino IDE. **Źródła domyślnie sterują wyjściem CO.** Do prób ustaw `CELSYNIQ_BENCH_ONLY` na `1` w [BuildConfig.h](CELSYNIQ/BuildConfig.h). Użyto Arduino-ESP32 3.2.1, Flash 16 MB i OPI PSRAM.

[Instalacja](INSTALACJA_ARDUINO_IDE_ESP32S3.txt) · [Biblioteki](LIBRARIES.txt) · [Home Assistant](home-assistant/) · [Testy](tests/) · [Licencja GPL-3.0-or-later](LICENSE)
