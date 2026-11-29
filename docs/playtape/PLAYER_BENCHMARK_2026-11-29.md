# PlayTape - benchmark odtwarzacza 4K (2026-11-29)

Pomiar izolowanego `NativeVideoPlayer`, bez uruchamiania PlayTape/OBS i bez
przechwytywania. Test generuje lokalne klipy syntetyczne i mierzy:

- `load()` - otwarcie pliku i pierwsza klatka,
- `seek(1500)` - czas od żądania do gotowej klatki,
- `max_ui_gap_ms` - maksymalna przerwa 5 ms timera UI podczas 1,2 s odtwarzania,
- `max_seek_gap_ms` - maksymalna przerwa tego samego timera podczas seeku
  (PERF-01a: dekodowanie poza wątkiem UI),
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

## Wynik po PERF-01a (seek na wątku roboczym)

| Klip | load (ms) | seek 1500 (ms) | max UI gap (ms) | max seek gap (ms) | private delta (MB) |
|---|---:|---:|---:|---:|---:|
| 1080p H.264 | 17 | 35 | 11 | 6 | +31 |
| 4K H.264 | 54 | 115 | 15 | 6 | +114 |
| 1080p AV1 | 39 | 230 | 24 | 6 | +171 |
| 4K AV1 | 121 | 905 | 72 | 6 | +655 |

## Przed PERF-01a (seek blokował wątek UI)

| Klip | load (ms) | seek 1500 (ms) | max UI gap (ms) | private delta (MB) |
|---|---:|---:|---:|---:|
| 1080p H.264 | 14 | 29 | 10 | +31 |
| 4K H.264 | 46 | 124 | 13 | +114 |
| 1080p AV1 | 43 | 209 | 21 | +172 |
| 4K AV1 | 114 | 828 | 59 | +654 |

Wcześniejszy pomiar z PR #119: 4K AV1 load 119 ms, seek 918 ms, gap 70 ms,
+653 MB. Różnice w granicach szumu pomiarowego.

## Wnioski

- **Seek nie blokuje już UI.** Najdłuższa przerwa pętli UI podczas seeku to 6 ms
  (rozdzielczość timera 5 ms) na każdym klipie, także 4K AV1. Wcześniej cały
  seek (0,8-0,9 s dla 4K AV1) wykonywał się w wątku UI.
- Czas seeku 4K AV1 (905 ms) nie zmienił się - to koszt dekodowania
  software'owego od klatki kluczowej, nie narzut wątku.
- **Odtwarzanie 4K AV1 nadal ma przerwę 72 ms** (`max_ui_gap_ms`) - dekodowanie
  odtwarzania zostaje w wątku UI i jest osobnym zadaniem (PERF-01b).
- Pamięć po `load` bez istotnej zmiany (+655 MB dla 4K AV1); wątek nie dodaje
  własnej kolejki klatek.
- To nie jest odbiór aplikacji ani pomiar w grze. Rzeczywiste suwaki, fizyczne
  audio Windows, 4K AV1 na sprzęcie właściciela i FPS w grze pozostają
  **NOT TESTED**.

## Następny krok

PERF-01b: ograniczona kolejka klatek i dekodowanie odtwarzania poza wątkiem UI,
z zachowaniem zegara prezentacji i kolejki PCM. D3D11VA dopiero po powtórzeniu
benchmarku i potwierdzeniu korzyści; ścieżka programowa pozostaje punktem
odniesienia.
