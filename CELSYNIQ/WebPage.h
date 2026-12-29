#pragma once
static const char WEB[] PROGMEM=R"CEL(<!doctype html>
<html lang="pl"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="color-scheme" content="dark light"><title>CELSYNIQ</title>
<style>
:root{color-scheme:dark;--bg:#0b1016;--panel:#141d26;--panel2:#1b2731;--line:#2b3b48;--fg:#edf3f7;--muted:#a3b2bf;--accent:#65dcb6;--heat:#ffae66;--blue:#85bce9;--bad:#fa8b86;--shadow:0 10px 40px #0002}*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.5 system-ui,-apple-system,Segoe UI,sans-serif}main,header,nav,footer{max-width:1180px;margin:auto;padding:16px 24px}header{display:flex;align-items:center;gap:18px;padding-top:14px;padding-bottom:8px;min-height:110px}.brandLogo{width:112px;height:112px;object-fit:contain;display:block}.logoLight{display:none}:root[data-theme=light] .logoDark{display:none}:root[data-theme=light] .logoLight{display:block}@media(prefers-color-scheme:light){:root:not([data-theme=dark]):not([data-theme=light]) .logoDark{display:none}:root:not([data-theme=dark]):not([data-theme=light]) .logoLight{display:block}}.spacer{flex:1}.status{font-size:13px;color:var(--accent);font-weight:650}nav{display:flex;gap:5px;overflow:auto;white-space:nowrap;position:sticky;top:0;background:var(--bg);z-index:2;border-bottom:1px solid var(--line);padding-top:8px;padding-bottom:8px}nav button{background:transparent;border:0;color:var(--muted);padding:10px 15px;border-radius:8px}nav button.active{background:var(--panel2);color:var(--accent)}button,input,select,textarea{font:inherit;color:var(--fg);border:1px solid var(--line);border-radius:8px;background:var(--panel2);padding:10px 12px}button{cursor:pointer;font-weight:600;transition:background .15s}button:hover{background:#30434e}button:disabled{opacity:.55;cursor:not-allowed}button.primary{background:#24644f;border-color:#368367;color:#e8fff5}button.danger{border-color:#884c49;color:var(--bad)}a{color:var(--blue)}.grid{display:grid;grid-template-columns:repeat(12,minmax(0,1fr));gap:14px}.card{grid-column:span 6;min-width:0;background:var(--panel);border:1px solid var(--line);border-radius:16px;padding:20px;box-shadow:var(--shadow)}.full{grid-column:1/-1}.third{grid-column:span 4}.quarter{grid-column:span 3}h1{font-size:24px;letter-spacing:-.6px;margin:0 0 15px}h2{font-size:17px;margin:0 0 12px}h3{font-size:15px;margin:18px 0 8px}p{margin:8px 0;color:var(--muted)}small,.muted{color:var(--muted)}.value{font-size:30px;font-weight:600;letter-spacing:-1px;font-variant-numeric:tabular-nums}.big{font-size:clamp(42px,8vw,78px);font-weight:550;letter-spacing:-3px;line-height:1.1}.target{font-size:42px;letter-spacing:-2px;font-weight:600}.room{display:flex;align-items:center;gap:20px;flex-wrap:wrap}.room>div{flex:1;min-width:125px}.targetPanel{background:var(--panel2);border-radius:13px;padding:14px;text-align:center}.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap}.row>*{min-width:0}.row.between{justify-content:space-between}.accent{color:var(--accent)}.heat{color:var(--heat)}.bad{color:var(--bad)}.blue{color:var(--blue)}.label{font-size:12px;color:var(--muted);text-transform:uppercase;letter-spacing:.8px}.notice{border-left:3px solid var(--heat);background:var(--panel);padding:12px 16px;margin-bottom:14px;color:var(--fg);border-radius:6px}.hide,[hidden]{display:none!important}.formrow{display:grid;grid-template-columns:minmax(0,1fr) minmax(100px,180px) auto;gap:8px;align-items:center;padding:10px 0;border-bottom:1px solid var(--line)}.formrow:last-child{border-bottom:0}.fieldmain{min-width:0;display:grid;gap:4px}.fieldmain label{font-weight:600;overflow-wrap:anywhere}.fielddesc{grid-column:1/-1;font-size:12px;color:var(--muted);line-height:1.4;margin-top:-3px}.formrow input,.formrow select{width:100%;min-width:0}.formrow input[type=checkbox]{width:24px;height:24px;justify-self:end;accent-color:var(--accent)}textarea{width:100%;min-height:110px;resize:vertical;font:13px/1.45 ui-monospace,Consolas,monospace}pre{white-space:pre-wrap;overflow-wrap:anywhere;background:var(--bg);padding:14px;border:1px solid var(--line);border-radius:8px;font-size:12px;line-height:1.5}details{border-bottom:1px solid var(--line);padding:12px 0}details summary{cursor:pointer;font-weight:650}details:last-child{border:0}.kv{display:grid;grid-template-columns:1fr 1fr;gap:6px 12px;align-items:baseline}.kv span:nth-child(odd){color:var(--muted);overflow-wrap:anywhere}.kv span:nth-child(even){text-align:right;font-variant-numeric:tabular-nums;overflow-wrap:anywhere}.chart{width:100%;height:auto;min-height:150px;display:block}.meter{height:7px;background:var(--line);border-radius:20px;overflow:hidden;margin:12px 0}.meter i{height:100%;display:block;background:var(--accent);border-radius:20px}.fields{display:grid;gap:12px;grid-template-columns:1fr 1fr}.fields label{display:grid;gap:5px;color:var(--muted)}.fields input{width:100%}.fields .wide{grid-column:1/-1}.decisionList{display:grid;gap:8px}.decision{padding:10px 12px;background:var(--panel2);border:1px solid var(--line);border-radius:10px}.decision strong{display:block}.decision small{display:block;margin-top:3px}.pill{display:inline-block;padding:3px 8px;border-radius:999px;background:var(--panel2);border:1px solid var(--line);font-size:12px;color:var(--muted)}footer{color:var(--muted);font-size:12px;border-top:1px solid var(--line);margin-top:24px}dialog{max-width:420px;width:calc(100% - 32px);border:1px solid var(--line);border-radius:16px;background:var(--panel);color:var(--fg);padding:22px;box-shadow:var(--shadow)}dialog::backdrop{background:#0009;backdrop-filter:blur(3px)}dialog input{width:100%;margin:8px 0 14px}.toast{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);background:var(--panel2);padding:12px 18px;border:1px solid var(--line);border-radius:10px;box-shadow:var(--shadow);z-index:5;max-width:92vw;white-space:pre-line}.tabs section{display:none}.tabs section.active{display:block}.linkrow{display:flex;gap:12px;flex-wrap:wrap;align-items:center}.subtlebox{padding:12px 14px;background:var(--panel2);border-radius:10px;margin-top:10px}.statusline{font-size:13px;color:var(--muted)}@media(max-width:720px){main,header,nav,footer{padding-left:12px;padding-right:12px}.brandLogo{width:88px;height:88px}.card,.third{grid-column:1/-1}.quarter{grid-column:span 6}.card{padding:16px}.formrow{grid-template-columns:1fr 100px auto;gap:6px}.formrow button{padding:9px 8px}.fields{grid-template-columns:1fr}.big{letter-spacing:-2px}}@media(prefers-color-scheme:light){:root:not([data-theme=dark]){color-scheme:light;--bg:#eef3f6;--panel:#fff;--panel2:#e8f0f3;--line:#cbd9df;--fg:#182831;--muted:#526775;--accent:#187859;--heat:#a84e12;--blue:#236ea0;--bad:#a42e31;--shadow:0 5px 20px #3353660a}button:hover{background:#d8e6e9}}:root[data-theme=light]{color-scheme:light;--bg:#eef3f6;--panel:#fff;--panel2:#e8f0f3;--line:#cbd9df;--fg:#182831;--muted:#526775;--accent:#187859;--heat:#a84e12;--blue:#236ea0;--bad:#a42e31;--shadow:0 5px 20px #3353660a}
dialog.wideDialog{width:min(920px,94vw);max-width:94vw;max-height:88vh;border:1px solid var(--line);border-radius:16px;background:var(--panel);color:var(--fg);padding:20px;box-shadow:var(--shadow)}dialog.wideDialog::backdrop{background:#0009}.dialogHeader{display:flex;align-items:center;justify-content:space-between;gap:12px}.decisionScroll{max-height:65vh;overflow-y:auto;overscroll-behavior:contain;border:1px solid var(--line);border-radius:10px;padding:10px}.problemNotice{border-left-color:var(--bad)}.logMeta{font-size:12px;color:var(--muted);margin:8px 0 12px}
.nnBrand{letter-spacing:.09em;color:var(--accent);font-weight:700;font-size:13px}
.nnHero{background:linear-gradient(112deg,var(--panel),var(--panel2))}
.nnForecast{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));margin:24px 0;color:var(--muted);font-size:clamp(12px,2vw,16px)}
.nnForecast strong{display:block;color:var(--accent);font-size:clamp(15px,4.6vw,40px);font-variant-numeric:tabular-nums;margin-top:5px}
.nnForecast div:first-child strong{color:var(--fg)}.nnTrack{overflow:hidden;height:9px;background:var(--panel2);border-radius:8px;margin:9px 0 20px}
.nnTrack i{display:block;height:100%;background:var(--accent);border-radius:8px}#nnRefBar{background:var(--blue)}
#nnSaveInfo{display:block;margin-top:10px}#nnState{color:var(--accent)}
input[type=file]{display:block;width:100%;max-width:100%;min-width:0;margin:12px 0}#nnResult{overflow-wrap:anywhere}
.inputs{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(190px,100%),1fr));gap:12px;margin:12px 0 20px}
.inputs input{display:block;width:100%;margin-top:5px}.inputs input[type=checkbox]{width:24px;height:24px;accent-color:var(--accent)}
.day{display:flex;padding:2px;gap:1px}.day b{width:26px}.day button{min-width:0;border:0;padding:0;overflow:hidden;height:34px;color:white;font-size:12px;border-radius:4px}
#toast{position:fixed;bottom:15px;left:50%;transform:translateX(-50%);padding:12px 18px;font-weight:600;background:var(--accent);color:var(--bg);border-radius:8px;z-index:20}
#planError{color:var(--bad)}pre{white-space:pre-wrap;overflow-wrap:anywhere;font:inherit}#events,#yaml,#beat,#sendPlan{font:13px/1.6 monospace;max-height:430px;overflow:auto}#details .row{padding:5px;border-bottom:1px solid var(--line)}
#schedule{width:100%;font:15px/1.5 monospace}#roomTemp{font-size:clamp(34px,6vw,78px)}#target{font-size:clamp(32px,5vw,62px)}
nav{display:flex;flex-wrap:wrap}#id{overflow-wrap:anywhere}.inputs label{min-width:0}.row{flex-wrap:wrap}#dt{max-width:100%}#docs pre{max-width:100%}
</style></head><body>
<header><strong style="letter-spacing:1.6px;color:var(--accent);font-size:17px">CELSYNIQ</strong><div class="spacer"></div><span class="status" id="connection">Łączenie…</span><button id="theme" title="Motyw interfejsu" aria-label="Zmień motyw">◐</button></header><nav><button class="active" data-tab="overview">Przegląd</button><button  data-tab="plan">Harmonogram</button><button  data-tab="settings">Ustawienia</button><button  data-tab="diag">Diagnostyka</button><button  data-tab="docs">Dokumentacja</button><button  data-tab="about">Informacje</button></nav><main class="tabs"><section class="active" id="overview"><div class="row between"><h1>Ogrzewanie</h1></div><div class="grid"><div class="card full"><div class="row between"><span class="label">Warunki w domu</span><span id="reg" class="accent">—</span></div><div class="room"><div><div class="big" id="roomTemp">—</div><p><span id="hum">—</span> wilgotności · <span id="outTemp">—</span></p><div class="heat" id="relayState">—</div></div><div class="targetPanel"><div class="label">Temperatura zadana</div><div class="target" id="target">—</div><div class="row" style="justify-content:center"><button id="minus" aria-label="Zmniejsz temperaturę">−</button><button id="plus" aria-label="Zwiększ temperaturę">+</button></div><p id="modeLabel">—</p></div></div><hr style="border:0;border-top:1px solid var(--line)"><div class="row"><label for="mode">Tryb pracy</label><select id="mode"><option>Harmonogram</option><option>Manualny</option><option>OFF</option></select><button class="primary" id="setMode">Zastosuj</button><button id="cancelVent" hidden>Anuluj wietrzenie</button></div></div><div class="card quarter"><div class="label">Żądanie CO dziś</div><div class="value" id="today"></div></div><div class="card quarter"><div class="label">Cykle dzisiaj</div><div class="value" id="cycles"></div></div><div class="card quarter"><div class="label">Histereza</div><div class="value" id="hyst"></div></div><div class="card quarter"><div class="label">Home Assistant</div><div class="value" id="ha"></div></div>
<div class="card full"><h2>Ostatnia decyzja regulatora</h2><p id="reason"></p><div class="row"><button data-force="AUTO">Zwolnij wymuszenie</button><button data-force="OFF">Blokuj CO</button><button data-force="ON">Wymuś ON do 10 min</button></div></div></div></section>
<section id="plan"><h1>Harmonogram tygodniowy</h1><div class="grid"><div class="card full">
<p>Godziny, temperatura, histereza, opcjonalne dni. P, W, Ś, C, PT, S, N. Wpis z dniem ma pierwszeństwo. Przykład wyjątku <code>06:00-12:00,23,0.3,P</code></p>
<textarea id="schedule" rows="8" spellcheck="false"></textarea><p id="planError"></p>
<div class="row"><button class="primary" id="savePlan">Zapisz harmonogram</button><button id="reload">Wczytaj z termostatu</button></div>
<h2>Podgląd tygodnia</h2><div id="week"></div><p id="slot">Wybierz przedział, aby sprawdzić temperaturę i histerezę.</p></div>
<div class="card full"><h2>Zegar</h2><p id="time"></p><div class="row"><input type="datetime-local" id="dt"><button id="setTime">Zapisz RTC</button><button id="local">Ustaw z telefonu</button><button data-key="syncTime">Synchronizuj NTP</button></div><p>Ręczny zapis wyłącza NTP.</p></div></div></section>
<section id="settings"><h1>Ustawienia</h1><div class="grid" id="settingsGrid"></div>
<h2>Sieć i MQTT</h2><div class="card full"><div class="inputs" id="net"></div><p>Puste hasło pozostawia zapisane dane.</p><div class="row"><button id="test">Testuj MQTT</button><button class="primary" id="network">Zapisz sieć</button></div></div></section>
<section id="diag"><h1>Diagnostyka i serwis</h1><div class="grid"><div class="card"><h2>Urządzenie</h2><div id="details"></div></div><div class="card"><h2>Dane i serwis</h2>
<p><a href="/api/history.csv">Pobierz historię CSV</a></p><button id="backup">Pobierz kopię ustawień</button><input id="file" type="file" accept=".json"><button id="restore">Przywróć ustawienia w OFF</button><p>Kopia obejmuje regulator i plan. Sieć i hasła zostają na urządzeniu.</p>
<div class="row"><button data-key="discovery">Ponów wykrywanie HA</button><button data-key="restart">Restart w OFF</button><button class="danger" data-key="resetWifi">Reset Wi-Fi</button></div></div>
<div class="card full"><h2>Dziennik decyzji</h2><button id="logs">Odśwież dziennik</button><pre id="events"></pre></div></div></section>
<section id="docs"><h1>Dokumentacja</h1><div class="grid"><div class="card full"><pre>CELSYNIQ • 27.12.2026
Termostat pokojowy ESP32-S3 N16R8

PIERWSZY START
Wyjście CO jest fizycznie aktywne, GPIO16 HIGH oznacza żądanie grzania. Pierwsze uruchomienie CLASSIC zaczyna się w OFF. Sprawdź odczyt, zegar, harmonogram, korekty i polaryzację przy odłączonym wejściu kotła. Wybierz Harmonogram lub Manualny. Kolejny restart odtwarza zapisany tryb bez wymuszenia. Zapis po zmianie następuje po około 1,2 s, OFF jest zapisywany od razu. Po starcie obowiązuje minimalny postój.

SIEĆ
MENU SERWISOWE
Przytrzymaj enkoder 5 s i puść. Krótkie kliknięcia przełączają strony 1 → 2 → 3 → 4 → 1. Numer jest w prawym dolnym rogu. Przytrzymanie 2 s lub 30 s bezczynności zamyka menu. Regulacja działa w tle.
1/4 System • IP, SSID, sygnał, HA, MQTT lub hasło hotspotu, data i czas.
2/4 Ogrzewanie • blokada w minutach i sekundach, stan wyjścia CO, aktywna histereza, czas grzania i liczba załączeń dzisiaj. Przy OFF przekaźnika licznik dotyczy minimalnego postoju, przy ON minimalnej pracy. Zero nie oznacza żądania grzania. Liczniki dobowe zerują się po restarcie i po zmianie daty. Bez zegara pokazują dane od startu.
3/4 Informacje • wersja, twórca, kontakt i oznaczenie licencji. Pełny tekst w LICENSE.
4/4 Reset • początkowo bez zaznaczenia. Obrót w prawo wybiera najpierw reset Wi-Fi, następnie ustawienia fabryczne. W lewo cofasz wybór. Kliknij, aby otworzyć pytanie. Domyślne NIE zamyka menu bez zmian. Obróć w prawo na TAK i kliknij, aby wykonać reset.
Reset Wi-Fi usuwa zapisany SSID i hasło sieci domowej. Pozostawia ustawienia regulatora i MQTT. Hotspot wystartuje bez restartu. Reset Wi-Fi dostępny też w WebGUI w zakładce Diagnostyka i serwis.
Reset fabryczny wyłącza CO i uruchamia urządzenie ponownie w OFF. Kasuje dane sieci, MQTT, konfigurację HA w termostacie, korekty, własny plan, ustawienia, liczniki i dziennik. Przywraca domyślny plan i generuje nowe hasło hotspotu. Nie kasuje zegara sprzętowego, danych na brokerze ani encji i automatyzacji na serwerze HA. Przed ponownym podłączeniem sprawdź zachowane polecenia MQTT i automatykę.
Bez sieci urządzenie udostępnia CELSYNIQ-&lt;MAC&gt;. Wejdź na http://192.168.4.1 i otwórz Ustawienia. Po połączeniu korzystaj z IP widocznego na LCD. Po 20 s bez połączenia hotspot uruchamia się także bez kasowania danych Wi-Fi. Panel nie wymaga hasła. Każdy z dostępem do niego może zmieniać nastawy. Używaj zaufanej sieci lokalnej.
Zapisz adres brokera, port, użytkownika i hasło. Test MQTT sprawdza aktualne dane z formularza. Wykrywanie Home Assistant korzysta z prefiksu homeassistant. Znacznik HA wymaga automatyzacji heartbeat co 30 s i znika po 90 s ciszy. Sam MQTT nie potwierdza działania HA.

OBSŁUGA
Obrót w aktywnym trybie przechodzi do ręcznej nastawy co 0,5°C. Kliknięcie w Manualnym wraca do planu. Kliknięcie w Harmonogramie natychmiast wyświetla migający OFF na 30 s. W tym czasie przekaźnik może nadal grzać. Stały OFF oznacza zakończenie odliczania. Kolejne naciśnięcie lub obrót anuluje odliczanie. Kliknięcie w OFF wznawia poprzedni tryb. Podczas wietrzenia kliknięcie anuluje blokadę. OFF z WWW lub MQTT działa bez odliczania. Przyciski + i − w WebGUI ustawiają tryb ręczny, również z OFF. Kliknięcie zmienia podgląd o 0,1°C, przytrzymanie powtarza krok. Po 1,5 s od ostatniej zmiany wysyłana jest końcowa wartość. Zastosowanie trybu anuluje oczekującą edycję. Jeśli przez 10 s po wysłaniu nie ma potwierdzenia, sprawdź wskazanie termostatu. Dla histerezy powyżej 2°C WebGUI pyta o potwierdzenie przy zapisie regulacji lub planu.
EKRAN LCD
Duże cyfry pokazują temperaturę w domu. Kolor niebieski oznacza odczyt na progu załączenia lub niższy, czerwony powyżej nastawy plus histereza, zielony pozostałe wartości. Kolor jest wskazówką. Płomień pokazuje rzeczywiste żądanie CO. Szara pulsująca ikona oznacza oczekiwanie, również podczas postoju. Dłoń oznacza tryb ręczny. W Harmonogramie nie ma ikony trybu. OFF zastępuje nastawę po lewej. Brak pomiaru wewnętrznego sygnalizują kreski i trójkąt ostrzegawczy.
Po prawej widnieje aktualny pomiar zewnętrzny, jeśli jest dostępny. Otwarte okno oznacza wietrzenie. Pod nim widać odczyt w domu oraz opcjonalny odczyt na zewnątrz. Kliknięcie kasuje wietrzenie. Czasy blokad i odliczanie sprawdzisz w Przeglądzie. Godzina pozostaje w menu serwisowym. Wilgotność sprawdzisz w WebGUI i HA.
LCD wygładza ostatnią cyfrę. Sterownik używa aktualnego pomiaru po korekcie. Jasność zwykłą i spoczynkową ustawisz niezależnie.

REGULACJA
Włączenie przy temperaturze zadanej minus histereza, wyłączenie po osiągnięciu zadanej. Minimalny postój domyślnie 5 min. Minimalna praca 1 min może przedłużyć żądanie tylko poniżej zadanej +0,2°C. Ustaw 0 min, aby wyłączać dokładnie na progu. Brak czasu w Harmonogramie uruchamia nastawę ręczną do odzyskania zegara. Ustawienie czasu z telefonu wyłącza NTP. Synchronizacja NTP wymaga Wi-Fi, a jej potwierdzenie pojawia się po odpowiedzi serwera.
Wymuszenie ON trwa do 10 min od komendy. Respektuje postój i kończy się najpóźniej przy zadanej +0,5°C lub 35°C. Po jego zakończeniu ponownie działa regulator. Wymuszenie OFF blokuje wyjście do zwolnienia, zmiany trybu, ręcznej zmiany nastawy lub restartu. Do trwałego wyłączenia użyj trybu OFF. Awaria SHT41 i OFF wyłączają CO. Termostat sygnalizuje stan wyjścia, nie potwierdza zapłonu kotła.

HARMONOGRAM
Jedna linia na przedział. Początek włącznie, koniec wyłącznie. Temperatura 5–35°C, histereza 0,1–5°C. Stosuj kropkę dziesiętną. Maksymalnie 64 wpisy i 1799 bajtów. Linie zaczynające się od # to komentarze.

00:00-06:00,19,0.3
06:00-12:00,22,0.3
12:00-00:00,21,0.3
06:00-09:00,23,0.3,P
06:00-12:00,20,0.3,S,N

P poniedziałek, W wtorek, Ś lub SR środa, C czwartek, PT piątek, S sobota, N niedziela. Brak dnia oznacza bazę codzienną. Wyjątki mają pierwszeństwo niezależnie od kolejności. W poniedziałek o 09:00 wraca 22°C. Dzień oznacza początek odcinka przez północ. Równe godziny oznaczają całą dobę. Luki i konflikty tego samego priorytetu blokują zapis. Zapis nie zmienia trybu.

WIETRZENIE
Wykrywanie korzysta z temperatury i wilgotności w domu. Szybki spadek może wstrzymać start na maksymalnie 2 min podczas potwierdzania. Po potwierdzeniu CO wyłącza się domyślnie na 60 min. Dalszy spadek może wydłużyć blokadę o kolejne odcinki po 10 min, łącznie do 60 min dodatkowo. Blokada ustępuje przy większej z wartości 12°C i zadana minus 3°C. To detekcja pośrednia. Możesz ją anulować lub wyłączyć.

TEMPERATURA ZEWNĘTRZNA
Funkcja opcjonalna. W Ustawieniach włącz temperaturę z HA i podaj encję i temat. Po zapisie generator aktualizuje się automatycznie. Skopiuj YAML z Dokumentacji. Wymagany aktualny zegar i JSON z temperature, valid oraz measured_at (czas Unix w sekundach). Limit wieku domyślnie 30 min, limit ciszy 300 s. Starszy, błędny lub brakujący pomiar znika z LCD. Ta wartość nie wpływa na grzanie.

HOME ASSISTANT
Temat bazowy znajdziesz w wygenerowanych przykładach YAML poniżej po odjęciu końcówki /ha/heartbeat. Sufiks zawiera pełny MAC. Po migracji sprawdź automatyzacje i stare encje. Komendy bez retain, względem bazy
mode/set — auto, heat, off
setpoint/set — nastawa w °C, aktywuje Manualny
relay_override/set — AUTO, ON, OFF
schedule/set — pełny tekst planu
cancelVent/set — ON
state — stan JSON
availability — online lub offline
ha/heartbeat — online

DIAGNOSTYKA
Historia CSV obejmuje do 720 minutowych próbek w PSRAM i znika po restarcie. Separator to średnik. Czas epoch równy 0 oznacza brak zegara. Cykle i czas żądania CO są liczone od północy lub ostatniego uruchomienia. Dziennik decyzji korzysta z LittleFS, awaryjnie z RAM. Kopia JSON obejmuje ustawienia regulacji, wyświetlacza, zegara, czujnika zewnętrznego i harmonogram. Nie zawiera haseł, połączeń sieciowych ani historii. Przywracanie wyłącznie w OFF. Po przywróceniu odśwież stronę.
 Diagnostyka i kody błędów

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
</pre></div>
<div class="card full"><h2>Automatyzacje Home Assistant</h2><p>Wklej każdą automatyzację osobno. Po zapisie przykłady aktualizują się automatycznie.</p>
<h3>Temperatura zewnętrzna</h3><button data-copy="yaml">Kopiuj YAML</button><pre id="yaml">alias: CELSYNIQ - Temperatura zewnętrzna
description: Przesyłanie temperatury zewnętrznej do termostatu
triggers:
  - trigger: time_pattern
    minutes: &quot;/1&quot;
  - trigger: state
    entity_id: sensor.temperatura_zewnetrzna
  - trigger: homeassistant
    event: start
conditions: []
actions:
  - action: mqtt.publish
    data:
      topic: &quot;celsyniq/outdoor/set&quot;
      qos: 1
      retain: false
      payload: &gt;-
        {% set s = expand(&#x27;sensor.temperatura_zewnetrzna&#x27;) | first | default(none) %}
        {% set t = s.state | float(none) if s else none %}
        {{ {
          &quot;temperature&quot;: t,
          &quot;valid&quot;: t is not none and -50 &lt;= t &lt;= 60,
          &quot;measured_at&quot;: as_timestamp(s.last_reported, 0) | int if s else 0
        } | to_json }}
mode: single
</pre><h3>Obecność HA</h3><button data-copy="beat">Kopiuj heartbeat</button><pre id="beat">alias: CELSYNIQ - Obecność Home Assistant
description: Heartbeat dla ikony Home Assistant na wyświetlaczu termostatu
triggers:
  - trigger: time_pattern
    seconds: "/30"
  - trigger: homeassistant
    event: start
conditions: []
actions:
  - action: mqtt.publish
    data:
      topic: home/thermostat/esp32s3_thermostat_XXXXXX/v2alpha1/ha/heartbeat
      payload: online
      qos: 0
      retain: false
mode: single
</pre>
<h3>Wysłanie planu przez MQTT</h3><button data-copy="sendPlan">Kopiuj akcję</button><pre id="sendPlan"></pre></div></div></section>
<section id="about"><h1>CELSYNIQ</h1><div class="card full"><h2>CLASSIC 1.2.0</h2><p>ESP32-S3 N16R8 · SHT41 · DS3231 · ST7789</p><p>© 2026 subribe · GPL-3.0-or-later</p></div></section>
</main><footer>© 2026 CELSYNIQ • Autor: <a href="mailto:subribe@gmail.com">subribe@gmail.com</a></footer><div id="toast" role="status" hidden></div>
<script>
const $=id=>document.getElementById(id), txt=(id,v)=>$(id).textContent=v, all=s=>[...document.querySelectorAll(s)];
let cfg,state,timer,lastSeq,first=true;
function note(v){txt('toast',v);$('toast').hidden=false;clearTimeout(timer);timer=setTimeout(()=>$('toast').hidden=true,4200)}
async function api(path,data){
 const r=await fetch('/api/'+path,data?{method:'POST',headers:{'X-Token':cfg.token},body:new URLSearchParams(data)}:{cache:'no-store'});
 const j=await r.json();if(!r.ok)throw Error(j.message||'Błąd połączenia');return j
}
window.onunhandledrejection=e=>note(e.reason.message);
const send=async(key,value='ON')=>{let r=await api('set',{key,value});note(r.message)};
for(const b of all('nav button'))b.onclick=()=>{all('nav button').forEach(x=>x.classList.toggle('active',x===b));all('section').forEach(x=>x.classList.toggle('active',x.id===b.dataset.tab));if(b.dataset.tab==='diag')logs()};
const root=document.documentElement;root.dataset.theme=localStorage.theme||'dark';
$('theme').onclick=()=>localStorage.theme=root.dataset.theme=root.dataset.theme==='dark'?'light':'dark';

$('cancelVent').onclick=()=>send('cancelVent');
let pending,desired,revision=0,awaiting=false,timeoutId,hold,repeat;
let writes=Promise.resolve();
function queueWrite(fn){
 const result=writes.then(fn);
 writes=result.catch(()=>{});
 return result;
}
function stopHold(){
 clearTimeout(hold); clearInterval(repeat);
}
function cancelEdit(){
 stopHold();clearTimeout(pending);clearTimeout(timeoutId);
 revision++;desired=null;awaiting=false;
}
$('setMode').onclick=()=>{
 const mode=$('mode').value;
 cancelEdit();
 return queueWrite(()=>send('mode',mode));
};
async function commit(id){
 if(id!==revision)return;
 const value=desired.toFixed(1);
 try{
  await api('set',{key:'setpoint',value});
  if(id!==revision)return;
  awaiting=true;
  timeoutId=setTimeout(()=>{
   if(id!==revision)return;
   cancelEdit();note('Brak potwierdzenia nastawy. Sprawdź stan termostatu.');
  },10000);
 }catch(e){if(id===revision){cancelEdit();note(e.message)}}
}
function adjust(delta){
 if(!state||!Number.isFinite(state.target))return;
 clearTimeout(pending);clearTimeout(timeoutId);awaiting=false;
 const id=++revision;
 desired=Math.max(50,Math.min(350,Math.round((desired??state.target)*10)+delta))/10;
 txt('target',temp(desired));
 pending=setTimeout(()=>queueWrite(()=>commit(id)),1500);
}
for(const [id,d] of [['plus',1],['minus',-1]]){
 const b=$(id);b.style.touchAction='none';b.style.userSelect='none';
 b.oncontextmenu=e=>e.preventDefault();
 b.onpointerdown=e=>{
  if(e.button!==0||!e.isPrimary)return;
  stopHold();b.setPointerCapture(e.pointerId);
  hold=setTimeout(()=>{adjust(d);repeat=setInterval(()=>adjust(d),140)},500);
 };
 b.onclick=()=>adjust(d);
 b.onpointerup=b.onpointercancel=b.onlostpointercapture=stopHold;
}
window.addEventListener('blur',stopHold);
document.addEventListener('visibilitychange',stopHold);
all('[data-key]').forEach(b=>b.onclick=()=>{if(b.dataset.key!=='resetWifi'||confirm('Skasować Wi-Fi?'))send(b.dataset.key)});
all('[data-force]').forEach(b=>b.onclick=()=>send('relay_override',b.dataset.force));
all('[data-copy]').forEach(b=>b.onclick=async()=>{let t=$(b.dataset.copy).textContent;if(navigator.clipboard)await navigator.clipboard.writeText(t);else{let a=document.createElement('textarea');a.value=t;document.body.append(a);a.select();let ok=document.execCommand('copy');a.remove();if(!ok)throw Error('Zaznacz i skopiuj ręcznie')}note('Skopiowano')});
$('setTime').onclick=()=>send('clock',$('dt').value);
$('local').onclick=()=>send('clock',new Date(Date.now()-new Date().getTimezoneOffset()*60000).toISOString().slice(0,16));
const days=['P','W','Ś','C','PT','S','N'],mm=m=>String(Math.floor(m/60)).padStart(2,'0')+':'+String(m%60).padStart(2,'0');
function preview(){
 let base=Array(1440),w=days.map(()=>Array(1440)),count=0;
 $('week').replaceChildren();$('savePlan').disabled=true;
 try{
 for(let l of $('schedule').value.split('\n')){
 l=l.trim();if(!l||l.startsWith('#'))continue;
 let a=l.replace(/\s/g,'').split(','),z=a[0].match(/^(\d\d?):([0-5]\d)-(\d\d?):([0-5]\d)$/);
 if(!z||++count>64||!(a[1]>=5&&a[1]<=35&&a[2]>=.1&&a[2]<=5))throw Error(l);
 let start=z[1]*60+ +z[2],end=z[3]*60+ +z[4];if(start>=1440||end>1440)throw Error(l);end%=1440;
 let item={t:+a[1],h:+a[2]};
 for(let name of a.length>3?a.slice(3):[null]){
 let d=days.indexOf(name==='SR'?'Ś':name);if(d<0&&name!==null)throw Error(l);
 for(let m=0;m<1440;m++)if(start<end?m>=start&&m<end:m>=start||m<end){
 let row=d<0?base:w[(d+(start>end&&m<end?1:0))%7];if(row[m])throw Error('Nakładanie wpisów • '+l);row[m]=item;
 }}}
 w.forEach((row,i)=>{
 const line=document.createElement('div');line.className='day';let title=document.createElement('b');title.textContent=days[i];line.append(title);
 for(let m=0;m<1440;){let s=row[m]||base[m];if(!s)throw Error('Luka • '+days[i]+' '+mm(m));let e=m+1;while(e<1440&&(row[e]||base[e])===s)e++;
 let b=document.createElement('button');b.style.flex=(e-m)+' 1 0';b.style.background='hsl('+Math.max(8,Math.min(210,205-(s.t-17)*32))+' 68% 32%)';b.textContent=e-m>=130?s.t+'°':'';b.title=days[i]+' '+mm(m)+'–'+mm(e)+' · '+s.t+' °C · histereza '+s.h+' °C';b.onclick=()=>txt('slot',b.title);line.append(b);m=e}
 $('week').append(line)});
 txt('planError','');$('savePlan').disabled=false;
 }catch(e){txt('planError','Sprawdź plan • '+e.message);$('week').replaceChildren()}
}
$('schedule').oninput=preview;$('savePlan').onclick=()=>{
 const plan=$('schedule').value;
 if(plan.split('\n').some(line=>!line.trim().startsWith('#')&&Number(line.split(',')[2])>2)&&!confirm('Histereza przekracza 2°C. Zapisać plan?'))return;
 return send('schedule',plan);
};
$('reload').onclick=async()=>{$('schedule').value=(await api('config')).schedule;preview()};
function field(parent,key,label,value,type,min,max,step){
 let l=document.createElement('label'),x=document.createElement('input');x.id='f_'+key;x.type=type;
 l.textContent=label;if(type==='checkbox')x.checked=value;else x.value=value??'';
 if(step){x.min=min;x.max=max;x.step=step}l.append(x);parent.append(l)
}
function values(parent){let data={};parent.querySelectorAll('input').forEach(x=>{if(!x.reportValidity())throw Error('Sprawdź pole');data[x.id.slice(2)]=x.type==='checkbox'?x.checked:x.value});return data}
const yamlSource=$('yaml').textContent,beatSource=$('beat').textContent;
function renderYaml(cfg){
 txt('yaml',yamlSource.replaceAll('celsyniq/outdoor/set',()=>cfg.outTopic).replaceAll('sensor.temperatura_zewnetrzna',cfg.haEntity));
 txt('beat',beatSource.replace('home/thermostat/esp32s3_thermostat_XXXXXX/v2alpha1',()=>cfg.base));
 txt('sendPlan','action: mqtt.publish\ndata:\n  topic: '+cfg.base+'/schedule/set\n  retain: false\n  payload: |-\n    '+cfg.schedule.replaceAll('\n','\n    '));
}
async function refreshYaml(){cfg=await api('config');renderYaml(cfg)}
async function setup(){
 cfg=await api('config');$('schedule').value=cfg.schedule;preview();
 renderYaml(cfg);
 for(let [title,begin,end,extra] of [['Regulacja',0,6],['Wyświetlacz',6,9],['Wietrzenie',9,14],['Temperatura zewnętrzna',14,18,{outTopic:'Temat MQTT',haEntity:'Encja HA'}],['Czas i telemetria',18,20,{tz:'Strefa czasowa POSIX'}]]){
 let card=document.createElement('div');card.className='card';card.innerHTML='<h2>'+title+'</h2><div class="inputs"></div><button class="primary">Zapisz</button>';let box=card.querySelector('.inputs');
 for(let [k,l,min,max,step] of cfg.fields.slice(begin,end))field(box,k,l,cfg[k],step?'number':'checkbox',min,max,step);
 for(let k in extra)field(box,k,extra[k],cfg[k],'text');
 card.querySelector('button').onclick=()=>{
 const data=values(box);
 if(+data.hysteresis>2&&!confirm('Histereza przekracza 2°C. Zapisać ustawienia?'))return;
 return send('settings',JSON.stringify(data));
};$('settingsGrid').append(card)}
 for(let [k,l] of Object.entries({name:'Nazwa',ssid:'Wi-Fi SSID',pass:'Hasło Wi-Fi',clearWifi:'Wyczyść hasło Wi-Fi',host:'Broker MQTT',port:'Port',user:'Użytkownik',mqttPass:'Hasło MQTT',clearMqtt:'Wyczyść hasło MQTT',prefix:'Prefiks MQTT',discovery:'Wykrywanie HA'}))field($('net'),k,l,cfg.net[k],k==='pass'||k==='mqttPass'?'password':k.startsWith('clear')||k==='discovery'?'checkbox':'text');
 poll()
}
for(let id of ['test','network'])$(id).onclick=async()=>{note((await api('net',{...values($('net')),test:id==='test'})).message);if(id==='network')await refreshYaml()};
$('backup').onclick=async()=>{let {token,fields,base,net,...settings}=await api('config');let a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify({classic:1,settings},null,2)],{type:'application/json'}));a.download='CELSYNIQ.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),3000)};
$('restore').onclick=async()=>{let file=$('file').files[0];if(!file||state.mode!=='OFF')throw Error('Wybierz kopię i ustaw OFF');let data=JSON.parse(await file.text());if(data.classic!==1||!data.settings?.schedule)throw Error('Nieprawidłowa kopia');if(confirm('Przywrócić ustawienia i plan?'))await send('restore',JSON.stringify(data.settings))};
async function logs(){let j=await api('decisions');txt('events',j.events.map(e=>(e.epoch?new Date(e.epoch*1000).toLocaleString('pl-PL'):e.uptime+' s')+'  '+e.action+' • '+e.reason).join('\n')||'Brak wpisów')}
$('logs').onclick=logs;
const temp=v=>v==null?'—':v.toFixed(1).replace('.',',')+' °C',yn=b=>b?'Tak':'Nie';
async function poll(){
 try{
 const edit=revision,waiting=awaiting;
 let s=state=await api('state');
 if(waiting&&edit===revision&&s.mode==='Manualny'&&Math.abs(s.target-desired)<0.001)cancelEdit();
 if(first||$('mode').value===window.prevMode)$('mode').value=s.mode;window.prevMode=s.mode;first=false;
 if(lastSeq!==s.sequence){if(lastSeq!=null&&!s.ok)note(s.message);if(s.ok)await refreshYaml();lastSeq=s.sequence;}
 txt('connection',s.clock?.replace('T',' ')||'Ustaw zegar');txt('reg',s.reason);txt('roomTemp',temp(s.temperature));txt('hum',s.humidity==null?'—':Math.round(s.humidity)+'%');txt('outTemp',s.outdoor==null?'':'Na zewnątrz '+temp(s.outdoor));txt('relayState',s.relay?'Grzanie':'CO wyłączone');
 if(desired==null)txt('target',s.mode==='OFF'?'OFF':temp(s.target));txt('modeLabel',s.mode);txt('today',Math.floor(s.heatingSec/3600)+' h '+Math.floor(s.heatingSec/60)%60+' min');txt('cycles',s.cycles);txt('ha',yn(s.ha));txt('hyst',temp(s.activeHysteresis));txt('time',(s.clock||'Nieustawiony')+' · NTP '+(s.ntp?(s.ntpSynced?'potwierdzony':'oczekuje'):'wyłączony'));
 $('cancelVent').hidden=!s.vent&&!s.suspect;
 txt('reason',s.reason+' · Wymuszenie '+s.force+(['pending','vent','postoj','forceSec'].map(k=>s[k]?' · '+s[k]+' s':'').join(''))+(s.saved?'':' · BŁĄD ZAPISU'));
 $('details').replaceChildren();
 for(let [k,v] of Object.entries({ip:'IP',wifi:'Wi-Fi',rssi:'RSSI (dBm)',mqtt:'MQTT',ha:'Heartbeat',ntpSynced:'Potwierdzenie NTP',rtc:'RTC',sensor:'SHT41',errors:'Błędy SHT41',outdoor:'Na zewnątrz (°C)',received:'Od odbioru (s)',outAge:'Wiek pomiaru (s)',events:'Wietrzenia',wifiDrops:'Utraty Wi-Fi',mqttDrops:'Utraty MQTT',heap:'Wolny RAM (B)',psram:'Wolny PSRAM (B)',uptime:'Praca (s)',relaySince:'Stan CO od (s)',minHeap:'Minimum RAM (B)',maxBlock:'Największy blok (B)',minPS:'Minimum PSRAM (B)',cpu0:'CPU 0 (%)',cpu1:'CPU 1 (%)',decline:'Spadek wolnej RAM',boots:'Uruchomienia',reset:'Kod resetu',wdt:'Watchdog',fs:'LittleFS',log:'Dziennik (B)'})){let row=document.createElement('div');row.className='row between';row.textContent=v;let b=document.createElement('b');b.textContent=typeof s[k]==='boolean'?yn(s[k]):s[k]??'—';row.append(b);$('details').append(row)}
 }catch(e){txt('connection','Brak połączenia')}finally{setTimeout(poll,1500)}
}
setup()
</script></body></html>
)CEL";
