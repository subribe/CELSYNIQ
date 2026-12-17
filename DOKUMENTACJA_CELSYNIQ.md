# CELSYNIQ NEURON 2.0 RC1 • SYNAPSE

Wydanie testowe dla ESP32-S3 N16R8. Wariant **BENCH** służy do prób z wyłączonym wyjściem. **CO ACTIVE** może załączyć przekaźnik. Pierwsze uruchomienie opisuje START_TUTAJ.txt. Nie przeprowadzono odbioru sprzętowego.

## Uruchomienie bez routera i Home Assistanta

Otwórz menu enkodera, sprawdź nazwę hotspotu, adres IP i kod serwisowy. Połącz telefon z hotspotem i otwórz adres urządzenia w przeglądarce. W zakładce Harmonogram sprawdź zegar i zapisz lokalny czas telefonu. Zaznacz początek dnia, nocy i dwie temperatury. Szybka konfiguracja ustawia histerezę 1°C i uruchamia tryb inteligentny po potwierdzeniu. Formularz zaawansowany przyjmuje do 24 przedziałów. Przykład dwóch wierszy dla jednej doby

    08:00-20:00,22,1
    20:00-08:00,19,1

Cała doba musi być pokryta dokładnie raz. Po migracji sprawdź również stary plan. Zegar DS3231 działa lokalnie. Brak poprawnej godziny pozostawia ostatni cel, a po zimnym starcie 21°C. Kontrola wykrywa zegar, który przestał się przesuwać. Przy pracy wyłącznie offline sprawdź czas po zmianie letniej i zimowej. Na świeżej instalacji NTP jest wyłączone. Zachowana konfiguracja może pozwalać na synchronizację czasu przez internet. Sam model nie wykonuje połączeń sieciowych.

## Decyzja o grzaniu

Sterownik odczytuje czujnik co około 2 s. Co minutę osobne zadanie dostaje próbkę i przyszły przebieg nastawy na sześć godzin. Sprawdza do 12 wariantów pierwszej zmiany żądania CO, od natychmiastowej zmiany do utrzymania stanu przez sześć godzin. W każdym wariancie symuluje dalsze sterowanie w krokach pięciominutowych. Ocena urywa się przed obniżką, aby nie wynagradzać wcześniejszego wychładzania. Plan wykonuje tylko pierwszy krok i wraca do obliczeń z nowym pomiarem. Odrzuca nieaktualne decyzje po zmianie trybu, celu, przekaźnika lub generacji danych.

Funkcja kosztu zawiera współczynniki 0,55 dla kwadratu błędu temperatury, 0,20 dla podwyżek na czas, 0,15 dla przekroczenia pasma ±0,3°C, 0,08 dla startów i 0,02 dla czasu CO. Są to wagi algorytmu, nie gwarantowane udziały w wyniku. Na początku działa symulacja cieplna. Wiarygodność korekty sieci rośnie osobno dla każdego horyzontu. Termostat utrzymuje histerezę jako podstawę przy braku aktualnej prognozy. Inteligentny start i stop wprowadzają wcześniejsze decyzje w granicach reguł. Przy łagodnym stygnięciu i blisko celu planista może wydłużyć minimalny odstęp dla wcześniejszego startu do 45 min. Histereza nadal ma własny czas postoju.

W trybie Inteligentnym cel roboczy rośnie przed podwyżką. Planista korzysta z zapisanego tempa grzania, zwłoki i błędów punktualności. Zaczyna od 35 min i 1,3°C/h. Końcowy próg dogrzewania zależy od bezwładności i może przekroczyć przyszły cel do 0,28°C. Przy celu roboczym +1°C regulator wyłącza żądanie. Przy spadku o 5°C względem aktualnej nastawy żąda grzania w trybie inteligentnym z zachowaniem blokad. Wykryte wietrzenie może zakończyć się wcześniej przy wyższej z wartości 12°C i cel minus 4°C. Bezwładność instalacji i dostępna moc ograniczają możliwy komfort. Wyłączenie żądania nie zatrzymuje natychmiast oddawania ciepła.

W trybach Manualnym i Harmonogram sieć obserwuje. Jej decyzje nie zmieniają wyjścia. OFF wstrzymuje uczenie i wyłącza CO. Odliczanie 30 s przy wyłączaniu z enkodera pozostaje. Gdy zabraknie PSRAM lub zadania neuronowego, regulator zachowuje histerezę i proste planowanie przy poprawnym zegarze.

## Model i pamięć

Architektura 48 → 96 → 64 → 32 → 12 zawiera 13 388 parametrów na model. Wśród wejść są temperatury, wilgotności, dostępność pogody, trendy, stan żądania, tryb, pora dnia, rytmy wielodniowe, wcześniejsze cykle, przyszłe nastawy i udział czasu grzania w sześciu odcinkach. Pierwszych sześć wyjść odpowiada za zmiany temperatury po 5, 15, 30, 60, 120 i 180 minutach. Pozostałe uczą się przybliżeń strat, tempa grzania, zwłoki, ciepła resztkowego, zmian charakterystyki i błędu. Pierwsze trzy pomocnicze wyjścia korygują model cieplny. Pozostałe są pomocniczymi celami treningu. Stan rozgrzania instalacji jest szacunkiem z czasu pracy i postoju.

Uczenie korzysta z rzeczywistych późniejszych żądań CO dopiero po uzyskaniu etykiety. Przy ocenie pozostaje wcześniej zapisana prognoza. Nie można z niej dowieść, jak dom zachowałby się po innej decyzji. Sieć testowa uczy się na bieżących przykładach i powtórkach, częściej wybierając doświadczenia o wysokim priorytecie. Tempo aktualizacji wynosi 0,004 na początku, następnie 0,001 lub 0,0025 przy wzroście błędu. Model aktywny, kandydat oraz poprzednie wagi przechodzą porównanie w blokach 180 zaakceptowanych ocen 30-minutowych. Kryterium obejmuje błąd prognozy i zaobserwowany komfort. Przy przewadze wcześniejszych wag możliwy jest powrót. Odrzucone i przerwane okna nie podnoszą jakości modelu.

Profile godzinowe i okresy 7, 14 i 28 dni porównują powtarzalność trendów. Nie rozpoznają tożsamości domowników. W dziewięciu kategoriach pogodowych, w tym bez pogody, zachowujemy po 12 przykładów sezonowych. Bufor roboczy do 3,5 MiB mieści do 14 798 próbek po 248 B. Pełny bufor jest ulotny. Dwa naprzemienne pliki LittleFS syn20A.bin i syn20B.bin zawierają wagi, wyniki, parametry planowania, profile, wybrane przykłady i blokadę uczenia. CRC32 i ponowny odczyt chronią przed uszkodzonym zapisem. Zapis następuje co dwie godziny po zmianach treningu, przy istotnych zdarzeniach i na żądanie. Nagła utrata zasilania może utracić najnowsze postępy. Nie ma eksportu ani importu AI. Poprzednie pliki 1.x pozostają osobne. Reset w OFF wymaga kodu serwisowego.

## Zakłócenia i panel Kondycja AI

Podczas żądania CO trening czeka na odbicie o 0,12°C od lokalnego minimum. Nietypowa zwłoka może sugerować CWU. Po 120 ciągłych minutach bez odpowiedzi następuje odrzucenie wstrzymanych przykładów i blokada nauki. Dalszy spadek przy mrozie może sugerować niedobór mocy. Bez czujnika kotła są to hipotezy. Przy odbiciu o 0,20°C regulator otwiera nowe okno. Sam brak wzrostu nie powoduje serii ponownych rozpaleń. Długotrwały stały odczyt obu kanałów czujnika wywołuje podejrzenie usterki. Brak poprawnego pomiaru temperatury wyłącza żądanie.

Wietrzenie i dodatkowe ciepło przerywają uczenie zwykłej dynamiki. Osobna statystyka opisuje zmianę po wietrzeniu. Panel pokazuje błędy, zaufanie, liczbę zmian modelu i powrotów, stan pamięci, czasy obliczeń oraz szacowane obciążenie rdzeni. Błąd komfortu jest wygładzany do 1440 ocen. Udział czasu w paśmie i punktualność liczą zaakceptowane obserwacje, dlatego mogą różnić się od niezależnego pomiaru całej doby. Wskaźnik zaufania nie jest prawdopodobieństwem. Przy niskiej pamięci wewnętrznej lub zbyt długich obliczeniach kolejna iteracja ogranicza warianty i powtórki. Trend spadku wolnej pamięci jest ostrzeżeniem, nie dowodem wycieku.


# 2. Sprzęt i połączenia

| Element | Parametry / model |
|---|---|
| Mikrokontroler | ESP32-S3 N16R8, 16 MiB Flash, 8 MiB OPI PSRAM, 240 MHz |
| LCD | ST7789 IPS 1,9 cala, 170 × 320, poziomo 320 × 170, SPI |
| Temperatura i RH | Sensirion SHT41, I²C |
| RTC | DS3231, I²C, podtrzymanie bateryjne |
| Sterowanie lokalne | Enkoder z przyciskiem; dokładny model niepotwierdzony |
| Wyjście CO | Moduł przekaźnika 5 V, aktywny HIGH; dokładny model niepotwierdzony |
| Przycisk | Reset konfiguracji Wi-Fi |
| Instalacja testowa | Symulacja komputerowa. Stanowisko fizyczne do sprawdzenia |

GPIO ESP32 pracują z logiką 3,3 V. Zweryfikować napięcie zasilania każdego konkretnego modułu, poziomy logiczne, rezystory podciągające I²C i separację przekaźnika. Nie zasilać cewki bezpośrednio z GPIO; nie wprowadzać 5 V na wejścia ESP32. Nie podłączać napięcia sieciowego na podstawie tej instrukcji. Sprawdzić wymagania wejścia termostatu w instrukcji kotła. Rzeczywisty schemat zasilania i typ modułu przekaźnika wymagają potwierdzenia przez konstruktora.

| GPIO | Połączenie |
|---|---|
| 8 / 9 | SDA / SCL: SHT41 i DS3231 |
| 10 / 11 / 12 | LCD CS / MOSI / SCK |
| 13 / 14 | LCD DC / RST |
| 21 | LCD BL (PWM) |
| 16 | Przekaźnik CO (HIGH aktywny) |
| 4 / 5 / 6 | Enkoder CLK / DT / SW |
| 7 | Przycisk resetu Wi-Fi |

Schemat funkcjonalny: SHT41 i RTC → wspólna magistrala I²C → ESP32; enkoder i przyciski → GPIO; ESP32 → SPI LCD, PWM BL oraz izolowany moduł przekaźnika → wejście żądania CO kotła. Pinout 4.0 zachowano. Po flashowaniu sprawdzić stan przekaźnika przy uruchomieniu, resecie, awarii czujnika i zaniku zasilania z odłączonym kotłem.

# 3. Arduino IDE i aktualizacja przewodowa

Arduino IDE 2.x; docelowy pakiet Espressif Arduino-ESP32 3.2.1. Adres indeksu: https://espressif.github.io/arduino-esp32/package_esp32_index.json. Biblioteki: Adafruit GFX, Adafruit ST7735 and ST7789, Adafruit SHT4x, RTClib, PubSubClient, ArduinoJson 7 (zależności: BusIO, Unified Sensor). Wire, SPI, WiFi, WebServer, Preferences, ESPmDNS, LittleFS i FreeRTOS są częścią środowiska. Wersje kompilacji podaje LIBRARIES.txt.

| Opcja | Ustawienie docelowe |
|---|---|
| Board | ESP32S3 Dev Module |
| CPU | 240 MHz |
| Flash mode | QIO 80 MHz |
| Flash size | 16 MB |
| PSRAM | OPI PSRAM |
| USB mode | Hardware CDC and JTAG |
| USB CDC on boot | Enabled |
| USB DFU / MSC on boot | Disabled |
| Arduino / Events core | Core 1 / Core 1 |
| Upload speed | 460800 (obniżyć przy błędach) |
| Core debug | None |
| Erase All Flash | Disabled |
| Partition scheme | Własna tablica partitions.csv; zachować skuteczną konfigurację 4.0 |

Otworzyć CELSYNIQ/CELSYNIQ.ino. Przed wgraniem najpierw użyć funkcji Weryfikuj. Nie włączać kasowania Flash. Zachować identyczną tablicę partycji jak w działającej 4.0. W szczególności nie wymuszać ponownie innego schematu po wcześniejszym problemie z bootloaderem.

| Partycja | Offset | Rozmiar |
|---|---|---|
| nvs | 0x9000 | 0x5000 |
| phy_init | 0xf000 | 0x1000 |
| factory | 0x10000 | 0x500000 (5 MiB) |
| spiffs (LittleFS) | 0x510000 | 0xAF0000 (10,9375 MiB) |

Plik partitions.csv jest identyczny z wersją 4.0. W kompilacji CLI użyto Huge APP jako limitu rozmiaru IDE z lokalnym plikiem partycji szkicu. Rzeczywista partycja aplikacji ma 5 MiB. Przy błędzie tablicy partycji nie kasuj pamięci, sprawdź konfigurację działającej 4.0.


# 4. Aktualizacja i testy

Przeczytaj START_TUTAJ.txt przed wgraniem. Wyłącz żądanie CO i zachowaj działający firmware. Wersja 2.0 używa dotychczasowej tablicy partycji i zgodnych ustawień. Wagi 1.x są niezgodne i pozostają w oddzielnych plikach. Nie kasuj Flash. Kopia konfiguracji formatu 11 zawiera hasła. Przywracanie rozpoczyna naukę od zera. Warianty CO i BENCH używają osobnych modeli oraz wspólnych ustawień. Przed zmianą wariantu ponownie ustaw OFF.

# 5. Obsługa regulatora

Inteligentny: harmonogram z prognozą neuronową. Harmonogram: klasyczna regulacja z histerezą, bez wymogu AI. Manualny: ręczna nastawa. OFF: brak żądania grzania, uczenie wstrzymane. Krótkie kliknięcie enkodera przełącza stan zgodnie z interfejsem; przy lokalnym wyłączeniu działa 30-sekundowe odliczanie. OFF z WebGUI/HA i zabezpieczeń jest natychmiastowy. Długie przytrzymanie otwiera menu serwisowe. Obrót zmienia nastawę lub pozycję menu. Menu i ustawienia LCD pozostają zgodne z 4.0. Interfejs powiększa cyfry temperatury zewnętrznej, RH i odliczania; dopasowanie na fizycznym LCD wymaga sprawdzenia.

Regulator nie steruje bezpośrednio palnikiem. Załączenie przekaźnika oznacza żądanie CO; w instalacji testowej uruchamia rozpalanie, które może nie zostać przerwane po zaniku żądania. Kocioł może sam ponawiać rozpalanie podczas jednego żądania. Licznik CO nie jest pomiarem zużycia paliwa ani pełną liczbą rozpaleń.

# 6. Wietrzenie, trendy i zakłócenia

Termostat obserwuje szybkie zmiany temperatury oraz RH i zawartości pary wodnej. Przy podejrzeniu wietrzenia, zanim przekaźnik zostanie załączony, może krótko wstrzymać nowe żądanie. Potwierdzenie wykorzystuje dodatkowe próbki; przy braku potwierdzenia wraca do normalnej regulacji. W trybie inteligentnym z aktywnym wietrzeniem krótkie potwierdzanie zwykłego startu ogranicza ryzyko rozpalenia podczas otwierania okna. Nie gwarantuje wyeliminowania każdego fałszywego startu.

Domyślny czas blokady: 60 minut; regulowany. Jeśli po upływie blokady nadal występują świeże przesłanki wymiany powietrza, blokadę można przedłużać o 10 minut, maksymalnie o kolejne 60 minut. Istnieje ochrona przed znacznym wychłodzeniem (próg zależny od nastawy, co najmniej 12°C), ręczne anulowanie i odstęp przed ponowną detekcją. Bez czujnika kontaktowego nie można niezawodnie stwierdzić, czy okno nadal jest otwarte. Brak danych zewnętrznych nie wyłącza wykrywania.

Trendy 5, 15, 30 minut są nachyleniem regresji temperatury względem czasu w °C/h. Oddzielny szybki detektor nadal reaguje na gwałtowne zdarzenia. Wzrost temperatury przy wyłączonym CO może zostać oznaczony jako dodatkowe źródło ciepła: heurystyka wykorzystuje czas postoju, szybki wzrost i odchylenie od nastawy. Nie identyfikuje jednoznacznie piekarnika, słońca ani CWU. Podejrzane dane są wyłączane z uczenia.

# 7. Stabilizacja ekranu

Filtr LCD ze stałą czasową 5 sekund, progiem około 0,08°C i potwierdzeniem przez 3 sekundy ogranicza migotanie ostatniej cyfry. Nie zmienia danych regulatora. Wilgotność zewnętrzna jest dostępna w WebGUI, poza LCD.

# 8. Pamięć i diagnostyka

Historia obejmuje do 720 próbek w PSRAM, około 12 godzin. Po restarcie historia jest pusta. Dziennik decyzji w LittleFS po przekroczeniu 64 KiB jest skracany do około 48 KiB. WebGUI pokazuje najnowsze wpisy na górze.

# 9. Sieć, MQTT i Home Assistant

Podaj własne encje temperatury i opcjonalnie wilgotności zewnętrznej. Skopiuj wygenerowaną automatyzację do HA. Użyj jednej automatyzacji publikującej pogodę na danym temacie. Bez HA pomiń konfigurację.

Wi-Fi i MQTT mają automatyczny reconnect. Heartbeat HA jest osobnym sygnałem i nie jest tożsamy z połączeniem MQTT. Po utracie pogody model lokalny nadal pracuje. Przycisk testu MQTT sprawdza adres/port TCP i uwierzytelnienie przy użyciu osobnego klienta; może na krótko zająć zadanie sieciowe, nie zadanie regulatora.

Przykładowe automatyzacje są w home-assistant/. Zachować dotychczasowe identyfikatory urządzenia i prefiksy. Domyślna ścieżka urządzenia MQTT zawiera home/thermostat/esp32s3_thermostat_XXXXXX/v2alpha1; historyczna nazwa v2alpha1 jest zachowana dla kompatybilności. Prefiks pogody celsyniq/outdoor/set należy dostosować do konfiguracji. Przykład payloadu: {"temperature":2.1,"valid":true,"measured_at":1797148800,"humidity":85,"humidity_measured_at":1797148800}. Temperatura-only pozostaje wspierana. Znaczniki czasu muszą pochodzić z rzeczywistego pomiaru, nie udawać aktualności starej wartości. RH zewnętrzna jest ważna tylko przy aktualnym pomiarze. Użyć odpowiedniej automatyzacji HA, nie dwóch sprzecznych jednocześnie. Przykładowe encje wymagają dopasowania do własnego rejestru.

MQTT Discovery generuje encje sterowania, stanu, diagnostyki i prognoz. Szczegóły identyfikatorów i komend znajdują się w tablicach deklaracji App.cpp. Dane logowania i kod serwisowy nie są encjami. Przekaźnik, harmonogram, nastawa, tryb, wietrzenie, jasność i parametry AI podlegają ograniczeniom firmware. Nie publikować poleceń z niezaufanych klientów.

# 10. WebGUI i bezpieczeństwo

Zakładki: Przegląd, Kondycja AI, Harmonogram, Inteligencja, Ustawienia, Diagnostyka, Informacje. Włączenie logowania jest domyślne. Opcję można wyłączyć po autoryzacji kodem serwisowym. Wtedy osoby w sieci lokalnej mogą wykonywać zwykłe operacje regulacji. Operacje destrukcyjne, zmiana zabezpieczeń, przywracanie i eksport tajnych kopii zachowują dodatkową autoryzację. MQTT nadal korzysta z konfiguracji brokera. HTTP i standardowe MQTT nie szyfrują danych. Nie przekierowywać portów urządzenia do Internetu. Zabezpieczyć sieć lokalną, broker i kopie.

# 11. Kod i testy

Neuron.h zawiera sieć i struktury stanu, NeuralControl.h zawiera planowanie i uczenie, Planner.h odpowiada za harmonogram, NeuronTask.h za zapis i zadanie obliczeniowe. App.cpp obsługuje czujniki, wyjście, sieć i LCD. Opis prób i rejestratora lokalnego znajduje się w audyt/AUDYT.md. Przed kompilacją po edycji interfejsu uruchom python3 tools/embed_web.py.

# 12. Ograniczenia

Nie potwierdzono poprawności pracy na fizycznym ESP32, LCD i instalacji. Termostat nie potwierdza stanu styków ani zapłonu kotła. Wariant BENCH nie steruje ogrzewaniem. Użytkownik odpowiada za dobór instalacji i niezależne zabezpieczenia kotła.

# 13. Diagnostyka i kody błędów

| Kod restartu ESP-IDF | Interpretacja |
|---:|---|
| 0 | Nieznana przyczyna |
| 1 | Włączenie zasilania |
| 2 | Reset zewnętrzny |
| 3 | Restart programowy |
| 4 | Panic / awaria programu |
| 5 | Watchdog przerwań |
| 6 | Watchdog zadania |
| 7 | Inny watchdog |
| 8 | Wybudzenie deep sleep |
| 9 | Brownout — niskie napięcie |
| 10 | Reset SDIO |
| 11 | USB |
| 12 | JTAG |
| 13 | eFuse |
| 14 | Zakłócenie zasilania |
| 15 | Zablokowanie CPU |



# Dodatek • historia pomiarów

# Historia SYNAPSE 2.0 RC1

Próbka co minutę, separator średnik, kropka dziesiętna. Wartość — oznacza brak pomiaru. nn_seq identyfikuje źródło prognozy, zwykle poprzednią minutę.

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
| `nn_zapis_nr` | numer zapisu sieci |
| `ai_wiek_s` | `aiAge` |
| `ai_ms` | `aiMs` |
| `uczenie` | `learning` |
| `problem_ai` | `aiProblem` |
| `powod` | `REASON` |
| `nn_seq` | próbka źródłowa |
| `nn_15_C` | prognoza +15 min |
| `nn_30_C` | prognoza +30 min |
| `nn_oceny` | liczba lokalnych ocen |
| `nn_mae30_C` | średni błąd 30 min |
