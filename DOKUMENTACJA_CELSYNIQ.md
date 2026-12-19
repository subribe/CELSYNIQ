# CELSYNIQ HYST 2.0 RC1

Termostat pokojowy z regulacją dwustanową dla ESP32-S3 N16R8. Temperaturę i wilgotność mierzy SHT41, zegar DS3231 pozwala pracować bez sieci. Do regulacji wystarczy lokalny pomiar temperatury.

## Pierwsze uruchomienie

1. Odłącz obwód sterowania kotłem. Zacznij od **BENCH**. Ten wariant pokazuje żądanie CO, a wyjście GPIO16 utrzymuje w stanie nieaktywnym przy polaryzacji HIGH. Sprawdź zgodność modułu i styków także przy resecie oraz zaniku zasilania.
2. Przytrzymaj enkoder 5 sekund. Odczytaj adres IP i kod serwisowy. Bez routera użyj hotspotu CELSYNIQ-H-XXXXXX. Otwórz adres z LCD w przeglądarce. Konto administratora ma nazwę **admin**, hasłem jest kod serwisowy.
3. Sprawdź pomiar, datę, godzinę, korekty czujników oraz plan. W razie potrzeby zapisz czas telefonu. Nowe urządzenie uruchamia harmonogram. Przy rozpoznaniu nieobsługiwanego trybu z poprzednich ustawień urządzenie przechodzi w OFF.
4. Sprawdź wyłączenie, ponowne załączenie po postoju, wykrycie wietrzenia i anulowanie. Wariant **CO** może uruchomić przekaźnik po starcie. Zanim podłączysz urządzenie do kotła, powtórz próbę na odłączonych stykach. Użyj właściwego dla kotła styku bezpotencjałowego.
5. Przy porównywaniu dwóch sterowników podłącz do kotła tylko jeden z nich. Drugi może pracować w BENCH. Liczniki pokazują żądania termostatu. Kocioł może rozpalić palnik kilkukrotnie w czasie jednego żądania.

## Tryby i harmonogram

- **Harmonogram** pobiera nastawę i histerezę dla bieżącej minuty. Przy nastawie 22°C i histerezie 0,5°C start jest możliwy przy 21,5°C lub niżej. Wyłączenie następuje przy 22°C lub wyżej. Pomiędzy progami pozostaje poprzedni stan. Blokady mają pierwszeństwo.
- **Manualny** utrzymuje ręczną nastawę z osobną histerezą. Obrót enkodera zmienia nastawę co 0,5°C. Kliknięcie wraca z tego trybu do harmonogramu.
- **OFF** wyłącza żądanie CO. W harmonogramie kliknięcie enkodera rozpoczyna odliczanie 30 sekund. Ponowne kliknięcie lub obrót anuluje odliczanie. Kliknięcie w OFF wznawia harmonogram. OFF z panelu lub MQTT działa bez odliczania.
- W menu enkodera sprawdzisz Wi-Fi, kod i czas. Przytrzymanie przez 5 sekund zamyka menu. W panelu można wybrać jasność pracy, przyciemnienie i czas bezczynności.

Wpisz do 24 przedziałów. Pokryj całą dobę dokładnie raz. Kolejne wartości oznaczają godziny, temperaturę 5–35°C i histerezę 0,1–5°C. Stosuj kropkę dziesiętną. Przykład planu do porównań

    00:00-06:00,22,0.5
    06:00-08:00,22,1
    08:00-16:00,21.5,1
    16:00-19:30,22,1
    19:30-00:00,22,0.5

Szybka konfiguracja tworzy dwa przedziały z histerezą 1°C i po potwierdzeniu włącza harmonogram. Wpisz powyższy plan w edytorze zaawansowanym, jeżeli chcesz zachować dwie różne histerezy. Zapis planu zaawansowanego nie zmienia trybu.

## Zabezpieczenia i wietrzenie

- Minimalny postój przekaźnika obowiązuje również po uruchomieniu. Domyślnie trwa 5 minut, zakres to 1–120 minut. Nie zastępuje zabezpieczeń kotła.
- Nieprawidłowy pomiar wewnętrzny lub brak aktualizacji przez ponad 10 sekund blokuje CO. Odliczanie OFF nie omija tej ochrony. Temperatura o 1°C ponad nastawę wymusza wyłączenie również podczas odliczania.
- Detektor sprawdza temperaturę i wilgotność co 10 sekund w obu trybach grzania. Przy aktywnej detekcji zwykły start czeka 30 sekund na potwierdzenie. Podejrzenie wietrzenia może wstrzymać start na 2 minuty. Potwierdzenie rozłącza przekaźnik.
- Domyślna przerwa trwa 60 minut. Ustaw ją w zakresie 5–60 minut. Jeżeli nadal trwa wymiana powietrza, przerwa może rosnąć co 10 minut łącznie o dodatkową godzinę. Anuluj ją w panelu lub kliknięciem enkodera.
- Przy spadku do wyższej z wartości 12°C i nastawy pomniejszonej o 4°C ochrona przed wychłodzeniem kończy wietrzenie. Minimalny postój nadal obowiązuje. Podczas stabilizacji sterowanie działa według histerezy.
- Ostrzeżenie o długim braku wzrostu temperatury albo stałym odczycie czujnika wymaga kontroli ogrzewania i SHT41. Szybki wzrost po wyłączeniu jest informacją diagnostyczną. Sam nie zmienia progów.

## Sieć, zegar i dane

Wi-Fi i MQTT skonfiguruj w Ustawieniach. Po 30 sekundach stabilnego połączenia hotspot się wyłącza. Zwarcie wejścia resetu Wi-Fi GPIO7 do GND na 4 sekundy usuwa zapisane dane sieci bez kasowania planu. Korzystaj z zaufanej sieci lokalnej. Panel HTTP i MQTT nie szyfrują transmisji.

Zegar DS3231 pracuje lokalnie. Brak poprawnej godziny pozostawia ostatni cel, a po zimnym starcie 21°C i histerezę 1°C. Sprawdź czas po zmianie sezonowej. Ręczna zmiana godziny blokuje automatyczne nadpisanie. Synchronizacja NTP pozwala ponownie ustawić czas z sieci.

W Diagnostyce sprawdzisz watchdog, stan czujników, pamięć, pracę przekaźnika i łączność. CSV przechowuje do 720 minutowych próbek w RAM, zależnie od dostępnej PSRAM. Pobierz go przed restartem. Dziennik w zakładce Sterowanie ma limit 64 KiB w LittleFS i awaryjną pamięć RAM. Eksport kopii ustawień zawiera hasła i kod serwisowy. Przechowuj go prywatnie. Import formatu 11 wymaga OFF i kodu serwisowego, przywraca ustawienia i restartuje urządzenie w OFF.

## Home Assistant i dwa termostaty

1. Włącz integrację MQTT i automatyczne wykrywanie w Home Assistant. W każdym termostacie podaj adres brokera, port, konto i hasło. Zapisz różne nazwy, np. Salon i Salon HYST. Na HYST włącz MQTT Discovery.
2. Otwórz integrację MQTT i sprawdź obie karty urządzeń. HYST używa identyfikatora celsyniq_hyst_XXXXXX z końcówką MAC, również jako identyfikatora klienta MQTT. Tematy sterowania i dostępności mają osobną bazę. Domyślny przykład to home/thermostat/celsyniq_hyst_123456. Dokładną bazę odczytaj z panelu. Dotychczasowy sterownik ma inny prefiks identyfikatora. Sprawdź również nazwy encji użytych w automatyzacjach.
3. Na karcie klimatu auto uruchamia Harmonogram, heat oznacza tryb Manualny, a off wyłącza CO. Zmiana nastawy przełącza na Manualny i jest odrzucana w OFF. Dostępny jest także selektor trybu. Wysyłaj polecenia bez retain. Do bazy dodaj /mode/set dla trybu i /setpoint/set dla temperatury. Stan zbiorczy znajdziesz pod /state, dostępność pod /availability.
4. Dla ikony HA skopiuj z panelu osobną automatyzację heartbeat lub zmień temat w heartbeat.yaml. Publikuje online co 30 sekund na bazę z końcówką /ha/heartbeat. Sygnał wygasa po 90 sekundach. Jego brak nie blokuje ogrzewania.
5. Oba termostaty mogą odbierać te same pomiary z celsyniq/outdoor/set. Wybierz jeden przykład YAML dla temperatury lub temperatury i wilgotności. Podstaw nazwy encji i sprawdź daty ostatniego raportu. Przy różnych czujnikach ustaw osobne tematy. Nie duplikuj automatyzacji publikującej te same dane.
6. Przy odłączonym kotle zmień na chwilę tryb HYST i sprawdź, czy drugi termostat zachował swój tryb. Przy braku encji sprawdź bazę, uprawnienia brokera i użyj ponownego wykrywania z Diagnostyki. Telemetria okresowa działa co 30, 15 lub 10 sekund zależnie od ustawienia.

## Kompilacja i instalacja przez USB

Otwórz CELSYNIQ/CELSYNIQ.ino w Arduino IDE 2.x. Do kompilacji użyto Arduino-ESP32 3.3.7. Zainstaluj biblioteki z LIBRARIES.txt. Wybierz ESP32S3 Dev Module, 16 MB Flash, OPI PSRAM, USB CDC On Boot Enabled. Pozostaw dołączony partitions.csv, z jedną partycją factory. Nie kasuj całej pamięci przy aktualizacji. Przed zmianą wykonaj kopię ustawień i historii.

W pliku BuildConfig.h wartość CELSYNIQ_BENCH_ONLY równa 1 wybiera BENCH (domyślnie). Wartość 0 wybiera CO z aktywnym przekaźnikiem. Można także przekazać tę definicję kompilatorowi. Zmieniając panel web/index.html, odtwórz osadzoną stronę poleceniem python3 tools/embed_web.py przed kompilacją.

Pliki APP_ONLY są obrazami samej aplikacji dla zgodnej partycji factory pod adresem 0x10000. Nowa płytka potrzebuje również bootloadera i tablicy partycji. Do pierwszej instalacji użyj szkicu w Arduino IDE. Odłącz obwód grzewczy podczas programowania. Zanim podłączysz kocioł, zweryfikuj prawidłowe wyjście oraz wariant firmware w Diagnostyce.
