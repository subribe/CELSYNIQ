# SYNAPSE 2.0 RC1 • Wyniki prób

**Stan wydania** — skompilowano warianty CO ACTIVE i BENCH dla ESP32-S3. Symulacje wykonano na komputerze. Nie podłączano ESP32 ani kotła. Wersja wymaga nadzorowanych testów przed eksploatacją.

## Czy poprawiła się temperatura?

Porównanie pięciodobowych prób z nastawą 22°C i histerezą 1°C. Pominięto pierwszą dobę. Błąd oznacza średnią bezwzględną odległość od celu. Start oznacza przejście żądania CO z wyłączonego na włączone. Brak danych zewnętrznych w regulatorze.

| Otoczenie i zwłoka | Błąd 1.2 | Błąd 2.0 | Starty na dobę 1.2 | Starty na dobę 2.0 |
|---|---:|---:|---:|---:|
| +10°C, 15 min | 0,377°C | 0,123°C | 7,00 | 14,50 |
| +4°C, 15 min | 0,366°C | 0,152°C | 10,00 | 15,50 |
| −6°C, 30 min | 0,522°C | 0,412°C | 9,75 | 10,25 |

Przy +4°C czas poza pasmem ±0,3°C spadł z 53,3% do 11,7%. Przy −6°C nadal wyniósł 57,1%. Przy +10°C liczba żądań wzrosła ponad dwukrotnie. Kompromis wymaga sprawdzenia na konkretnej instalacji. W tych trzech próbach nie zarejestrowano zakończonych żądań krótszych niż 30 min. Osobny skok temperatury zakończył żądanie po minucie. Nie ma gwarancji minimalnego czasu pracy palnika.

## Harmonogram

W scenariuszu rozpoczynającym się przy 19,5°C i otoczeniu +4°C o 08.00 osiągnięto 22,02°C. Obniżka z 22 do 19°C weszła o 20.00. Osobno wykonano pięć poranków od startu symulacji przy 22°C. Dla każdej doby celem na 08.00 było 22°C.

| Otoczenie | Dzień 1 | Dzień 2 | Dzień 3 | Dzień 4 | Dzień 5 |
|---|---:|---:|---:|---:|---:|
| +10°C | 22,25 | 22,23 | 21,71 | 22,21 | 22,20 |
| +4°C | 22,00 | 21,94 | 22,14 | 22,15 | 22,14 |
| −6°C | 21,42 | 22,27 | 21,73 | 22,09 | 21,73 |

## Symulacja 365 dni

Przy stałych 22°C, zwłoce 15 minut i zmiennym otoczeniu od około −24 do +14°C średni błąd po pierwszej dobie wyniósł **0,281°C**. Temperatura była poza pasmem ±0,3°C przez 36,2% czasu. Zakres 20,86–22,22°C. Uzyskano 4582 żądania przez 364 doby, czyli 12,59 na dobę. Zarejestrowano 93 awanse i jeden powrót modelu. Pełny bufor miał 14 798 próbek. Ta próba nie osiągnęła projektowego celu 0,2°C. Ostatnie dostrojenie dotyczyło tylko podwyżek, które nie występują w tej próbie.

## Scenariusze graniczne

- Przy −30°C i opóźnieniu 30 min błąd wyniósł 0,96°C. Minimum 20,04°C. Przy +30°C regulator nie żądał ciepła. Bez chłodzenia pomieszczenie zbliżyło się do 30°C.
- Przy 72 godzinach bez reakcji na żądanie nie zatwierdzono żadnego przykładu. Żądanie pozostało aktywne. Sprawdzono także wznowienie nauki, podejrzenie niedoboru mocy, zatrzymany czujnik, przerwę i wzrost po wietrzeniu.
- W scenariuszu +4°C z odłączeniem wejścia pogody na 48 godzin uzyskano błąd 0,155°C. Test zmienia flagę i wartości, nie sprawdza fizycznego Wi-Fi ani brokera.
- Na regularnych sztucznych sygnałach rozpoznano okresy 7, 14 i 28 dni. Na rzeczywistych danych mogą powstawać mylne dopasowania.
- Sprawdzono blokadę poleceń AI w trybie ręcznym, OFF, brak SHT, zmianę doby, uszkodzony plik i przerwany zapis. Chromium z atrapą serwera sprawdziło szerokości 320–1280 px oraz kreator. Testy C++ uruchomiono też z ASan i UBSan bez kontroli wycieków.

## Metoda i powtarzalność

Symulator korzysta z funkcji sterowania ze źródeł projektu oraz sieci w zadaniu synchronicznym. Przekaźnik, pomiar i zegar są symulowane. Krok 2 s, czysty pomiar, ogrzewanie do 2,4°C/h przed stratami, stała strat 24 godziny, bezwładność instalacji 15 min. Jest to jeden uproszczony budynek. Wynik nie określa zużycia pelletu ani liczby rozpaleń. Testy sprzętowe i pomiar rzeczywistych czasów obliczeń pozostają otwarte.

Z katalogu projektu uruchom `bash tests/run.sh` oraz `python3 audyt/run.py .`. Roczny przebieg wykonuje `python3 audyt/run.py . year`. Dodatkowe przypadki to `extreme summer HA`. Skrypt składa test z konkretnych linii tej rewizji. Przy zmianach kodu sprawdź zakresy. rc.txt zawiera zbiorcze wyniki odniesienia z 1.2. Nowe wyniki zapisano w synapse.txt i year.txt.

## Plan odbioru na urządzeniu

1. **Stanowisko, minimum 24 h.** Odłącz sterowanie kotłem. Zacznij od BENCH. Sprawdź polaryzację, wyjście podczas resetu i zaniku zasilania, zegar bez sieci, utratę SHT41, brak pogody, OFF, tryb ręczny i zmianę harmonogramu przez północ. BENCH nie wywoła reakcji instalacji. Alarm braku wzrostu może być wtedy uzasadniony.
2. **Próba CO bez podłączonego kotła.** Po przejściu na CO ACTIVE ponownie sprawdź stan styków i OFF, działanie blokad, kontrolowane przywrócenie zasilania, alarm i powrót modelu. Potwierdź zgodność z wymaganiami konkretnego kotła.
3. **Próba nadzorowana.** Porównaj co najmniej tydzień podobnej pogody i nastaw. Zapisuj liczbę startów, najkrótszy postój, odchylenia przy podwyżkach i faktyczne zachowanie kotła. Przy błędnym sterowaniu przerwij próbę i przywróć sprawdzony regulator.
4. **30 dni i dłużej.** Sprawdź trend RAM, PSRAM, zapas stosu, czas planowania, zapis modelu, sezonowe przykłady, zmiany rytmu i liczbę alarmów. Rytm 28 dni wymaga obserwacji więcej niż jednego pełnego okresu.

Opcjonalny rejestrator na komputerze z Pythonem 3.9+ działa w zaufanej sieci lokalnej. Uruchom `python3 tools/monitor.py ADRES_IP`, zastępując ADRES_IP prywatnym adresem urządzenia. Kod wpisz w ukrytym monicie. Program odpytuje wyłącznie /api/state co minutę i dopisuje wybrane pola do synapse-pomiary.csv. Ctrl+C kończy pracę. Nie wymaga HA. Przy odłączeniu sieci powstaną luki. Nie rejestruje rzeczywistego stanu styków. Komunikacja HTTP nie jest szyfrowana. Nie publikuj pliku bez sprawdzenia jego zawartości.
