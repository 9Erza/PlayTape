# PlayTape - benchmark odtwarzacza 4K (2026-11-29)

Pomiar izolowanego `NativeVideoPlayer`, bez uruchamiania PlayTape/OBS i bez
przechwytywania. Test generuje lokalne klipy syntetyczne i mierzy:

- `load()` - otwarcie pliku i pierwsza klatka,
- `seek(1500)` - czas od żądania do gotowej klatki,
- `max_ui_gap_ms` - maksymalna przerwa 5 ms timera UI podczas 1,2 s odtwarzania,
- `max_seek_gap_ms` - maksymalna przerwa tego samego timera podczas seeku,
- `private_delta_mb` - wzrost pamięci prywatnej procesu po `load` (Windows),
- pozycję po seeku.

## Metoda

```powershell
$env:PATH = "$PWD\build_x64\rundir\RelWithDebInfo\bin\64bit;$env:PATH"
$env:QT_QPA_PLATFORM='minimal'
.\build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe --video-benchmark
```

Klipy: `testsrc2`, 2 s, 60 fps, 1280×720 preview, H.264 (`libx264 ultrafast`)
i AV1 (`libsvtav1 preset 13`). MSVC RelWithDebInfo, Ryzen 7 7800X3D.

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
- **Seek nadal nie blokuje UI** (6 ms), a jego czas jest taki sam jak po PERF-01a
  (4K AV1 ~810 ms). To koszt dekodowania software'owego od klatki kluczowej.
- Pamięć po `load` dla 4K AV1 spadła z +655 MB do +627 MB: worker skaluje klatki
  do rozmiaru podglądu i trzyma tylko 3 z nich.
- Worker czeka na zwolnienie kolejki (condition variable), więc po zapełnieniu
  buforów nie ma pętli ani odpytywania; po wstrzymaniu dekodowanie zatrzymuje się
  po 3 klatkach i 1 s PCM.
- To nie jest odbiór aplikacji ani pomiar w grze. Rzeczywiste odtwarzanie,
  fizyczne audio Windows, 4K AV1 na sprzęcie właściciela i FPS w grze pozostają
  **NOT TESTED**.

## Następny krok

D3D11VA (sprzętowe dekodowanie 4K AV1) dopiero po powtórzeniu benchmarku
i potwierdzeniu korzyści na sprzęcie właściciela; ścieżka programowa pozostaje
punktem odniesienia.
