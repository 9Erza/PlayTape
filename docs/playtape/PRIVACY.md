# PlayTape — Prywatność

PlayTape działa lokalnie. Nie ma kont, chmury, telemetrii ani reklam.

## Co aplikacja wysyła do sieci

Sama aplikacja PlayTape domyślnie nic nie wysyła. Wyjątek do usunięcia (PRIV-01): odziedziczony moduł OBS
`rtmp-services` przy starcie pobiera listę serwisów streamingowych z `obsproject.com`.

Wyjątki, zawsze lokalne lub włączane świadomie:

| Funkcja | Ruch | Kiedy |
|---|---|---|
| Smart Clips CS2 (GSI) | `127.0.0.1` — lokalny serwer HTTP PlayTape odbiera dane od CS2 | tylko gdy Smart Clips i CS2 są włączone; CS2 wysyła dane na localhost |
| Smart Clips Dota 2 (GSI) | `127.0.0.1` — ten sam lokalny serwer co CS2 | tylko gdy Smart Clips i Dota 2 są włączone |
| Smart Clips LoL | `127.0.0.1:2999` — odczyt Live Client Data API | tylko podczas meczu LoL (SC-04) |
| Aktualizacje OBS | **wyłączone** w buildzie PlayTape (`EnableAutoUpdates=false`, brak What's New) | nigdy automatycznie |
| Aktualizacje PlayTape | jedno zapytanie HTTPS `GET api.github.com/repos/9Erza/PlayTape/releases/latest` (nagłówek `User-Agent: PlayTape-UpdateCheck/<wersja>`, bez danych użytkownika); nic nie jest pobierane ani instalowane, wynik to tylko powiadomienie z linkiem (REL-04, DEC-6) | tylko po kliknięciu „Sprawdź aktualizacje” albo raz dziennie przy starcie, jeśli użytkownik sam włączy tę opcję (domyślnie **wyłączona**) |

## Co jest zapisywane lokalnie

- nagrania: `%USERPROFILE%\Videos\PlayTape` (lub folder wybrany w Ustawieniach),
- konfiguracja i indeks klipów: `%APPDATA%\PlayTape` (albo `config/` w trybie portable),
- logi i raporty diagnostyczne: folder wskazany w Ustawieniach → Diagnostyka.

## Diagnostyka

Eksport paczki diagnostycznej tworzy plik lokalnie. Nic nie jest wysyłane
automatycznie — plik przekazujesz sam, jeśli chcesz.

## Uprawnienia

PlayTape nie prosi o logowanie do Twitch/YouTube. Funkcje streamingu OBS są
nieużywane w interfejsie PlayTape.

- Przechwytywanie obrazu tylko przez interfejsy Windows (Windows Graphics Capture; ekran przez DXGI Desktop
  Duplication i tylko na wyraźny wybór użytkownika). Bez wstrzykiwania DLL, hooków w procesach gier, czytania ich
  pamięci, sterowników, usług i symulowania wejścia. Nie jest to certyfikat ani zgoda dostawcy anti-cheat.
- Bez `SeDebugPrivilege`; o procesach gier odczytywane są tylko metadane (`PROCESS_QUERY_LIMITED_INFORMATION`).
- Skróty OBS odczytują stan klawiszy (`GetAsyncKeyState`, tylko odczyt).
- Wtyczki OBS innych firm z `ProgramData` nie są ładowane.
- Okno przechwytywane zawiera wszystko, co w nim widać; Display Capture nagrywa cały monitor, także inne programy.
