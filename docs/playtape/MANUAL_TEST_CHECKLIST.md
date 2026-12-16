# PlayTape — Ręczna lista testów (dla właściciela)

> Agenci nie mogą uruchamiać gier ani mierzyć FPS. Te testy robi właściciel na Windows.
> Wyniki wpisz do `STATUS.md` (tabela „Co jest zweryfikowane”) z datą i wersją.
> Zawsze uruchamiaj build deweloperski z `--portable --multi`.
> Format wyniku: ✅ działa / ❌ nie działa (+ co się stało, log z `config/PlayTape/logs`) / ⏭ pominięte.

> **2026-11-29:** właściciel zaakceptował bieżący stan bez wykonania poniższych testów.
> Lista pozostaje planem przyszłego odbioru (gra, FPS, anti-cheat, DPI/Snap).

> **Alpha `0.20.0-alpha.3`:** odbiór instalatora prowadź według
> [release/ALPHA_ACCEPTANCE_CHECKLIST.md](release/ALPHA_ACCEPTANCE_CHECKLIST.md). Kroki z CS2
> poniżej nie są częścią odbioru alfy; użyj innej gry na izolowanym stanowisku i nie uruchamiaj
> instalatora na profilu właściciela.

## A. Szybki test po każdym większym PR (≈10 min)

| # | Krok | Oczekiwany wynik |
|---|---|---|
| A1 | `test-playtape-core.exe` | Kod wyjścia 0, „0 failures” |
| A2 | Start aplikacji | Okno PlayTape, brak okien OBS, brak komunikatów o aktualizacji OBS |
| A3 | Uruchom CS2 (lub inną grę z biblioteki Steam) | W ciągu ~5 s: stan „Aktywna gra”, bufor „Aktywny” |
| A4 | Graj 1–2 min, naciśnij skrót zapisu | Klip w bibliotece; długość ≈ ustawiona długość bufora; (po UX-01) słychać dźwięk |
| A5 | Odtwórz klip w PlayTape i w Windows „Filmy i TV”/przeglądarce | Obraz i dźwięk gry, nie czarny ekran |
| A6 | Alt+Tab na pulpit i z powrotem | Bufor nadal działa, sesja się nie restartuje |
| A7 | Zamknij grę | Po okresie karencji (domyślnie 5 s) bufor się zatrzymuje; użycie GPU przez PlayTape spada |
| A8 | Zminimalizuj do zasobnika, odczekaj 1 min | CPU PlayTape ≈ 0% w Menedżerze zadań |
| A9 | Zamknij aplikację z zasobnika | Proces kończy się w < 5 s |

## B. Testy wymagane przez konkretne zadania

| Test | Dla zadania | Jak | Oczekiwany wynik |
|---|---|---|---|
| **Cisza sieciowa przy starcie** | U-01 | Windows Firewall: reguła blokująca + log, albo Procmon / Resource Monitor → Sieć, filtr `PlayTape.exe`; start aplikacji, 2 min bezczynności | Zero połączeń wychodzących (wyjątek: 127.0.0.1 przy włączonych Smart Clips) |
| **Długość bufora** | R-01 | Ustaw 30 s → zapisz klip w grze; zmień na 90 s w trakcie gry | 1) klip ≈30 s; 2) komunikat o odroczeniu; po ponownym starcie bufora klip ≈90 s |
| **CBR przeżywa restart** | R-05 | Ustawienia → Nagrywanie → CBR 20 Mb/s → Zastosuj → wyjdź z gry i wejdź ponownie | ffprobe/MediaInfo klipu pokazuje ~20 Mb/s; w trybie Klasyczny OBS ustawienie nadal CBR |
| **Zapis ustawień nagrywania w grze** | UX-03 | Przy działającym buforze zmień FPS, przejdź na inną kartę i wróć, użyj „Cofnij”, ponownie zmień FPS i użyj „Zastosuj”. Zapisz klip i uruchom PlayTape ponownie. Powtórz próbę z buforem uruchomionym w Classic OBS | Szkic przetrwa zmianę karty i Cofnij go odrzuci. Własny bufor wznowi się, nowy klip i ustawienia po restarcie mają zapisane FPS. PlayTape nie zatrzyma bufora uruchomionego przez Classic OBS |
| **Polskie znaki w ścieżce** | L-05 | Folder nagrań `C:\Test\Nagrania ąćęłńóśźż`; jeśli możliwe: konto Windows z polską literą w nazwie | Zapis, miniatury, biblioteka, eksport, paczka diagnostyczna działają |
| **Ustawienia audio OBS** | AU-01 | Tryb Klasyczny OBS → Ustawienia → Dźwięk → OK; wróć do PlayTape; nagraj klip | Mikrofon nie włączył się sam; klip ma dźwięk gry |
| **GSI CS2** | SC-01, SC-02, R-04 | Włącz Smart Clips (CS2), uruchom CS2 po starcie PlayTape, zrób kill/headshot | Zdarzenie w diagnostyce, smart clip zapisany |
| **Kodek domyślny** | E-01 | Świeży profil (portable od zera) → klip → wyślij na Discord i otwórz na telefonie | Podgląd na Discordzie, odtwarzanie na telefonie |
| **Wykrywanie nieznanych gier** | D-01a | Gra spoza Steam/Epic w pełnym ekranie; YouTube w przeglądarce na pełnym ekranie | Gra wykryta (lub propozycja „To gra”); przeglądarka **nie** |
| **EA app, Battle.net, Xbox** | D-01b2 | Otwórz każdy launcher, uruchom z niego zainstalowaną grę, sprawdź dostawcę w diagnostyce i zapisz klip | Sam launcher nie uruchamia bufora. Gra obsługiwana przez metadane ma prawidłową nazwę i dostawcę; klip można odtworzyć |
| **Duża biblioteka** | L-01 | Folder z ≥ 300 klipami, pierwsze otwarcie Klipów | UI reaguje od razu, metadane doczytują się stopniowo |
| **Oznacz moment** | UX-13 | W grze Ctrl+F8, po ~10 s Alt+0 (zapis), otwórz klip w edytorze | Toast „Moment oznaczony”; na osi fioletowy znacznik ~10 s przed końcem; klik w znacznik nic nie psuje |
| **Sygnały błędów** | N-01, N-02 | Zatrzymaj bufor i naciśnij Alt+0 w grze; zminimalizuj grę na dłużej niż kilka sekund | Dźwięk błędu + toast „Nie udało się zapisać klipu”; przy utracie obrazu toast „Utracono obraz gry” (raz na minutę) |
| **Przechwytywanie i ostatni klip** | UX-19, UX-23 | Otwórz Przechwytywanie bez gry, uruchom grę, zapisz klip i otwórz go z panelu ostatniego klipu | Stan gry, długość powtórki i akcje odpowiadają bieżącej sesji. Zapis pojawia się w ostatnim klipie, działa odtwarzanie i edycja |
| **Okno Windows** | WIN-01, QA-01 | Maksymalizuj, przywróć i przeciągnij za pusty nagłówek. Sprawdź Snap, menu Alt+Spacja, Alt+F4 i tryb Classic. Powtórz na drugim monitorze i z automatycznym ukrywaniem paska zadań | Pasek zadań i stopka widoczne, przyciski dostępne, przywrócony rozmiar poprawny, Classic zachowuje standardowy pasek |
| **Własny pasek tytułu** | WIN-06 | Sprawdź przyciski minimalizuj / maksymalizuj / przywróć / zamknij, przeciąganie nagłówka, dwuklik, zmianę rozmiaru za każdą krawędź i róg, Snap do krawędzi i górnego ekranu, Alt+Spacja, drugi monitor oraz wysoki kontrast. Powtórz w Classic | Brak natywnego paska Windows; przyciski i ikony działają, okno daje się przesuwać i zmieniać rozmiar, Snap i przywracanie są poprawne, a w wysokim kontraście wraca systemowy pasek |
| **Zarządzanie scenami** | UX-14b | W przenośnej konfiguracji utwórz scenę, sprawdź walidację pustej i zajętej nazwy, zmień nazwę i uruchom ponownie. Otwórz usuwanie i naciśnij Enter, następnie usuń świadomie przyciskiem. Sprawdź możliwość cofnięcia w Classic oraz próbę usunięcia ostatniej sceny | Prawidłowa nazwa i scena zapisują się. Enter anuluje usunięcie. Potwierdzenie usuwa wskazaną scenę, cofnięcie ją przywraca. Ostatnia scena jest chroniona. |
| **Kamera i nakładka URL** | UX-14c | W przenośnej konfiguracji dodaj kamerę i nakładkę z kafelka oraz z menu. Powtórz bez modułu przeglądarki lub DirectShow w osobnym testowym buildzie i zatwierdź pusty lub niezmieniony adres. Spróbuj też anulować okno | Działające źródło pojawia się w scenie. Brak modułu i pusty adres pokazują komunikat. Anulowanie nie zmienia sceny. |
| **Błędy nagrywania i bufora** | UX-14d | W testowym profilu przenośnym wybierz folder na odłączanym dysku. Odłącz dysk i spróbuj uruchomić bufor. Powtórz ze schowanym oknem i w Classic. Podłącz dysk i ponów próbę | PlayTape pokazuje błąd z akcją do Nagrywania, bufor wraca ze stanu uruchamiania i można ponowić start. Schowane okno nie otwiera dialogu. Kliknięcie błędu w zasobniku przywraca PlayTape bez otwarcia poprzedniego klipu (UX-14f). Classic pokazuje dotychczasowy komunikat. |
| **Właściwości i filtry źródeł** | UX-14e | W przenośnym profilu otwórz właściwości obrazu, kamery i nakładki. Otwórz filtry, dodaj filtr, zmień parametr i sprawdź Tab, Enter oraz Esc. Powtórz w Classic | Okna PlayTape mają własną ikonę, kontrast i widoczny fokus. Zapis, anulowanie, podgląd i edycja filtra działają. Classic używa standardowych okien. |
| **Przyciski scen w małym oknie** | STUDIO-02 | W Studio ustaw 1280×720, następnie sprawdź skalowanie Windows 125%. Tabem przejdź z listy scen do plusa i menu. Otwórz je Spacją i zamknij Esc. Otwórz menu także prawym przyciskiem na liście | Ikony mieszczą się, fokus jest widoczny, oba wejścia pokazują te same opcje. Usuń scenę jest nieaktywne przy jednej scenie. |
| **Stan źródła w Studio** | STUDIO-03 | W Studio zaznacz źródło o długiej nazwie, ukryj je i zablokuj. Powtórz dla 1280×720, fizycznego DPI 125% i obu języków | Typ, widoczność i blokada są w całości czytelne. Właściwości, filtry i narzędzia transformacji mieszczą się w karcie. |
| **FPS / frametime** | P-01 | `scripts/measure-fps.ps1`, 3×60 s: bez PlayTape / z buforem | Tabela avg FPS, 1% low, p99 frametime do `STATUS.md` |
| **Przewijanie 4K** | PERF-01a | Otwórz klip 4K AV1 i 4K H.264 w edytorze; przeciągaj suwak, używaj J/K/L i skoków do IN/OUT | UI nie zamarza podczas seeku; klatka AV1 dochodzi w ~1 s, H.264 szybciej; dźwięk wznawia się od nowej pozycji, bez resztek poprzedniej |
| **Odtwarzanie 4K** | PERF-01b | Otwórz klip 4K AV1 w edytorze, odtwórz z dźwiękiem, wstrzymaj i wznów, a w trakcie odtwarzania przewiń i kliknij inne elementy UI | Obraz i dźwięk bez zacięć, UI reaguje natychmiast także podczas seeku, dźwięk zsynchronizowany z obrazem |
| **4K AV1 sprzętowo** | PERF-02 | Otwórz 4K AV1 w edytorze i sprawdź badge „sprzętowo”; odtwórz, przewiń, porównaj z `PLAYTAPE_DISABLE_HWDECODE=1`; sprawdź CPU w Menedżerze zadań | Dekoder sprzętowy aktywny, seek zauważalnie szybszy, pamięć i CPU niższe; po wyłączeniu działa ścieżka software bez błędów |
| **Wariant slim** | B-01 | Porównaj paczkę pełną i slim | Rozmiar paczki, RAM w idle, czas startu → `STATUS.md` |

## C. Przed wydaniem publicznym (M10)

- Instalacja na czystym Windows 11 (VM lub drugi komputer), bez Visual C++ Redistributable.
- Instalator: instalacja, aktualizacja z poprzedniej wersji, deinstalacja — folder nagrań nietknięty.
- Autostart z Windows + start zminimalizowany.
- Interfejs w języku angielskim (OBS → English) — brak polskich tekstów (po I-01).
- 3 gry różnych typów: DX11, DX12, Vulkan; jedna w oknie bez ramki, jedna w pełnym ekranie.
- Długa sesja (≥ 2 h gry) — brak wycieku pamięci (RAM PlayTape na początku i na końcu).

## R-01 — długość bufora (dopisane przez agenta)
- [ ] Ustaw 30 s w Ustawieniach, uruchom grę, zapisz klip → długość ≈ 30 s.
- [ ] W trakcie gry zmień na 90 s → powiadomienie o odroczeniu; po wyjściu z gry i ponownym wejściu klip ≈ 90 s.
- [ ] Profil gry z własną długością (`replay_seconds`) nadpisuje wartość globalną po wykryciu gry.

## R-02 — watchdog zapisu (dopisane przez agenta)
- [ ] Normalny zapis klipu nadal działa i nie pokazuje błędu po 20 s.
- [ ] (opcjonalnie) Zasymuluj brak SAVED (np. zablokuj dysk docelowy) → po 20 s stan wraca do bufora, a kolejny zapis jest możliwy.

## Poprawki znalezione przez PT_CHECK (2026-11-27, dopisane przez agenta)
Testy jednostkowe przechodzą, ale te zachowania wymagają sprawdzenia w prawdziwej grze / UI:
- [ ] R-03 + deferred stop: zapisz klip i od razu wyjdź z gry (grace 0 s) → klip się zapisuje, potem bufor się zatrzymuje (wcześniej stop odroczony w trakcie zapisu nigdy się nie wykonywał).
- [ ] Edytor klipów: przewiń (seek) w środek klipu nagranego przez OBS → podgląd i pozycja odpowiadają klikniętemu miejscu, nie wcześniejszej klatce kluczowej; scrubbing nie jest odczuwalnie wolniejszy.
- [ ] Klip zapisany tuż po wyjściu z gry trafia pod nazwę gry, nie pod „Inne nagrania”.
- [ ] Dwie różne gry z tym samym plikiem exe (np. `game.exe`) w różnych folderach dostają osobne profile.
- [ ] Smart Clips: gdy zapis smart clipu zostanie odrzucony (np. trwa ręczny zapis), następny ręczny klip nie jest oznaczony jako smart clip.
- [ ] Głośność gry z profilu (np. 85%) jest widoczna w mikserze po wykryciu gry.

## C-01 — fallback do Window Capture (dopisane przez agenta)
- [ ] Gra z zablokowanym hakiem (np. CS2 bez `-allow_third_party_software`) przy działającym buforze → po ok. 8 s obraz z WGC, powiadomienie w zasobniku, klip nie jest czarny.
- [ ] Fallback nie następuje w trakcie zapisu klipu.
- [ ] Po ponownym uruchomieniu tej gry od razu używany jest Window Capture; ręczny wybór metody w Studio nadal wygrywa.

## SC-01 — token CS2 GSI (dopisane przez agenta)
- [ ] Po starcie PlayTape z włączonymi Smart Clips plik `gamestate_integration_playtape.cfg` w katalogu CS2 zawiera 32-znakowy token (nie pusty) i jest nadpisany, jeśli był stary.
- [ ] W CS2 (uruchomionym po PlayTape) kill/headshot pojawia się w diagnostyce i daje smart clip.

## R-07 — auto-zapis po wyjściu z gry (dopisane przez agenta)
- [ ] Włącz „Automatycznie zapisz klip po zakończeniu gry”, zagraj chwilę, wyjdź z gry → w bibliotece pojawia się klip z końcówki gry, potem bufor się zatrzymuje (po okresie grace).
- [ ] Z wyłączoną opcją wyjście z gry nie tworzy klipu.

## R-04 — jeden wątek dla serwisów (dopisane przez agenta)
- [ ] Start i wyjście z gry 5× z rzędu, Alt+Tab, przełączenie między dwiema grami: brak zawieszeń, bufor startuje i zatrzymuje się poprawnie (także po okresie grace).
- [ ] Skrót zapisu klipu (hotkey) działa w grze.
- [ ] GSI CS2 odbiera zdarzenia, gdy CS2 uruchomiono po PlayTape.

## C-03 — tylko własne źródła przechwytywania (dopisane przez agenta)
- [ ] W scenie PlayTape dodaj ręcznie własne źródło „Przechwytywanie ekranu” (monitor_capture), ustaw profil gry na Window Capture, uruchom grę → PlayTape dodaje swoje źródło, a ręczne zostaje nietknięte (widoczne na liście).
- [ ] Przełącz metodę przechwytywania w Studio kilka razy → usuwane jest tylko źródło PlayTape, ręczne nadal jest.
- [ ] Po restarcie aplikacji PlayTape nadal rozpoznaje swoje źródło (nie tworzy duplikatu).

## AU-01 — kanały audio poza OBS (dopisane przez agenta)
- [ ] Tryb Klasyczny OBS → Ustawienia → Dźwięk → zmień urządzenie pulpitu/mikrofonu → OK → wróć do PlayTape, nagraj klip: dźwięk gry jest, mikrofon nie włącza się sam.
- [ ] Zapis i ponowne otwarcie aplikacji: w mikserze PlayTape nadal widać grę/mikrofon, a w OBS nie pojawiły się stare „PlayTape …” na kanałach 1–3.
- [ ] Włączony dźwięk systemu w PlayTape nadal trafia do klipu (kanał 10).

## R-06 — restart po zmianie ustawień nagrywania (dopisane przez agenta)
- [ ] W trakcie gry (bufor aktywny) zmień rozdzielczość/FPS i kliknij „Zastosuj” → bufor zatrzymuje się, ustawienia się zapisują, bufor wraca i działa; brak zawieszenia w stanie „Stopping”.
- [ ] Zrób to bez gry → ustawienia się zapisują, bufor nie startuje sam na pulpicie.
- [ ] Bufor uruchomiony poza PlayTape (np. ręcznie w OBS) → PlayTape zapisuje ustawienia, ale nie restartuje cudzego bufora.

## C-04 — stan przechwytywania zdarzeniowo (dopisane przez agenta)
- [ ] Uruchom grę i Alt+Tab → stan przechwytywania zmienia się bez czekania na odświeżenie UI.
- [ ] Zminimalizuj PlayTape do zasobnika bez gry na 1 min → CPU ≈ 0%, w logu brak cyklicznego `tick()`.
- [ ] Podczas gry zmień rozmiar okna (windowed) → obraz w podglądzie/klipie dopasowuje się w ciągu ~1 s.

## T-02b / T-03 — biblioteka logiki i wspólny build (dopisane przez agenta)
- [ ] (deweloper) `cmake -S plugins/playtape-core/logic -B build-logic && cmake --build build-logic && ctest --test-dir build-logic -C Debug` → 0 błędów.
- [ ] (deweloper) pełny build po zmianie w `plugins/playtape-core/core/` kompiluje plugin i testy z tej samej listy plików.

## A-01a1 — wyciągnięte strony Ustawień (dopisane przez agenta)
- [ ] Ustawienia → Dźwięk: zmiana mikrofonu, trybu hotkeya, ścieżek audio, presetu głosu i dźwięku systemu działa jak wcześniej; mikser w Studio odświeża się od razu.
- [ ] Ustawienia → Aktualizacje i diagnostyka: kanał aktualizacji, „Sprawdź aktualizacje”, eksport raportu, otwarcie logów i odświeżenie 5 domen działają; wygląd identyczny (karta, odstępy).
- [ ] `--open-export-dialog` i (build dev) `--simulate-update-available` nadal otwierają właściwe okna z nowej strony.

## A-01a2 — strony Aplikacja / Skróty / Smart Clips (dopisane przez agenta)
- [ ] Ustawienia → Aplikacja: tryb interfejsu (przejście do klasycznego OBS), autostart, start zminimalizowany, zachowanie X, powiadomienia (w tym wyłączanie pod-opcji), „O programie”.
- [ ] Ustawienia → Skróty: zmiana skrótu odświeża etykietę w nagłówku i na karcie gry; „Przywróć domyślne” działa.
- [ ] Ustawienia → Smart Clips: master wyłącza/włącza kontrolki, zmianę widać od razu na karcie gry, „Instaluj cfg CS2 GSI” tworzy plik i pokazuje komunikat.
- [ ] (build dev) `--demo-smart-settings` nadal ustawia stronę w stan „aktywne nasłuchiwanie”.

## A-01a3 — strona Nagrywanie + folder (dopisane przez agenta)
- [ ] Ustawienia → Nagrywanie: zmiana ekranu przelicza rozdzielczości; FPS/kodek/rate control aktualizują badge RAM i enkodera.
- [ ] Suwak długości bufora: po 0,5 s wartość trafia do OBS (lub komunikat o odroczeniu przy aktywnym buforze); opisy skrótów się aktualizują.
- [ ] „Zastosuj parametry nagrywania” przy aktywnym buforze: pytanie → restart przez R-06 → status „Zastosowano…”.
- [ ] Folder nagrań: „Przeglądaj…” i „Ustaw domyślny” zmieniają `FilePath`/`RecFilePath`; ostrzeżenie o folderze deweloperskim znika po resecie.

## A-01b — widok Klipów (dopisane przez agenta)
- [ ] Zakładka Klipy: biblioteka, miniatury, odtwarzanie i edycja klipu działają bez zmian po refactorze.

## A-01c1 — karta ostatniego klipu (dopisane przez agenta)
- [ ] Zakładka Gry → „Ostatnio Zapisana Powtórka”: miniatura, badge gry/czasu/jakości, przyciski Odtwórz/Edytuj/Folder działają; po braku klipów widoczny pusty stan.

## A-01c — widok Gier (dopisane przez agenta)
- [ ] Zakładka Gry bez gry: pusty stan + przyciski „Uruchom bufor ręcznie”, „Studio”, „Biblioteka klipów”.
- [ ] W grze: tytuł/PID/czas/profil, banner przechwytywania, zmiana metody/proporcji i pin działają; dashboard pokazuje bufor, enkoder, hotkey i status Smart Clips.
- [ ] Przyciski „Zapisz klip teraz” i „Uruchom/Zatrzymaj Replay” działają z karty gry.
- [ ] (build dev) flagi `--demo-smart-cs2`, `--demo-smart-lol`, `--demo-smart-scheduled` ustawiają status na karcie gry.

## A-01d1 — karta zaznaczonego źródła (dopisane przez agenta)
- [ ] Studio → zaznacz źródło: nazwa/typ/widoczność/blokada/pozycja/skala są poprawne; przyciski Dopasuj/Wyśrodkuj/Rozciągnij/Resetuj działają.
- [ ] Właściwości… i Filtry… otwierają okna OBS dla wybranego źródła.

## SC-04 — polling LoL tylko w meczu (dopisane przez agenta)
- [ ] Smart Clips włączone, sam klient LoL (bez meczu) → brak zapytań do `127.0.0.1:2999` (Procmon / log).
- [ ] Wejście w mecz LoL → polling startuje, zdarzenia (Baron/Dragon/Ace) pojawiają się w diagnostyce; wyjście z meczu → polling się zatrzymuje.

## UX-01 — dźwięk zapisu / błędu (dopisane przez agenta)
- [ ] Ustawienia → Aplikacja: „Testuj dźwięk” odtwarza krótki dźwięk; suwak głośności zmienia poziom.
- [ ] W grze pełnoekranowej: zapis klipu → słyszalny dźwięk; wyłączenie przełącznika → cisza.
- [ ] Błąd zapisu (np. brak miejsca) → dźwięk błędu; wyłączenie przełącznika błędu → cisza.

## D-02 — fałszywe trafienia (dopisane przez agenta)
- [ ] Steam uruchomiony, Wallpaper Engine/SteamVR w bibliotece → PlayTape nie pokazuje ich jako gry.
- [ ] Sam klient LoL (bez meczu) → brak sesji gry; wejście w mecz → wykryta „League of Legends”.
- [ ] Inny program Java (`javaw.exe`) → nie jest wykrywany; Minecraft z tytułem okna „Minecraft…” → jest.

## P-01a / P-01 — pomiar FPS (dopisane przez agenta)
- [ ] Uruchom `scripts/measure-fps.ps1 -PresentMonPath <ścieżka> -ProcessName cs2.exe -Seconds 60 -Label "..."`; dostajesz CSV i Markdown z avg FPS, 1% low, p99 frametime.
- [ ] Wykonaj 3 przebiegi (bez PlayTape / bufor AV1 / bufor H.264) i wpisz wyniki do `STATUS.md`.

## AU-02 — podwójny dźwięk (dopisane przez agenta)
- [ ] Włącz dźwięk systemu w Ustawieniach → Dźwięk: widoczne ostrzeżenie o podwójnym dźwięku; po wyłączeniu znika.
- [ ] Nagraj klip z włączonym dźwiękiem systemu i gry — potwierdź, czy słychać podwójnie; wynik wpisz do STATUS.md.

## P-02 — zero wybudzeń w tray (dopisane przez agenta)
- [ ] Zminimalizuj PlayTape do zasobnika bez gry na 2 min → CPU ≈ 0%, brak skoków co 1 s w Menedżerze zadań/Process Explorerze.
- [ ] Przywróć okno → statusy odświeżają się od razu, timer wraca do 1 s.

## REL-03 — wydanie (dopisane przez agenta)
- [ ] `.\scripts\bump-version.ps1 -Version <x.y.z> -Suffix <...>` → `.\scripts\release.ps1 -Version <x.y.z>` buduje paczki i checksumy bez sieci.
- [ ] `.\scripts\release.ps1 -Version <x.y.z> -SkipBuild -Publish` tworzy draft release z ZIP, installerem, źródłami i sumami `SHA256SUMS-<wersja>.txt` i sam porównuje załączniki z plikami lokalnymi.

## E-01 / DEC-2 — domyślny kodek i skrót (dopisane przez agenta)
- [ ] Świeży profil: Ustawienia → Nagrywanie ma domyślnie **H.264**, a nagrany klip odtwarza się na telefonie/Discordzie.
- [ ] Domyślny skrót zapisu to **F8** (świeży config), nie koliduje z Alt+F9/F10 NVIDIA.
- [ ] Zmiana na AV1/HEVC w Ustawieniach nadal działa i zapisuje się w profilu.

## A-04 — Studio ukryte domyślnie (dopisane przez agenta)
- [ ] Świeży config: brak przycisku Studio w nawigacji, F3 nic nie robi.
- [ ] Ustawienia → Aplikacja → „Pokaż Studio”: przycisk wraca bez restartu; po wyłączeniu zakładka Studio znika, a aktywny widok wraca do Gier.

## 2026-11-28 — zmiany z PR #23–#41 (dopisane przez agenta)
- [ ] **REL-16:** Na NVIDIA i Intel użyj kreatora, wybierz Lekką i zalecany kodek. W grze innej niż CS2 zapisz powtórkę, sprawdź kodek i rozdzielczość w MediaInfo. Powtórz z ręcznie wybranym H.264.
- [ ] **E-04/R-09:** Ustawienia → Nagrywanie pokazuje Twój enkoder (AMF/NVENC/QSV) i Twoją rozdzielczość/FPS; „Zastosuj” bez zmian nie zmienia `basic.ini`; klip nagrany po „Zastosuj” ma enkoder sprzętowy (MediaInfo).
- [ ] **UX-02:** pierwsze uruchomienie (lub Ustawienia → Aplikacja → „Uruchom kreator konfiguracji”): 4 kroki; po „Gotowe” skrót, mikrofon, folder, długość bufora i jakość są ustawione; „Pomiń” nic nie zmienia i kreator nie wraca.
- [ ] **UX-12:** gra w oknie bez ramek → zapis klipu → w prawym górnym rogu na ~2,5 s „✓ Klip zapisany”, gra nie traci fokusu ani klawiatury.
- [ ] **S-01:** zapisz 2 klipy w grze i wyjdź z gry → jedno powiadomienie z czasem sesji i liczbą klipów; kliknięcie otwiera Klipy.
- [ ] **L-10:** menu klipu → „Kopiuj plik” → Ctrl+V w Discordzie wysyła klip; przeciągnięcie karty do Discorda też.
- [ ] **ED-01a:** w edytorze kliknij „-5s”, potem Spacja (pauza/odtwarzanie), J/K/L, `,` `.` (klatka).
- [ ] **AU-03:** mikrofon i dźwięk gry są w nagranym klipie (źródła audio PlayTape są teraz prywatne).
- [ ] **UX-07a:** w grze Shift+F8 → w bibliotece klip „… (30 s)” ok. 30 s, pełny zapis w Koszu (nie usunięty na stałe).
- [ ] **QA-28a:** folder klipów na pendrivie (dysk bez Kosza), „zachowaj ostatnie 30 s”, Shift+F8 w grze → powstaje krótki klip, a **pełny zapis zostaje na dysku**; na zwykłym dysku usuwanie klipu z biblioteki nadal przenosi go do Kosza.
- [ ] **L-02a:** klip zapisany w grze ma nazwę „<gra> RRRR-MM-DD GG-mm-ss.mp4”.
- [ ] **L-06:** edytor → „Discord (do 10 MB)” → plik < 10 MB, „Kopiuj plik” → Ctrl+V w Discordzie.
- [ ] **D-01a:** gra spoza Steam/Epic (np. z własnego launchera) na pełnym ekranie → Alt+Tab do PlayTape → pytanie „Czy to gra?” → „To gra — nagrywaj” startuje bufor; przy następnym uruchomieniu gra wykrywana od razu. Pełnoekranowy film w przeglądarce nie powinien wywołać pytania (przeglądarki są wykluczone).

## UX-22a - Ustawienia Nagrywanie i Aplikacja (2026-11-28)
- [ ] 1280x720 i 1920x1080: formularz nie rozciąga się na całą szerokość, etykiety i pola są wyrównane, nic nie jest ucięte; nawigacja pozostaje widoczna.
- [ ] 125% DPI: pola i przyciski są czytelne, brak nakładania się tekstów.
- [ ] Klawiatura: Tab przechodzi przez wszystkie pola, fokus jest widoczny, przyciski dają się aktywować Enterem.
- [ ] EN/PL: wszystkie nowe podpowiedzi i etykiety są przetłumaczone.
- [ ] Nagrywanie: długość bufora i folder są przed sekcją enkodera; zmiana folderu działa od razu, zmiana długości w trakcie gry pokazuje podpowiedź o odroczeniu.

## UX-22b - Dzwiek, skroty i kreator (2026-11-28)
- [ ] Ustawienia -> Dzwiek: osobne karty Gry/Mikrofon/System/Sciezki; suwaki glosnosci i 'Wycisz' dzialaja, systemowe kontrolki sa nieaktywne przy wylaczonym dzwieku systemu.
- [ ] Podlacz/odlacz mikrofon: stan urzadzenia odswieza sie po ponownym otwarciu Ustawien; brak urzadzenia nie wywala strony.
- [ ] Skroty: wpisz skrot zajety przez inna akcje -> widoczny konflikt przed zapisem; 'Wyczysc' usuwa przypisanie, 'Domyslny' przywraca.
- [ ] Kreator: przerwij w polowie (X) i uruchom ponownie -> wczesniejsze ustawienia nie sa tracone; po 'Gotowe' pierwszy klip da sie zapisac.

## UX-22c + ST-01/ST-02 - Studio (2026-11-28)
- [ ] 1280x720 i 1920x1080: etykiety Dopasuj / Wysrodkuj / Rozciagnij / Resetuj oraz Gra / Mikrofon / System / Wyl. sa w calosci widoczne, a podpowiedzi pokazuja pelny stan kanalu.
- [ ] W pustej scenie kliknij kafelek + Tekst: powstaje zrodlo tekstowe z napisem PlayTape (dziala dla text_gdiplus_v3/v2/v1).
- [ ] Zmien nazwe zrodla na ta sama (albo same spacje) i zatwierdz: scena nie jest zapisywana, nazwa zostaje bez zmian.
- [ ] Zmien nazwe na inna; sprawdz fokus, zaznaczenie, blokade, kolejnosc warstw i ponowne otwarcie profilu.
- [ ] Przejdz na inna zakladke na 2 min: mikser nie odswieza wskaznikow w tle; po powrocie do Studio wskazniki dzialaja.

## UX-26 - Odzyskiwanie po bledzie eksportu (2026-11-28)
- [ ] Eksportuj klip przy pelnym dysku (lub bardzo malo miejsca): komunikat mowi o braku miejsca, jest przycisk 'Sprobuj ponownie', a oryginalny klip pozostaje niezmieniony.
- [ ] Po zwolnieniu miejsca kliknij 'Sprobuj ponownie': powstaje jeden plik, bez duplikatow i bez plikow .tmp_export w folderze.
- [ ] Zablokuj folder docelowy (ACL) i eksportuj: komunikat o braku praw do zapisu; po odblokowaniu retry konczy eksport.
- [ ] Odlacz dysk/katalog sieciowy w trakcie eksportu: blad jest nazwany, nie ma tymczasowego pliku, oryginal zostaje.
- [ ] Anuluj eksport i uruchom ponownie: brak duplikatow, brak plikow tymczasowych; EN/PL pokazuja krok i nastepny ruch.

## UX-27 - Zaznaczanie i akcje zbiorcze w bibliotece (2026-11-28)
- [ ] Kliknij 'Zaznacz' i wybierz kilka klipow (albo Ctrl+klik bez trybu): pasek pokazuje liczbe, karty maja fioletowa ramke i checkbox.
- [ ] 'Zaznacz wszystkie' przy 300+ klipach zaznacza wszystkie, takze poza pierwsza strona; przewijanie nie gubi zaznaczenia.
- [ ] 'Ulubione' dodaje wszystkie zaznaczone, a drugie klikniecie usuwa; aktywny filtr gry i pozycja listy pozostaja.
- [ ] 'Kopiuj pliki' wkleja pliki w Eksploratorze/Discordzie; przy brakujacym pliku komunikat mowi, ile pominieto.
- [ ] 'Do Kosza...' pokazuje liczbe, przenosi tylko pliki akceptowane przez Kosz, pomija brakujace i raportuje czesciowy blad.
- [ ] 125% DPI: pasek akcji i checkboxy sa czytelne, nic nie jest uciete.

## STUDIO-01 - Studio, sceny, kamera i nakladki (2026-11-28)
- [ ] Studio jest widoczne w nawigacji bez wlaczania trybu zaawansowanego; F3 otwiera Studio.
- [ ] Wybierz scene z listy: podglad i lista zrodel przelaczaja sie; PPM na liscie pozwala zmienic nazwe i usunac scene.
- [ ] Kliknij '+ Nowa scena': dialog OBS tworzy scene, lista od razu ja pokazuje.
- [ ] '+ Dodaj zrodlo' -> Kamera: wybierz urzadzenie we wlasciwosciach, obraz pojawia sie w PiP.
- [ ] '+ Dodaj zrodlo' -> Nakladka (URL): podaj adres, nakladka pojawia sie na scenie i przezywa restart profilu.
- [ ] 1280x720: karta wybranego zrodla i przyciski transformacji sa w calosci widoczne.

## STUDIO-04 - podglad, profil/scena, Wlasciwosci/Filtry, odtwarzacz (2026-11-29)
- [ ] Studio: po kazdym wejsciu podglad jest wylaczony. Wlacz go, przejdz do Klipow i wroc - musi byc wylaczony, a obraz nie odswieza sie w tle.
- [ ] Najedz na "Profil:" i "Scena:" - tooltipy wyjasniaja roznice miedzy ustawieniami gry a ukladem zrodel.
- [ ] Nawigacja: Tab przechodzi przez przyciski, fokus nie wyglada jak druga zaznaczona zakladka.
- [ ] Wlasciwosci i Filtry: tlo, pola, listy, przewijanie i przyciski sa w stylu PlayTape; Tab/Enter/Esc dzialaja. Powtorz w Classic.
- [ ] Odtwarzacz: klip 4K 120/240 fps odtwarza sie w czasie rzeczywistym (nie w slow motion), seek nie blokuje UI, CPU/GPU bez dlugich skokow.
- [ ] Edytor: generowanie paska klatek nie zamraza odtwarzania; otwarcie odtwarzacza nie uruchamia miniatur biblioteki w tle.
- [ ] Edytor: otwarcie klipu nie zamraza UI na 1-2 s; badge szerokosci/FPS/kodeka/audio jest poprawny.

## PERF-03 - Zapis klipu w tle (2026-12-10)

- [ ] W grze zapisz powtórkę: interfejs i kolejny skrót reagują od razu; po chwili klip ma czas, rozdzielczość i miniaturę.
- [ ] Smart Clip (CS2) i „znacznik chwili” pokazują się na osi czasu edytora.
- [ ] Skrót „krótki klip” zostawia ostatnie N sekund.
- [ ] Z limitem biblioteki: najstarsze klipy trafiają do Kosza i pojawia się komunikat.

## R-08 - mało miejsca na powtórki (2026-12-10)

- [ ] Folder nagrań na dysku/pendrive z < 250 MB wolnego, toasty i ostrzeganie o dysku włączone, uruchom grę (borderless) → jeden toast „Mało miejsca na powtórki: wolne X, potrzeba ok. Y”.
- [ ] Alt+Tab kilka razy → toast nie wraca; po ponownym uruchomieniu gry pojawia się raz.
- [ ] Toasty wyłączone → dymek z zasobnika, klik otwiera folder nagrań.
- [ ] Dysk z dużą ilością miejsca → brak ostrzeżenia.

## A-02b - potok po zapisie klipu w `core/` (2026-12-10)

- [ ] W grze zapisz powtórkę: plik ma nazwę „<gra> data godzina”, a z opcją folderów per gra trafia do `<nagrania>/<gra>/`.
- [ ] Baner „Powtórka zapisana pomyślnie (…)!” i przycisk „Edytuj klip” otwiera właściwy plik; toast, dźwięk i dymek jak wcześniej.
- [ ] Ikona gry w bibliotece, znacznik chwili, krótki klip i limit biblioteki działają jak w PERF-03 powyżej.
- [ ] Skróty OBS PlayTape (np. przełączanie kart, podgląd) nadal działają (przeniesione do `workspace_hotkeys.cpp`).
- [ ] Pierwsze uruchomienie (czysty profil `--portable`): kreator zapisuje folder, jakość, skrót i audio.

## PERF-04 - oszczędzanie przy zminimalizowanym oknie (2026-12-10)

- [ ] Ustawienia → Aplikacja: wyłącz „minimalizuj do zasobnika”. W Studio włącz podgląd, zminimalizuj okno: w logu `PERF-04: window minimized`, CPU/GPU spada.
- [ ] Przywróć okno: podgląd i mierniki wracają, status (gra, bufor) odświeża się co sekundę.
- [ ] Z włączonym zasobnikiem: minimalizacja chowa do zasobnika jak dotąd, po przywróceniu podgląd jest wyłączony (bez zmian).
- [ ] Opcjonalnie: `scripts\measure-idle.ps1` przy zminimalizowanym oknie → wynik do `STATUS.md`.

## L-13 - ostrzeżenie o dysku po zapisie klipu (2026-12-10)

- [ ] Folder nagrań z polskimi znakami (np. `D:\Nagrania ąćęłńóśźż`) na dysku z małą ilością miejsca (albo próg ostrzeżenia wyższy niż wolne miejsce): zapisz klip → dymek „PlayTape — Mało miejsca na dysku”.
- [ ] Klik w dymek otwiera folder nagrań (z folderami per gra: folder tej gry), a nie poprzedni klip.

## SC-08 - Smart Clips dla Dota 2 (2026-12-10)

- [ ] Ustawienia → Smart Clips: włącz Smart Clips i „Dota 2 (Valve GSI)”, kliknij „Instaluj cfg Dota 2 GSI” → plik w `dota 2 beta/game/dota/cfg/gamestate_integration/`.
- [ ] Steam → Dota 2 → Właściwości → Opcje uruchamiania: `-gamestateintegration`. Uruchom mecz (np. z botami): status „Połączono z Dota 2 GSI”.
- [ ] Dwa zabójstwa w ciągu ~18 s → Smart Clip „Dota 2: Podwójne zabójstwo” w bibliotece, ze znacznikiem.
- [ ] PlayTape włączony w trakcie meczu nie zapisuje klipów za wcześniejsze zabójstwa.
- [ ] Z wyłączonym CS2 i włączoną Dota 2 nadal działa; „Usuń cfg Dota 2 GSI” usuwa tylko ten plik.

## UX-28 - używany enkoder w ustawieniach (2026-12-11)

- [ ] Profil z x264 i karta ze sprzętowym enkoderem: Ustawienia → Nagrywanie, klik „Dostępny … — użyj” → plakietka i strona główna pokazują sprzętowy; działający bufor pyta o restart.

## UI-04 - Smart Clips eksperymentalne (2026-12-11)

- [ ] Ustawienia → Smart Clips: zaznaczenie zgody pokazuje okno z ostrzeżeniem, domyślny przycisk „Anuluj”; po „Tak” odblokowuje się główny przełącznik.
- [ ] Konfiguracja ze starszej wersji z włączonymi Smart Clips: po starcie funkcja wyłączona, komunikat pojawia się raz.
- [ ] Testy SC-08 i inne testy Smart Clips wymagają teraz najpierw tej zgody.

## QA-14a - AudioManager (2026-12-11)

- [ ] Mikrofon: włącz/wyłącz w Ustawieniach; po włączeniu miernik poziomu reaguje na głos, po wyłączeniu mikrofon jest wyciszony.
- [ ] Zmiana urządzenia mikrofonu działa bez restartu; „Preset głosu” dodaje i wyłącza filtry (szum, kompresor, limiter).
- [ ] PTT / PTM: klawisz wycisza lub odcisza mikrofon zgodnie z trybem.
- [ ] Dźwięk systemowy: włącz → wyłącz → włącz; miernik znów pokazuje poziom (poprawka ponownego podpięcia).
- [ ] Dźwięk gry podąża za oknem gry; tryb wielościeżkowy zapisuje ścieżki 1/2/3 (mix, gra, mikrofon).

## QA-07b - kontroler Replay Buffer (2026-12-11)

- [ ] Gra w tle → automatyczny start bufora; zapis klipu (F8) działa, w trakcie zapisu drugi skrót jest ignorowany (debounce).
- [ ] Zamknięcie gry: po okresie karencji bufor się zatrzymuje; z włączonym „zapisz po zakończeniu gry” powstaje klip i dopiero potem stop.
- [ ] Bufor uruchomiony ręcznie w OBS (poza PlayTape) nie jest zatrzymywany po zamknięciu gry.
- [ ] Zmiana ustawień nagrywania przy działającym buforze: bufor restartuje się z nowymi ustawieniami; zmiana długości bufora czeka do jego zatrzymania.
- [ ] Mało miejsca na dysku (< 250 MB) lub nieaktywny bufor: zapis jest odrzucony z komunikatem.

## QA-07a - maszyna stanów przechwytywania (2026-12-11)

- [ ] Uruchom grę: stan przechodzi Przygotowanie → Przechwytywanie, rozdzielczość i źródło w scenie OBS bez duplikatów; po Alt+Tab „Gra w tle”, po powrocie znów przechwytywanie.
- [ ] Okno, które nie przesyła klatek (zminimalizowane): po ~8 s komunikat „brak obrazu”, bez przełączania na ekran.
- [ ] Zmiana rozdzielczości gry w trakcie: źródło dopasowuje się do kanwy (auto-fit); w trybie ręcznym transformacja nie jest nadpisywana.
- [ ] Zamknięcie gry: stan „Gra została zamknięta”; po utracie działającego przechwytywania pojawia się powiadomienie (nie częściej niż raz na minutę).

## APP-01 - Start i dolny pas A++ (2026-12-14)

- [ ] W grze: pas pokazuje „Bufor aktywny”, skrót z ustawień i długość bufora; „Zapisz powtórkę” zapisuje klip, który pojawia się w panelu sesji.
- [ ] Nagrywanie ze Startu: czas i rozmiar rosną, „Zatrzymaj” kończy plik; bufor można włączyć i wyłączyć przyciskiem obok.
- [ ] Zmniejsz okno poniżej 1360 px: zapis, nagrywanie i bufor nadal dostępne w kompaktowym pasie.
- [ ] Krótki klip i „Oznacz moment” z panelu sesji działają jak ich skróty.

## APP-02 - Biblioteka A++ (2026-12-14)

- [ ] Siatka i lista na prawdziwych klipach: miniatury, długie nazwy, sortowanie po nagłówkach listy.
- [ ] Prawy przycisk na klipie: odtwórz, przytnij, kopiuj plik, zmień nazwę, Kosz. Delete i Enter z klawiatury.
- [ ] Przeciągnij klip do Discorda lub folderu; zaznacz kilka (Ctrl+klik) i przenieś do Kosza.

## APP-03 - Odtwarzacz i edytor A++ (2026-12-15)

- [ ] Odtwarzacz: F włącza pełny ekran, po 2 s bez ruchu kontrolki i kursor znikają, Esc wraca; dźwięk i przewijanie działają.
- [ ] Edytor na nagraniu z gry: przeciąganie uchwytów i głowicy, suwak i Ctrl+kółko powiększają oś, I/O ustawiają zakres.
- [ ] Eksport: kopia strumienia i Discord 10 MB; postęp, anulowanie, „Kopiuj plik” i „Folder” po zapisie.

## APP-04 - Studio i mikser A++ (2026-12-15)

- [ ] Studio z włączonym podglądem: dodaj przechwytywanie gry, przełączaj warstwy, oko i kłódkę, ↑/↓ zmienia kolejność.
- [ ] F2, Delete i menu prawego przycisku na warstwie; Właściwości i Filtry z paska pod podglądem.
- [ ] Mikser podczas gry: mierniki ruszają się dla gry i mikrofonu, suwaki i Wycisz słychać w nagraniu.
- [ ] Tryb Przełącz/PTT/PTM działa z Twoim klawiszem; wybór mikrofonu z listy zostaje po restarcie.

## APP-05 - Ustawienia i kreator A++ (2026-12-15)

- [ ] Ustawienia: Nagrywanie, Dźwięk, Skróty, Smart Clips, Aplikacja, Diagnostyka — każda zmiana zostaje po restarcie; przy wąskim oknie kolumny układają się jedna pod drugą.
- [ ] Skróty: kliknij klawisz, naciśnij nową kombinację (Esc anuluje); konflikt pokazuje ostrzeżenie.
- [ ] Smart Clips: bez zgody opcje są nieaktywne; po zgodzie działają suwaki i przełączniki.
- [ ] Kreator (czysta instalacja): 4 kroki, Wstecz/Dalej/Pomiń, wybrane ustawienia zapisują się.

## Natywne przechwytywanie bez wstrzykiwania (CAP-01, 2026-12-16)

Test agenta 2026-12-16 (menu ETS2, pełny ekran 1080p, RX 9070 XT): obraz i dźwięk gry w klipach, czarno przy
minimalizacji i powrót obrazu, po zamknięciu gry bez przełączenia na ekran.

- [ ] Gra w oknie, w trybie bezramkowym i pełnoekranowym: obraz w klipie (zapisz, co nie działa).
- [ ] Zmiana rozdzielczości, DPI, monitora i restart sterownika w trakcie bufora: obraz wraca.
- [ ] Minimalizacja i powrót; zamknięcie gry: komunikat, brak przełączenia na ekran.
- [x] Stara scena z „Przechwytywaniem gry” po aktualizacji ma „Window Capture” i nagrywa grę.
- [ ] Klip nagrany sprzętowo (log: `h264_texture_amf` / `obs_nvenc_*` / `obs_qsv11_v2`), dźwięk gry i mikrofon zsynchronizowane.
- [x] W procesie przykładowej aplikacji bez anti-cheata brak modułów `graphics-hook*`.
- [ ] Aktualizacja instalatorem z prawdziwej 0.20.0-alpha.1 (z podłożonymi plikami sprawdzone): brak starych plików w `core\win-capture\data`; bez zainstalowanego OBS
  znikają wpisy `obs-studio-hook` w `HKCU\SOFTWARE\Khronos\Vulkan\ImplicitLayers`.

### Pomiary (CAP-02)

Aplikacja testowa: `python -I scripts\bench\measure_capture.py --work scratch\bench` (co przygotować: opis w skrypcie;
ok. 40 min, nie używać PC, Esc przerywa). W prawdziwej grze: ta sama scena, rozdzielczość, FPS, kodek i bitrate,
`scripts\measure-fps.ps1` (PresentMon), 3 powtórzenia; OBS Game Capture tylko w grze bez anti-cheata. Cel względem
Game Capture: średni FPS ≥ 99%, 1% low ≥ 98%, bez powtórzonych klatek i przycięć.

## REL-22 - Pierwszy start po instalacji (2026-12-16)

Po graniu. Najpierw obecna instalacja alpha.2 (bez przeinstalowywania i bez czyszczenia konfiguracji):

- [x] Uruchom raz i poczekaj 2 minuty bez ponownego klikania: okno się pojawia (2026-12-16: po 8,8 s; nie był to
  już pierwszy start po instalacji).
- [ ] Zamknij przez zasobnik i uruchom ponownie: okno w kilka sekund, w logu brak „Unclean shutdown”
  (2026-12-16: zamknięcie przez zasobnik czyste, ponownego uruchomienia jeszcze nie było).
- [x] Drugie kliknięcie skrótu przy działającej aplikacji: wraca to samo okno, jeden `PlayTape.exe` (2026-12-16).

Potem paczka z gałęzi z poprawką (`agent-check.ps1` GREEN, `verify-package.ps1` z instalacją, `check_injection.py`).
2026-12-16 zainstalowana na alpha.2 (aktualizacja, nie czysta instalacja): okno startowe po 10,9 s, główne po 31,5 s.

- [ ] Czysta instalacja prawdziwym instalatorem (najlepiej VM z Windows 11): „Uruchamianie…” od razu, potem okno główne.
- [ ] Start z istniejącą konfiguracją alpha.2 i (z kopii) alpha.1: okno główne, ustawienia zachowane.
- [ ] Autostart do zasobnika (`--minimize-to-tray`): żadnego okna startowego.
- [ ] Start w trakcie gry: okno startowe nie zabiera fokusu; bufor startuje, klip z obrazem i dźwiękiem, bez hooków.
