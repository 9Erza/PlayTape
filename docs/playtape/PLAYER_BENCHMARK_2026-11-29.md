# PlayTape - benchmark odtwarzacza 4K (2026-11-29)

Pomiar izolowanego `NativeVideoPlayer`, bez uruchamiania PlayTape/OBS i bez
przechwytywania. Test generuje lokalne klipy syntetyczne i mierzy:

- `load()` - otwarcie pliku i pierwsza klatka,
- `seek(1500)` - czas od żądania do gotowej klatki,
- `max_ui_gap_ms` - maksymalna przerwa 5 ms timera UI podczas 1,2 s odtwarzania,
- `max_seek_gap_ms` - maksymalna przerwa tego samego timera podczas seeku,
- `private_delta_mb` - wzrost pamięci prywatnej procesu po `load` (Windows),
- pozycję po seeku,
- `hw` - 1, gdy dekoder D3D11VA był aktywny (PERF-02).

## Metoda

```powershell
$env:PATH = "$PWD\build_x64\rundir\RelWithDebInfo\bin\64bit;$env:PATH"
$env:QT_QPA_PLATFORM='minimal'
.\build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe --video-benchmark
```

Klipy: `testsrc2`, 2 s, 60 fps, 1280×720 preview, H.264 (`libx264 ultrafast`)
i AV1 (`libsvtav1 preset 13`). MSVC RelWithDebInfo, Ryzen 7 7800X3D.

## Po PERF-02: D3D11VA dla 4K AV1 (bieżący)

Heurystyka: sprzętowy dekoder tylko dla AV1 o powierzchni ≥ 2560×1440. Ramka z GPU jest
przenoszona do CPU (`av_hwframe_transfer_data`) i skalowana w workerze, więc UI/audio bez zmian.
`PLAYTAPE_DISABLE_HWDECODE=1` wymusza software, `PLAYTAPE_FORCE_HWDECODE=1` wymusza sprzęt
(diagnostyka; H.264 wypada wtedy gorzej).

| Klip | load (ms) | seek 1500 (ms) | max UI gap (ms) | max seek gap (ms) | private delta (MB) | hw |
|---|---:|---:|---:|---:|---:|---:|
| 1080p H.264 | 16 | 35 | 6 | 5 | +27 | 0 |
| 4K H.264 | 64 | 140 | 6 | 7 | +85 | 0 |
| 1080p AV1 | 45 | 335 | 7 | 6 | +167 | 0 |
| **4K AV1** | **201** | **710** | **7** | **6** | **+249** | **1** |

Dla porównania 4K AV1 bez sprzętu (`PLAYTAPE_DISABLE_HWDECODE=1`):

| Klip | load (ms) | seek 1500 (ms) | max UI gap (ms) | max seek gap (ms) | private delta (MB) | hw |
|---|---:|---:|---:|---:|---:|---:|
| 4K AV1 (software) | 190 | 1034 | 6 | 11 | +628 | 0 |

Wymuszony sprzęt dla pozostałych kodeków (tylko diagnostyka):

| Klip | load (ms) | seek 1500 (ms) | private delta (MB) |
|---|---:|---:|---:|
| 1080p H.264 | 94 | 95 | +174 |
| 4K H.264 | 123 | 270 | +392 |
| 1080p AV1 | 90 | 206 | +54 |
| 4K AV1 | 118 | 650 | +155 |

Wniosek: 4K AV1 zyskuje ~25-35% na seeku i ~60% pamięci; H.264 i 1080p AV1 są szybsze
na software, dlatego heurystyka jest wąska. Load 4K AV1 jest o ~10-40 ms wolniejszy
(inicjalizacja D3D11), ale seek i pamięć wygrywają.

## Po PERF-01b: całe dekodowanie na wątku roboczym

Worker: demux + wideo + audio + skalowanie do rozmiaru podglądu. UI konsumuje
kolejkę 3 klatek i maks. 1 s PCM według zegara prezentacji.

| Klip | load (ms) | seek 1500 (ms) | max UI gap (ms) | max seek gap (ms) | private delta (MB) |
|---|---:|---:|---:|---:|---:|
| 1080p H.264 | 24 | 39 | 7 | 6 | +27 |
| 4K H.264 | 50 | 130 | 7 | 7 | +86 |
| 1080p AV1 | 59 | 220 | 6 | 6 | +164 |
| 4K AV1 | 130 | 810 | **6–11** | **6** | +627 |

## Po PERF-01a: seek na wątku, odtwarzanie jeszcze w UI

| Klip | load (ms) | seek 1500 (ms) | max UI gap (ms) | max seek gap (ms) | private delta (MB) |
|---|---:|---:|---:|---:|---:|
| 1080p H.264 | 17 | 35 | 11 | 6 | +31 |
| 4K H.264 | 54 | 115 | 15 | 6 | +114 |
| 1080p AV1 | 39 | 230 | 24 | 6 | +171 |
| 4K AV1 | 121 | 905 | 72 | 6 | +655 |

## Przed PERF-01a: seek blokował wątek UI

| Klip | load (ms) | seek 1500 (ms) | max UI gap (ms) | private delta (MB) |
|---|---:|---:|---:|---:|
| 1080p H.264 | 14 | 29 | 10 | +31 |
| 4K H.264 | 46 | 124 | 13 | +114 |
| 1080p AV1 | 43 | 209 | 21 | +172 |
| 4K AV1 | 114 | 828 | 59 | +654 |

## Wnioski

- **Odtwarzanie 4K AV1 nie blokuje już UI.** Najdłuższa przerwa pętli UI spadła
  z 56–72 ms do **6–11 ms** (rozdzielczość timera 5 ms). 1080p i 4K H.264 oraz
  1080p AV1 mają 6–7 ms.
- **Seek nadal nie blokuje UI** (6 ms), a jego czas po PERF-02 dla 4K AV1 spadł
  z ~850-1030 ms (software) do **640-735 ms** dzięki D3D11VA. Pamięć 4K AV1 spadła
  z +628 MB do **+246-249 MB**. To nadal koszt transferu i dekodowania od klatki
  kluczowej, ale wyraźnie niższy.
- Pamięć po `load` dla 4K AV1 spadła z +655 MB (przed PERF-01b) do +627 MB
  (software) i +246-249 MB (sprzęt): worker skaluje klatki do rozmiaru podglądu
  i trzyma tylko 3 z nich.
- Worker czeka na zwolnienie kolejki (condition variable), więc po zapełnieniu
  buforów nie ma pętli ani odpytywania; po wstrzymaniu dekodowanie zatrzymuje się
  po 3 klatkach i 1 s PCM.
- To nie jest odbiór aplikacji ani pomiar w grze. Rzeczywiste odtwarzanie,
  fizyczne audio Windows, 4K AV1 na sprzęcie właściciela i FPS w grze pozostają
  **NOT TESTED**.

## Następny krok

Odbiór aplikacji i GPU właściciela. Ewentualny zero-copy rendering D3D11 (bez
transferu każdej klatki do CPU) dopiero po pomiarze; ścieżka software pozostaje
fallbackiem. Osobno: Snap Layouts na customowym przycisku maksymalizacji.
