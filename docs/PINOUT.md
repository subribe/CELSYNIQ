# Pinout CELSYNIQ — ESP32-S3 N16R8

| Funkcja | GPIO |
|---|---:|
| I²C SDA | 8 |
| I²C SCL | 9 |
| LCD CS | 10 |
| LCD MOSI | 11 |
| LCD SCK | 12 |
| LCD DC | 13 |
| LCD RST | 14 |
| LCD BL / PWM | 21 |
| Przekaźnik | 16 |
| Enkoder CLK | 4 |
| Enkoder DT | 5 |
| Enkoder SW | 6 |
| Reset Wi-Fi | 7 |

Przekaźnik: GPIO16, aktywny HIGH. Zachowano istniejący pinout i polaryzację. Właściciel projektu potwierdził, że poprzednia wersja wyłącza przekaźnik przy resecie i zaniku zasilania. Nowe firmware wymaga testu regresyjnego. Podświetlenie LCD pozostaje na GPIO21; jasność standby używa istniejącego sterowania PWM i nie wymaga zmiany sprzętu.
