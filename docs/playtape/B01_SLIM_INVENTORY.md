# B-01 — inwentaryzacja paczki slim (2026-11-29)

Cel: pokazać, co realnie zajmuje miejsce i co można rozważać jako opcję, **bez decyzji o usuwaniu**
i bez uruchamiania aplikacji. DEC-3 obowiązuje: źródło „Przeglądarka” (CEF) zostaje, więc
`ENABLE_BROWSER=OFF` nie jest opcją.

## Metoda

Świeży staging zbudowany przez `scripts/package-portable.ps1 -StageOnly` z bieżącego
`build_x64/rundir/RelWithDebInfo` (Release/RelWithDebInfo), bez PDB, z podpisanymi hookami OBS.
Rozmiary z `Get-ChildItem -Recurse -File | Measure-Object Length`. To nie jest pomiar RAM ani
czasu startu.

## Wynik

| Obszar | Rozmiar |
|---|---:|
| Cała paczka (staging) | **511,3 MB** |
| `core/` | 393,1 MB |
| `bin/64bit/` | 108,3 MB |
| `data/` | 9,9 MB |
| `core/obs-browser` (CEF) | **359,0 MB** |
| `core/playtape-core` | 4,5 MB |
| `bin/64bit/avcodec-62.dll` | 36,2 MB |
| `bin/64bit/PlayTape.exe` | 10,4 MB |
| `bin/64bit/Qt6Core.dll` | 9,9 MB |
| `bin/64bit/obs64.exe` (duplikat?) | 9,9 MB |
| `bin/64bit/Qt6Gui.dll` | 7,9 MB |
| `bin/64bit/Qt6Widgets.dll` | 6,2 MB |
| `bin/64bit/avfilter-11.dll` | 4,1 MB |
| `data/obs-studio` | 6,3 MB |
| `data/obs-scripting` | 3,5 MB |

`core/obs-browser` to 70% paczki. Bez CEF nie da się istotnie zmniejszyć paczki; wszystko inne
poza CEF to około 150 MB.

## Kandydaci do paczki slim (do decyzji, nie usuwane teraz)

| Komponent | MB | Ryzyko / uwaga |
|---|---:|---|
| `aja`, `aja-output-ui` | 8,4 | sprzęt broadcast AJA; poza typowym gamingiem |
| `decklink`, `decklink-output-ui`, `decklink-captions` | 0,7 | DeckLink; poza typowym gamingiem |
| `vlc-video` | 0,1 | odtwarzanie VLC; mały zysk |
| `obs-websocket` | 3,1 | zdalne sterowanie; PlayTape go nie używa, ale OBS może |
| `obs-webrtc` | 0,5 | wyjście WebRTC; poza zakresem |
| `obs-vst` | 0,1 | wtyczki VST; audio użytkownika może zależeć |
| `nv-filters` | 0,2 | filtry NVIDIA; opcjonalne |
| `frontend-tools` | 1,2 | skrypty OBS; prawdopodobnie opcjonalne |
| `data/obs-scripting` | 3,5 | Python/Lua; opcjonalne dla PlayTape |
| `obs64.exe` | 9,9 | prawdopodobnie duplikat `PlayTape.exe`; sprawdzić przed usunięciem |
| `obs-qsv-test.exe` | 0,8 | plik testowy; nie powinien trafić do paczki |

Realistyczny zysk bez CEF: około **20–30 MB** plus higiena `obs64.exe`/`obs-qsv-test.exe`.
To nie uzasadnia osobnej „slim” paczki tylko dla rozmiaru; sens może mieć jako paczka
„bez broadcast/websocket” lub dla mniejszego RAM/startu, ale to trzeba zmierzyć.

## Rekomendacja

1. Nie usuwać CEF (DEC-3).
2. Najpierw zrobić higienę paczki: wykluczyć `obs-qsv-test.exe`, sprawdzić `obs64.exe`,
   upewnić się, że `verify-package.ps1` tego pilnuje.
3. Osobno zmierzyć RAM/start dla pełnej i hipotetycznej slim; bez pomiaru nie wybierać
   domyślnej paczki.
4. Dopiero potem właściciel decyduje, które komponenty opcjonalne są akceptowalne.

## Czego nie zweryfikowano

- Rzeczywisty RAM, start i stabilność paczki slim.
- Zależności OBS od `obs-websocket`, `frontend-tools`, `obs-scripting`.
- Działanie packi po usunięciu `obs64.exe` (wymaga testu na czystym profilu).
