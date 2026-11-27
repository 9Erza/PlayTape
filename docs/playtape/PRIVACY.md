# PlayTape — Prywatność

PlayTape działa lokalnie. Nie ma kont, chmury, telemetrii ani reklam.

## Co aplikacja wysyła do sieci

Domyślnie **nic**.

Wyjątki, zawsze lokalne lub włączane świadomie:

| Funkcja | Ruch | Kiedy |
|---|---|---|
| Smart Clips CS2 (GSI) | `127.0.0.1` — lokalny serwer HTTP PlayTape odbiera dane od CS2 | tylko gdy Smart Clips i CS2 są włączone; CS2 wysyła dane na localhost |
| Smart Clips LoL | `127.0.0.1:2999` — odczyt Live Client Data API | tylko podczas meczu LoL (SC-04) |
| Aktualizacje OBS | **wyłączone** w buildzie PlayTape (`EnableAutoUpdates=false`, brak What's New) | nigdy automatycznie |
| Aktualizacje PlayTape | w tym wydaniu brak połączenia z siecią; przyszły kanał „tylko powiadomienie” wymaga decyzji DEC-6 | — |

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
