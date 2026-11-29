# PlayTape — baseline odtwarzacza 4K (2026-11-29)

Pomiar izolowanego `NativeVideoPlayer`, bez uruchamiania PlayTape/OBS i bez
przechwytywania. Test generuje lokalne klipy syntetyczne i mierzy:

- `load()` — otwarcie pliku i pierwsza klatka,
- `seek(1500)` — czas seeku po pauzie,
- `max_ui_gap_ms` — maksymalna przerwa 5 ms timera pętli UI podczas 1,2 s odtwarzania,
- `private_delta_mb` — wzrost pamięci prywatnej procesu po `load` (Windows),
- pozycję po seeku.

## Metoda

```powershell
$env:PATH = "$PWD\build_x64\rundir\RelWithDebInfo\bin\64bit;$env:PATH"
$env:QT_QPA_PLATFORM='minimal'
.\build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe --video-benchmark
```

Klipy: `testsrc2`, 2 s, 60 fps, 1280×720 preview, H.264 (`libx264 ultrafast`)
i AV1 (`libsvtav1 preset 11`). MSVC RelWithDebInfo, Ryzen 7 7800X3D.

## Baseline

| Klip | load (ms) | seek 1500 (ms) | max UI gap (ms) | private delta (MB) |
|---|---:|---:|---:|---:|
| 1080p H.264 | 16 | 27 | 10 | +31 |
| 4K H.264 | 52 | 172 | 25 | +114 |
| 1080p AV1 | 36 | 248 | 32 | +172 |
| 4K AV1 | 119 | 918 | 70 | +653 |

## Wnioski

- 4K AV1 nadal blokuje wątek UI: seek ~0,9 s i przerwa timera ~70 ms.
- Samo skalowanie `sws` do 1280×720 nie jest głównym kosztem; dominuje dekodowanie
  software’owe i kolejka klatek.
- Pamięć po `load` jest wysoka (AV1 4K: +653 MB); trzeba sprawdzić, ile z tego
  zwalnia się po `unload` i czy dekoder ogranicza liczbę wątków/klatek.
- To nie jest odbiór aplikacji ani pomiar w grze. Realne audio Windows, 4K AV1
  na sprzęcie właściciela i FPS w grze pozostają **NOT TESTED**.

## Następny krok

Osobny PR na bounded kolejkę i dekodowanie poza wątkiem UI, z anulowaniem
starego seeku przy zmianie pliku. D3D11VA dopiero po powtórzeniu benchmarku
i potwierdzeniu korzyści; ścieżka programowa pozostaje punktem odniesienia.
