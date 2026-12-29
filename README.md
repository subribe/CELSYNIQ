# CELSYNIQ Classic

Autorski termostat pokojowy DIY z lokalnym sterowaniem ogrzewaniem na ESP32-S3 i integracją Home Assistant przez MQTT. Koncepcja, założenia, dobór elementów i montaż: **subribe**. Kod opracowany z wykorzystaniem AI, na podstawie założeń i iteracji autora.

## Aktualne wydanie
- **Firmware:** Classic 1.2.0 – [instrukcja uruchomienia](START_TUTAJ.txt), [dokumentacja](DOKUMENTACJA.txt), [historia zmian](CHANGELOG.md).
- **Obudowa:** V1.5 – 3MF, STL, STEP, rendery oraz ilustrowana instrukcja montażu w paczce wydania.
- **[Pobierz kompletną wersję Classic 1.2.0](../../releases/tag/v1.2.0)** – kod, gotowe pliki BIN, instrukcja, obudowa 3D, zdjęcia, rendery i film. Wydanie zawiera oryginalną strukturę projektu i wszystkie licencje bibliotek.

![CELSYNIQ – render V1.5](docs/V1.5-Termostat.jpg)

**Zdjęcie działającego prototypu:**

![Prototyp](docs/02-dzialajacy-prototyp.jpg)

[Film prezentacyjny MP4](docs/CELSYNIQ-Classic-film.mp4) • [Galeria, lista części, pinout i instrukcja montażu](docs/MONTAZ.md) • [Instrukcja obudowy PDF](docs/V1.5-Instrukcja-PL.pdf) • [Podglądy LCD](docs/LCD.png)

## Hardware
- ESP32-S3 N16R8 (16 MB Flash, 8 MB PSRAM)
- TFT ST7789 1,9 cala, 170 × 320 pikseli, SPI
- Sensirion SHT41 i RTC DS3231 (I²C)
- enkoder KY-040, moduł przekaźnika 5 V, zasilanie USB-C 5 V

## Funkcje
Tryb ręczny, harmonogram tygodniowy i OFF; konfigurowalna histereza, czasy minimalnej pracy i postoju, detekcja wietrzenia, RTC/NTP, diagnostyka, historia CSV i kopia ustawień JSON. Lokalny panel WWW po polsku, MQTT Discovery, odczyt temperatury zewnętrznej z HA. Regulacja lokalna nie zależy od połączenia z HA.

## Arduino IDE
Otwórz `CELSYNIQ/CELSYNIQ.ino`, zachowując wszystkie pliki katalogu. Zgodnie z instrukcją wydania: ESP32S3 Dev Module, Arduino-ESP32 3.2.1, Flash 16 MB QIO, PSRAM OPI, CDC On Boot Enabled, **Partition Scheme: Custom**, Erase All Flash Disabled. Nie usuwaj `partitions.csv`. Wymagane wersje bibliotek: [LIBRARIES.txt](LIBRARIES.txt). Przed uruchomieniem zapoznaj się z instrukcją.

## Status i plany
Wydanie 1.2.0 przeszło kompilację i testy programowe; kolejne testy fizyczne są w toku. Obudowa V1.5 została zweryfikowana cyfrowo, poprawione mocowania wymagają próbnego wydruku. Planowana niezależna gałąź CELSYNIQ AI i integracja z DS-controlerem na ESP32-C3 do pomiarów temperatur instalacji.

## Bezpieczeństwo
Projekt DIY, nie certyfikowane zabezpieczenie kotła. Zachowaj wszystkie fabryczne zabezpieczenia instalacji; przed podłączeniem przekaźnika sprawdź kompatybilność wejścia sterownika oraz zachowanie po restarcie i awarii. Panel WWW bez logowania: wyłącznie w zaufanej sieci lokalnej. Nie wystawiaj go do internetu.

## Licencje
Firmware: [GPL-3.0-or-later](LICENSE), zależności zgodnie z [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). Obudowa: [CC BY-SA 4.0](LICENSE-CAD.txt). Projekt udostępniany nieodpłatnie. Kontakt do autora znajduje się w [AUTHORS.md](AUTHORS.md).
