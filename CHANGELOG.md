# CLASSIC 1.2.0 • 27.12.2026

- Enkoder otwiera cztery strony serwisowe. Kliknięcie zmienia strony, obrót wybiera rodzaj resetu, potwierdzenie zaczyna się od NIE. GPIO7 jest wolne.
- Osobny reset Wi-Fi i reset fabryczny. Reset fabryczny rozpoczyna się od wyłączenia CO. Usunięcie starych danych migracji i dziennika odbywa się przed uruchomieniem regulacji.
- Strona ogrzewania pokazuje czas do końca minimalnego postoju lub pracy, stan wyjścia, histerezę i statystyki dobowe.
- Migający OFF od rozpoczęcia odroczenia. Stały OFF po upływie 30 s. Pierwszy obrót anulujący odroczenie nie zmienia nastawy.
- WebGUI grupuje zmiany temperatury w odstępie 1,5 s, obsługuje przytrzymanie i czeka na potwierdzenie temperatury. Zastosowanie trybu anuluje niewysłaną nastawę. Usunięto powiadomienia sukcesu przy regulacji temperatury. Pytanie przy histerezie powyżej 2°C.
- Zaktualizowano instrukcje, dokumentację w urządzeniu i testy. Format ustawień, schemat partycji i identyfikatory MQTT jak w 1.1.0.

# CLASSIC 1.1.0 • 19.12.2026

- LCD 320 × 170 ze statycznym grafitowo-granatowym tłem. Nowa typografia, osobne ikony temperatury zadanej i zewnętrznej, sygnalizacja błędu SHT41.
- Ekran główny bez zegara, wilgotności, podpisów trybu i odliczania. AUTO bez ikony, dłoń w trybie ręcznym, animowany płomień i oczekiwanie. Otwarte okno z ruchem powietrza i bieżącymi pomiarami.
- WebGUI z uproszczonym znakiem tekstowym, stopką autora i wersją tylko w Informacjach. Usunięto temat bazowy z Informacji. Zachowano tematy i identyfikatory MQTT. Nazwa fabryczna urządzenia HA to CELSYNIQ CLASSIC. Nazwy własne zostają.
- Odświeżanie YAML po zmianach ustawień, planu i sieci. Poprawiony komunikat o braku pogody. Precyzja pomiarów temperatur i wilgotności w MQTT do jednego miejsca, bez zmiany dokładności regulatora.
- Kompilacja Custom. Zachowano partycje, format zapisu i sterowanie CO wersji 1.0.0. Aktualizacja dokumentacji i testów.

# CLASSIC 1.0.0 • 19.12.2026

- Klasyczna histereza, tryby Harmonogram, Manualny i OFF. Usunięto sterowanie predykcyjne, uczenie, wilgotność zewnętrzną, trendy 5/15/30 min i detekcję dodatkowego źródła ciepła.
- Jedna kompilacja z aktywnym GPIO16. Pierwsze uruchomienie CLASSIC w OFF. Priorytet OFF i błędów czujnika, limit ON, czas pracy i postoju.
- Zachowano stylistykę LCD i WebGUI RC1. Ukrywanie brakujących danych zewnętrznych. Obsługa polskich znaków, wygładzanie LCD, PWM i tryb spoczynkowy.
- Plan tygodniowy z walidacją i podglądem. Ręczne ustawianie RTC i asynchroniczne NTP.
- Lokalne wykrywanie wietrzenia, odliczanie 30 s przed OFF z enkodera i anulowanie.
- Osobne zadania regulacji, LCD i sieci. Watchdog, wymiana danych przez kolejki i migawki. Reset Wi-Fi po 4 s.
- MQTT Discovery, pełny MAC, zgłaszanie braku pomiarów, heartbeat HA, test brokera, YAML temperatury zewnętrznej i planu.
- Dziennik decyzji, diagnostyka, historia CSV i przywracanie kopii JSON regulatora w OFF. Dane logowania pozostają na płytce.
- WebGUI bez logowania. Dokumentacja w plikach oraz w zakładce Dokumentacja.
