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
