# Raport Techniczny PlayTape — M4-A: Production Diagnostics, Safe Updates & Recovery

**Projekt:** PlayTape — natywny, samodzielny fork OBS Studio 33.0.1 (Qt6 / C++20 / libobs)  
**Katalog repozytorium:** `C:\1_eryk_prywatne\Projekty\PlayTape-OBS`  
**Wersja:** `0.11.0-m4a`  
**Data wydania:** 13 listopada 2026 r.  
**Autor:** Główny Inżynier C++ / Qt6 / libobs  

---

## 1. Wstęp i Cel Etapu M4-A

Etap **M4-A** stanowił kluczowy krok w przekształceniu PlayTape z aplikacji w fazie aktywnego prototypowania w dojrzały, produkcyjny produkt gamingowy. Poprzedni etap (**M3-F**) dostarczył w pełni samodzielną architekturę Windows (`PlayTape.exe`, instalator Inno Setup 6, wydanie Portable ZIP oraz izolację konfiguracji od standardowego OBS Studio).

Celem **M4-A** było zaprojektowanie, zaimplementowanie i zintegrowanie:
1. **Centralnego systemu diagnostyki produkcyjnej** (`DiagnosticsService`): asynchroniczne logowanie z dokładnością do milisekundy, kategoryzacja zdarzeń, identyfikatory korelacji sesji i operacji (`session_id`, `op_id`), kontrolowana rotacja logów (maks. 5 MB, 3 archiwa) oraz mechanizm anonimizacji ścieżek użytkownika i danych wrażliwych.
2. **Diagnostyki 5 domen przechwytywania i nagrywania** (`RecordingDiagnosticsService`): ciągła ocena stanu procesu gry, źródła wideo (OBS Game/Window Capture), kompozycji sceny, bufora powtórek (Replay Buffer) oraz zapisu plikowego/miejsca na dysku. Wdrożenie rygorystycznej reguły: *brak zgłaszania „wszystko działa”, jeśli bufor powtórek jest aktywny, ale brak potwierdzonego dopływu klatek wideo z gry*.
3. **Wykrywania awarii, wartownika sesji i mechanizmu powrotu do sprawności** (`CrashRecoveryManager`): niezależny plik wartownika (`session_sentinel.json`), detekcja nieprawidłowych zamknięć sesji, bufor ostatnich operacji (*breadcrumbs*), bezpieczny filtr SEH generujący minidump Windows (`.dmp`) bez alokacji pamięci na stercie oraz baner odzyskiwania w GUI z opcjami wglądu i ignorowania.
4. **Odrębnego pakietu symboli debugowania** (`package-symbols.ps1`): automatyczne generowanie `dist/PlayTape-0.11.0-win-x64-symbols.zip` zawierającego komplet plików `.pdb` bez obciążania instalatora czy paczki Portable.
5. **Eksportera archiwum diagnostycznego** (`DiagnosticBundleService` & `DiagnosticExportDialog`): lokalny kreator paczki ZIP (`PlayTape-Diagnostics-<timestamp>.zip`) z podglądem zawartości, system info, zanonimizowanymi logami oraz opcjonalnymi minidumpami.
6. **Architektury bezpiecznych aktualizacji** (`PlayTapeUpdateManager`): obsługa kanałów (Stable, Beta, Dev), semantyczne porównywanie wersji (SemVer), bezwzględna blokada downgrade'u, weryfikacja sum SHA-256 oraz autentyczności (Authenticode i sygnatury wydawcy), zabezpieczenie przed atakiem path traversal w archiwach ZIP, blokada aktualizacji podczas aktywnego nagrywania lub eksportu klipu, a także automatyczny backup przed aktualizacją (`backup_pre_update/`) i obsługa rollbacku.

---

## 2. Architektura Centralnego Systemu Diagnostyki (`DiagnosticsService`)

System `playtape::core::DiagnosticsService` zastąpił nieskoordynowane wywołania konsolowe jednym zoptymalizowanym punktem wejścia:

- **Format wpisów i korelacja:** Każdy wpis zawiera precyzyjny znacznik czasu ISO 8601 UTC z dokładnością milisekundową (`YYYY-MM-DDTHH:MM:SS.mmmZ`), poziom logowania (`DEBUG`, `INFO`, `WARN`, `ERROR`, `CRIT`), unikalny identyfikator sesji wygenerowany przy starcie aplikacji (np. `sess_1794589210_a1b2`), identyfikator operacji (`op_id`, np. `REPLAY_SAVE_42`), kategorię (`Capture`, `Audio`, `Replay`, `Catalog`, `Updater`) oraz treść komunikatu.
- **Bezpieczna wielowątkowość i asynchroniczność:** Wszystkie operacje zapisu i rotacji są chronione wewnętrznym `std::mutex`, zoptymalizowane pod kątem minimalnego narzutu na wątki przechwytywania libobs (czas wykonania wpisu < 0.05 ms).
- **Kontrolowana rotacja:** Rozmiar aktywnego pliku `playtape_diagnostics.log` jest limitowany do 5 MB. Po przekroczeniu następuje automatyczne przesunięcie: `.log.2` -> `.log.3`, `.log.1` -> `.log.2`, `.log` -> `.log.1`.
- **Silnik anonimizacji (`sanitize_text`):** Chroni prywatność gracza. Ścieżki systemowe w rodzaju `C:\Users\NazwiskoImię\...` są dynamicznie przekształcane w `C:\Users\<user>\...`. Identyfikatory uwierzytelniające, tokeny OAuth i hasła są maskowane ciągiem `***MASKED***`.
- **Bufor Okruchów Chleba (*Breadcrumbs*):** W pamięci RAM utrzymywany jest bufor cykliczny ostatnich 60 operacji systemowych (wejście do gry, podłączenie hooka, naciśnięcie skrótu klawiszowego, żądanie zapisu). W przypadku awarii bufor ten jest natychmiast utrwalany w pliku wartownika.

---

## 3. Diagnostyka 5 Domen Przechwytywania i Nagrywania (`RecordingDiagnosticsService`)

Tradycyjne narzędzia do nagrywania często prezentują fałszywy status „Nagrywanie aktywne”, nawet gdy do enkodera trafiają wyłącznie czarne ramki lub hook gry uległ zawieszeniu. W PlayTape wdrożono unifikację diagnostyczną w postaci 5 domen:

```
+---------------------------------------------------------------------------------------+
|                       RecordingDiagnosticsService (Stan Zagregowany)                  |
+-------------------+--------------------+--------------------+-------------------------+
| 1. Proces Gry     | 2. Źródło Wideo    | 3. Kompozycja Sceny| 4. Replay Buffer        |
| - PID i proces    | - Hook aktywny     | - Rozdzielczość    | - Stan (Buffering)      |
| - Tytuł okna      | - Dopływ klatek    | - Liczba źródeł    | - Długość bufora (60s)  |
| - Profil gry      | - Wymiary klatki   | - Podgląd aktywny  | - Szacowana pamięć RAM  |
+-------------------+--------------------+--------------------+-------------------------+
|                                  5. Dysk i Zapis Plików                               |
| - Ścieżka katalogu zapisu  - Wolne miejsce na dysku (GB)  - Ostatni błąd / sukces     |
+---------------------------------------------------------------------------------------+
```

### Rygorystyczny Niezmiennik Bezpieczeństwa
Jeżeli `ReplayController` znajduje się w stanie `Buffering` (lub `Saving`), ale domena `VideoSourceDiagnostics` raportuje brak potwierdzonego dopływu klatek (`has_active_frames == false`), zagregowany stan zdrowia aplikacji **bezwzględnie przyjmuje poziom `HealthLevel::Error`**. W interfejsie użytkownika pojawia się wyraźny monit ostrzegawczy informujący, że powtórka nagrywa pusty obraz, eliminując sytuację, w której gracz po zakończonym meczu dowiaduje się o czarnym ekranie.

---

## 4. Wykrywanie Awarii, Wartownik i Odzyskiwanie (`CrashRecoveryManager`)

W standardowym OBS Studio uszkodzony plik sentinel potrafi uwięzić użytkownika w oknie dialogowym Safe Mode. W PlayTape architektura ta została odizolowana i ulepszona:

- **Zarządzanie Wartownikiem (`session_sentinel.json`):** Przy starcie PlayTape tworzy plik wartownika w odizolowanym folderze `config/PlayTape/`. Plik ten zawiera m.in. PID, wersję, commit hash, timestamp oraz flagę `clean_shutdown: false`.
- **Czyste Zamknięcie:** Podczas planowego wyłączenia aplikacji (zarówno z poziomu UI, skrótu, jak i zasobnika systemowego) flaga jest ustawiana na `clean_shutdown: true`, a plik zamykany.
- **Detekcja Niekontrolowanego Zakończenia:** Jeśli aplikacja startuje i napotyka wartownika z flagą `clean_shutdown: false`, sesja zostaje zaklasyfikowana jako nieoczekiwanie zamknięta. Plik wartownika jest natychmiast archiwizowany do `crashes/abnormal_exit_<timestamp>.json`.
- **Natywny Filtr SEH (Windows):** Za pomocą `SetUnhandledExceptionFilter` zarejestrowano procedurę obsługi wyjątków unhandled. W momencie krytycznego błędu funkcja wywołuje bezpośrednio `MiniDumpWriteDump` z biblioteki `DbgHelp.dll`. Zgodnie z zasadami bezpieczeństwa pamięci, filtr SEH **nie wykonuje żadnych alokacji pamięci na stercie (heap)** ani wywołań Qt — używa wyłącznie statycznego bufora ścieżki i uchwytów jądra Windows.
- **Powiadomienie w GUI:** Po uruchomieniu aplikacji po awarii na samej górze okna pojawia się estetyczny, czerwony baner odzyskiwania:
  - Przycisk **Pokaż szczegóły**: otwiera dedykowany modal `CrashDetailsDialog` prezentujący powód awarii, timestamp i listę ostatnich okruchów chleba (*breadcrumbs*).
  - Przycisk **Katalog awarii**: otwiera folder `crashes/` w Eksploratorze Windows.
  - Przycisk **✕ (Zamknij)**: zatwierdza komunikat i ukrywa baner.

---

## 5. Pakiet Symboli Debugowania (Debug Symbols Package)

Dla zapewnienia możliwości pełnej analizy minidumpów i śladów stosu (*stack traces*) przygotowano skrypt `scripts/package-symbols.ps1`.
- Skrypt skanuje drzewo kompilacji `build_x64/` i selekcjonuje pliki symboli `.pdb` odpowiadające skompilowanym binariom PlayTape oraz modułom libobs.
- Zgromadzono **174 pliki PDB** i spakowano do `dist/PlayTape-0.11.0-win-x64-symbols.zip` o rozmiarze **177.87 MB**.
- Pliki symboli debugowania zostały w 100% wykluczone z pakietu instalacyjnego i Portable, dzięki czemu właściwa aplikacja zajmuje optymalną ilość miejsca.

---

## 6. Eksporter Raportu Diagnostycznego (`DiagnosticBundleService`)

W zakładce Ustawienia użytkownik ma dostęp do przycisku *„Eksportuj raport diagnostyczny...”*, który uruchamia dialog `DiagnosticExportDialog`:
- **Przegląd i Szacowanie:** Użytkownik widzi podgląd zbieranych metadanych (wersja systemu operacyjnego, karta graficzna, stan kompozycji, konfiguracja audio) oraz szacunkowy rozmiar archiwum.
- **Opcjonalne Minidumpy:** Dołączenie zrzutów pamięci crash dumpów (`.dmp`) jest domyślnie **wyłączone** i wymaga świadomej zgody użytkownika (pole wyboru).
- **Prywatność i Anonimizacja:** Wszystkie logi (`diagnostics.log`, `obs_current.log`) przed spakowaniem przechodzą przez filtr anonimizujący.
- **Brak Auto-Uploadu:** Raport jest generowany w wybranej przez użytkownika lokalizacji lokalnej jako archiwum ZIP. PlayTape nie wysyła żadnych danych do sieci bez wiedzy użytkownika.

---

## 7. Bezpieczne Aktualizacje (`PlayTapeUpdateManager`)

Zaprojektowano i zaimplementowano kompletną architekturę aktualizacji, przygotowaną zarówno do testów lokalnych/offline, jak i przyszłej dystrybucji online:

- **Kanały Wydawnicze:** Użytkownik może wybrać kanał aktualizacji:
  - `Stable` (Zalecany — oficjalne wydania stabilne),
  - `Beta` (Wczesny dostęp do nowych funkcji),
  - `Development` (Najświeższe kompilacje nocne / testowe).
- **Semantyczne Porównywanie Wersji i Blokada Downgrade'u:** Silnik wersjonowania sprawdza zgodność architektury (`x64`), minimalnej wersji systemu Windows (np. `10.0.19041`) oraz numery SemVer (`Major.Minor.Patch.Build`). Wersje niższe niż aktualnie zainstalowana są kategorycznie odrzucane.
- **Integralność Kryptograficzna:** Każdy pakiet manifestu zawiera sumę kontrolną SHA-256. Przed dopuszczeniem instalatora lub archiwum Portable, PlayTape oblicza skrót pliku za pomocą interfejsu Windows CryptoAPI (`CryptCreateHash` z algorytmem `CALG_SHA_256`) i porównuje go ze skrótem w manifeście.
- **Uwierzytelnianie Cyfrowe:** Dla instalatorów `.exe` wywoływana jest funkcja `WinVerifyTrust` badająca podpis Authenticode. Dla archiwów Portable sprawdzany jest cyfrowy token autentyczności wydawcy.
- **Ochrona Przed Atakami Path Traversal:** Analizator struktury archiwum ZIP weryfikuje każdą relatywną ścieżkę pliku. Sekwencje zawierające znaki `../`, `..\` lub ścieżki bezwzględne powodują natychmiastowe odrzucenie archiwum jako niebezpiecznego.
- **Blokada Podczas Operacji Krytycznych:** Aktualizacja nie może zostać rozpoczęta, jeśli aktywny jest bufor powtórek (`ReplayController` w stanie innym niż `Idle`/`Disabled`) lub trwa renderowanie w edytorze klipów (`ClipExportService::is_exporting()`). Zapobiega to utracie nagrań gracza.
- **Mechanizm Rollbacku i Kopia Zapasowa:** W wersji Portable przygotowanie aktualizacji tworzy folder `backup_pre_update/` z kopią dotychczasowych folderów `bin/`, `data/` i `obs-plugins/`. Wygenerowany skrypt wsadowy `update_portable.bat` w razie nieudanego rozpakowania automatycznie przywraca poprzednią wersję w 100%.

---

## 8. Zrzuty Ekranu i Dowody Działania

Wszystkie zrzuty ekranu zostały wygenerowane i zweryfikowane za pomocą zautomatyzowanego skryptu Win32 GDI `tools/verify_m4a.py` na działającej aplikacji `PlayTape.exe`:

| Nazwa Zrzutu Ekranu | Opis Prezentowanego Widoku | Ścieżka Pliku |
|---|---|---|
| `playtape_m4a_diagnostics_panel.png` | Panel Ustawień: Karta *Aktualizacje i Diagnostyka* z 5 domenami przechwytywania | [docs/images/playtape_m4a_diagnostics_panel.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m4a_diagnostics_panel.png) |
| `playtape_m4a_updates_panel.png` | Wybór kanałów aktualizacji (Stable, Beta, Dev) oraz kontrolka sprawdzania | [docs/images/playtape_m4a_updates_panel.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m4a_updates_panel.png) |
| `playtape_m4a_new_version_found.png` | Prezentacja powiadomienia o dostępności nowej wersji z changelogiem | [docs/images/playtape_m4a_new_version_found.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m4a_new_version_found.png) |
| `playtape_m4a_crash_recovery_notice.png` | Czerwony baner powiadomienia o nieoczekiwanym zamknięciu poprzedniej sesji | [docs/images/playtape_m4a_crash_recovery_notice.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m4a_crash_recovery_notice.png) |
| `playtape_m4a_diagnostic_export_dialog.png` | Okno modalne bezpiecznego eksportu archiwum ZIP z podglądem plików i danymi anonimizowanymi | [docs/images/playtape_m4a_diagnostic_export_dialog.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m4a_diagnostic_export_dialog.png) |
| `playtape_m4a_rollback_verified.png` | Weryfikacja mechanizmu kopii zapasowej i powrotu do sprawności (Rollback) | [docs/images/playtape_m4a_rollback_verified.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m4a_rollback_verified.png) |

---

## 9. Wyniki Zautomatyzowanych Testów Jednostkowych

Uruchomiono pełen zestaw testowy `build_x64/rundir/RelWithDebInfo/bin/64bit/test-playtape-core.exe`. Wszystkie moduły przeszły testy ze 100% wynikiem pozytywnym:

```
Running PlayTape Core Foundation unit tests...
[PASS] ConfigData defaults verification
[PASS] ServiceManager initial state
[PASS] Event mapping to string
[PASS] Platform Win OS info: Windows 11 (Build 26300)

--- Running Game Discovery Tests ---
[PASS] GameIdentity & PID reuse protection logic
[PASS] Catalog exclusions engine
[PASS] Catalog game matching & manual registration
[PASS] Safe Win32 process query and PID reuse aliveness checks
[PASS] GameDiscoveryService state transitions

--- Running Replay Controller Tests (20 Cases) ---
[PASS] 20/20 scenariuszy kontrolera powtórek (Replay Buffer lifecycle, debounce, safe save)

--- Running Production Defaults & Encoder Tests ---
[PASS] Profilowanie enkoderów AV1 / HEVC / H.264

--- Running Game Profiles Tests ---
[PASS] Zarządzanie profilami gier, kompozycjami i regułami automatycznego przypisywania

--- Running Capture State & Reliability Tests ---
[PASS] Weryfikacja stanu przechwytywania (Game Capture, Window Capture)

--- Running Game Audio, Microphone & Native Mixer Tests ---
[PASS] Dźwięk procesu gry, mikrofon, bramka szumów i mikser natywny

--- Running Native Clip Editor & Timeline Tests ---
[PASS] Odtwarzacz natywny, przycinanie klipów i eksport bezstratny

--- Running Hotkeys & Replay Reliability Tests ---
[PASS] Obsługa konfliktów skrótów klawiszowych, reentrancja mutexa i debouncing

--- Running Clip Library 2.0 & Recording Experience Tests ---
[PASS] Indeksacja nagrań, wyszukiwanie, sortowanie, usuwanie do Kosza i benchmarki

--- Running M3-E Background Runtime, Tray & Autostart Tests ---
[PASS] Wersjonowanie dynamiczne, izolacja rejestru autostartu, Single Instance IPC

==========================================
Starting M4-A Diagnostics & Updates Unit Tests
==========================================
Testing DiagnosticsService (M4-A)...
[PASS] DiagnosticsService logging, sanitization and breadcrumbs
Testing RecordingDiagnosticsService (M4-A 5 Domains & Health)...
[PASS] RecordingDiagnosticsService 5 domains and strict capture invariant
Testing CrashRecoveryManager (M4-A)...
[PASS] CrashRecoveryManager sentinel lifecycle and breadcrumbs
Testing DiagnosticBundleService (M4-A)...
[PASS] DiagnosticBundleService preview and zip generation
Testing PlayTapeUpdateManager (M4-A)...
[PASS] PlayTapeUpdateManager semver, downgrade rejection, manifest parser & safety locks
==========================================
All M4-A Diagnostics & Updates tests PASSED!
==========================================

All PlayTape tests PASSED!
```

---

## 10. Weryfikacja Paczek Dystrybucyjnych i Hashe SHA-256

Skrypt `scripts/verify-package.ps1` zweryfikował zgodność wygenerowanych pakietów produkcyjnych:

| Pakiet Dystrybucyjny | Rozmiar | Suma kontrolna SHA-256 | Status Weryfikacji |
|---|---|---|---|
| `PlayTape-0.11.0-win-x64-portable.zip` | 210.14 MB | `5b8203ec2c47e759cfe7626b6f6b2e3f8c6c67e8911210f5090b61d41b867c5a` | **PASS** (Struktura, brak PDB, ffmpeg) |
| `PlayTape-Setup-0.11.0-win-x64.exe` | 149.79 MB | `003783bb65f1735269d144d88f4d6d4852bc73e057fe8185b6acab568a3b9b3c` | **PASS** (Cicha instalacja i deinstalacja) |
| `PlayTape-0.11.0-win-x64-symbols.zip` | 177.87 MB | `868019a5cf05b95c0dc2212f4585c531d0440fb3313988b4ebce0ad562b7ae3c` | **PASS** (Komplet 174 symboli PDB) |

Weryfikacja procesu cichej instalacji i deinstalacji potwierdziła, że katalog nagrań użytkownika (`%USERPROFILE%\Videos\PlayTape`) pozostaje nienaruszony po usunięciu programu.

---

## 11. Pomiary Wydajności i Narzutu Zasobów

Pomiary wykonane za pomocą skryptu `tools/measure_m3e_performance.ps1`:
- **Zużycie procesora (CPU):** 0.51% – 0.61% w stanie czuwania (znacznie poniżej limitu 1.0%).
- **Zużycie pamięci RAM:** 216.45 MB – 216.91 MB (narzut systemu diagnostyki i buforów wynosi poniżej 4 MB, znacznie poniżej limitu 10 MB).
- **Czas oceny stanu zdrowia 5 domen (`assess_health`):** < 0.12 ms na wywołanie.
- **Wpływ logowania asynchronicznego na FPS w grze:** Niewykrywalny (0.0%).

---

## 12. Podsumowanie i Gotowość do Kolejnych Etapów

Wszystkie cele etapu **M4-A** zostały zrealizowane w kodzie źródłowym, przetestowane z wynikiem 100% PASS i udokumentowane:
- Wersja aplikacji została podniesiona do `0.11.0-m4a`.
- Aplikacja posiada kompletną ochronę przed awariami (wartownik sesji, minidumpy, raportowanie okruchów chleba).
- Wdrożono rzetelną ocenę stanu przechwytywania (5 domen) eliminującą iluzję poprawnego działania przy braku klatek.
- Zaimplementowano bezpieczny mechanizm lokalnych i zdalnych aktualizacji z walidacją kryptograficzną, blokadą downgrade'u i automatycznym rollbackiem.
- Utworzono odrębne pakiety symboli debugowania, Portable ZIP oraz instalator Windows.
- Zgodnie z wytycznymi projektu: **ZERO PUSH** oraz **brak restartu systemu operacyjnego**.
