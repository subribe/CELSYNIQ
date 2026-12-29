# Elektronika, okablowanie i montaż CELSYNIQ Classic

Poniższy opis dotyczy Classic 1.2.0 i obudowy V1.5. Zdjęcia dokumentują rzeczywisty wcześniejszy prototyp. Rendery pokazują aktualny model CAD; nie są dowodem fizycznego testu zmian V1.5.

## Lista części

| Element | Parametry użytego wariantu | Orientacyjny obrys płytki/modułu |
|---|---|---|
| ESP32-S3 | N16R8, 16 MB Flash, 8 MB PSRAM, dwa złącza USB-C w użytej płytce | 28,2 × 63,4 × 4,8 mm |
| LCD | TFT ST7789, 1,9 cala, 170 × 320 px | 62,3 × 29,1 × 5,8 mm |
| SHT41 | Temperatura i wilgotność, I²C | Sprawdź własną płytkę względem modelu obudowy |
| DS3231 | RTC z baterią podtrzymującą | 38,6 × 21,4 × 11,2 mm |
| Przekaźnik | Moduł jednokanałowy 5 V, styk bezpotencjałowy COM/NO | 17,1 × 43,1 × 18,8 mm |
| KY-040 | Enkoder z przyciskiem | 26 × 18,6 mm |
| Magnesy | 2 szt., wkładane do kieszeni korpusu | 11,3 × 20,1 × 3,1 mm |
| Pozostałe | Izolowany zasilacz USB 5 V, przewody, elementy izolacyjne | Dobierz do posiadanych modułów |

Porównaj wymiary **przed drukiem**; różne płytki tego samego modelu mogą mieć inne obrysy. Zobacz [podzespoły prototypu](05-podzespoly.jpg) i [instrukcję obudowy](V1.5-Instrukcja-PL.pdf).

## Pinout (Classic 1.2.0, ESP32-S3)

| Moduł | Wyprowadzenie | ESP32-S3 |
|---|---|---|
| SHT41 + DS3231 | VCC/VIN, GND | 3,3 V, GND |
| SHT41 + DS3231 | SDA, SCL | GPIO8, GPIO9 |
| ST7789 | VCC, GND | 3,3 V, GND |
| ST7789 | CS, MOSI/SDA, SCK/SCL | GPIO10, GPIO11, GPIO12 |
| ST7789 | DC, RST/RES, BL/BLK | GPIO13, GPIO14, GPIO21 |
| KY-040 | VCC, GND | 3,3 V, GND |
| KY-040 | CLK, DT, SW | GPIO4, GPIO5, GPIO6 |
| Przekaźnik | VCC, GND | stabilizowane 5 V, wspólne GND |
| Przekaźnik | IN | GPIO16, aktywny HIGH |

Na GPIO ESP32 **nie podawaj 5 V**. Użyj modułu przekaźnika ze sterowaniem zgodnym z 3,3 V, zapewniającego nieaktywny stan również podczas startu. Nie zasilaj cewki z GPIO. RTC zasilaj 3,3 V; sprawdź, czy moduł ma układ ładowania i dobierz właściwy typ ogniwa, nie ładuj CR2032. DS3231 i SHT41 współdzielą I²C; zbędne wyprowadzenia RTC pozostają niepodłączone. W wersji 1.2.0 GPIO7 jest wolne. Zweryfikowany pinout: [BuildConfig.h](../CELSYNIQ/BuildConfig.h) i [START_TUTAJ.txt](../START_TUTAJ.txt).

## Montaż i próba na stole

1. Wydrukuj próbnie [komplet 3MF](V1.5-Komplet.3mf), sprawdź dostęp do portów, klik enkodera, osadzenie płytki i zatrzaski. Nie zgrzewaj mocowań, zanim nie zweryfikujesz wszystkich pasowań.
2. Po odłączeniu zasilania podłącz podzespoły według tabeli. SHT41 umieść w oddzielnej przewiewnej obudowie, z dala od źródeł ciepła oraz przeciągu.
3. Wgraj firmware według [instrukcji](../START_TUTAJ.txt). Testuj z odłączonym wejściem sterownika kotła. Zweryfikuj RTC, temperaturę, wilgotność, LCD, enkoder, przekaźnik, reakcję na utratę czujnika i zasilania.
4. Skonfiguruj sieć i MQTT, sprawdź, że HA nie wysyła starych poleceń. Sprawdź pracę w trybie offline i restart.
5. Dopiero po weryfikacji zgodności wejścia sterownika kotła podłącz COM i NO jako styki bezpotencjałowe zgodnie z dokumentacją kotła. **Nie podłączaj do tych styków zasilania ESP.** Fabryczne zabezpieczenia kotła pozostają niezależne. To nie jest certyfikowane urządzenie bezpieczeństwa. Nie prowadź napięcia sieciowego do prototypu.

## Zdjęcia prototypu i rendery

| Zdjęcie rzeczywiste | Render V1.5 |
|---|---|
| ![Działający prototyp](02-dzialajacy-prototyp.jpg) | ![Termostat](V1.5-Termostat.jpg) |
| ![Wnętrze prototypu](06-wnetrze.jpg) | ![Złożenie CAD](V1.5-Zlozenie.jpg) |
| ![SHT41](03-sht41.jpg) | ![Komora SHT41](V1.5-Czujnik.jpg) |
| ![Korpus i magnesy](04-magnesy.jpg) | ![Mocowania](V1.5-Mocowania.jpg) |
| ![Obudowa od wewnątrz](08-obudowa-wewnatrz.jpg) | ![Elementy modelu](V1.5-Plyta.jpg) |

Pozostałe zdjęcia i rendery w katalogach `photos` i `renders`. Pełna paczka V1.5 zawiera również STL, STEP, oryginały renderów, dokumentację i sumy kontrolne.
