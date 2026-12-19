# Historia CELSYNIQ HYST 2.0 RC1

Próbka co minutę, separator średnik, kropka dziesiętna. Wartość — oznacza brak pomiaru. Maksymalnie 720 próbek w pamięci RAM. Pole przekaźnik pokazuje żądanie CO, stan_fizyczny opisuje polecenie wysłane do GPIO bez pomiaru styków.

| Kolumna | Pole lub znaczenie |
|---|---|
| `epoch` | `epoch` |
| `temperatura` | `t` |
| `wilgotność` | `h` |
| `zewnętrzna` | `out` |
| `zadana` | `target` |
| `przekaźnik` | `relay` |
| `regulacja` | `REG` |
| `seq` | `seq` |
| `uptime_s` | `uptime` |
| `tryb` | `MODE` |
| `wilgotnosc_zewn_pct` | `rhOut` |
| `wilgotnosc_abs_wewn_gm3` | `AH` |
| `wilgotnosc_abs_zewn_gm3` | `OAH` |
| `trend5_C_h` | `trend5` |
| `trend15_C_h` | `trend15` |
| `trend30_C_h` | `trend30` |
| `histereza` | `hyst` |
| `stan_fizyczny` | `physical` |
| `czas_stanu_s` | `relaySince` |
| `cykle_dzis` | `cycles` |
| `grzanie_dzis_s` | `heatingSec` |
| `blokada_s` | `blockSec` |
| `wietrzenie_s` | `ventSec` |
| `wietrzenia` | `ventCount` |
| `podejrzenie_wietrzenia` | `ventSuspect` |
| `przedluzenie_s` | `ventExtension` |
| `zaklocenie_cieplne` | `heatDisturbance` |
| `anomalia` | `anomaly` |
| `off_pending` | `offPending` |
| `off_remaining_s` | `offRemaining` |
| `poprzednie_grzanie_min` | `previousRun` |
| `postoj_min` | `offAge` |
| `pogoda_ok` | `outOk` |
| `pogoda_wiek_s` | `outAge` |
| `pogoda_rx_wiek_s` | `outRxAge` |
| `wifi` | `wifi` |
| `mqtt` | `mqtt` |
| `ha` | `ha` |
| `rssi_dbm` | `rssi` |
| `wifi_drops` | `wifiDrops` |
| `mqtt_drops` | `mqttDrops` |
| `sht41` | `sensor` |
| `sht_errors` | `sensorErrors` |
| `rtc` | `rtc` |
| `czas_ok` | `timeOk` |
| `watchdog` | `watchdog` |
| `ram_B` | `heap` |
| `psram_B` | `psram` |
| `reset_code` | `resetReason` |
| `problem_co` | Ostrzeżenie o braku reakcji instalacji lub stałym odczycie |
| `powod` | `REASON` |
