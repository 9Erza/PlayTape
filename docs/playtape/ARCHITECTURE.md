# PlayTape — Architektura Systemu (System Architecture)

## 1. Przegląd Architektury Warstwowej

PlayTape wykorzystuje wielowarstwową architekturę, w której kluczową zasadą jest **separacja odpowiedzialności** oraz **minimalizacja modyfikacji rdzennego silnika libobs**.

```
+--------------------------------------------------------------------------+
|                       PlayTape Presentation Layer                        |
|  +--------------------+  +----------------------+  +------------------+  |
|  |  Gamer Dashboard   |  | Clip Library & Trim  |  |  Settings & Tray |  |
|  |  (Qt 6 Widgets/QML)|  | (Qt 6 Media Player)  |  | (Status/Hotkeys) |  |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                       PlayTape Core Services (IPC / Plugins)             |
|  +---------------------+  +--------------------+  +-------------------+  |
|  | Game Detection      |  | Replay Lifecycle   |  | Metadata & Clip   |  |
|  | Service (Win32 API) |  | Controller         |  | Catalog (SQLite)  |  |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                       OBS Application & Frontend API                     |
|                   (obs-frontend-api, config, locale)                     |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                       OBS Core Engine (libobs)                           |
|  +---------------------+  +--------------------+  +-------------------+  |
|  | Graphics Subsystems |  | Video/Audio Mixers |  | Encoders & Muxers |  |
|  | (D3D11 / Vulkan)    |  | (WASAPI, Resample) |  | (AMF, NVENC, QSV) |  |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                         Hardware & OS (Windows 11 x64)                   |
+--------------------------------------------------------------------------+
```

---

## 2. Podział Odpowiedzialności i Izolacja Komponentów

### A. Silnik bazowy (`libobs` & wbudowane pluginy OBS)
- **Status zmian**: **Hands-off (brak modyfikacji)**.
- `libobs` jest traktowany jako niezmienna biblioteka wykonawcza (upstream runtime).
- Wykorzystywane podsystemy:
  - `graphics-hook` / `win-capture` do bezinwazyjnego przechwytywania klatek gier DirectX 9/10/11/12, OpenGL i Vulkan.
  - `win-wasapi` do pobierania dźwięku systemowego i mikrofonu z dedykowaną obsługą procesów audio.
  - Enkodery sprzętowe: AMD AMF (`obs-ffmpeg` / `h264_texture_amf`, `h265_texture_amf`, `av1_texture_amf`), NVIDIA NVENC (`obs-nvenc`), Intel QSV (`obs-qsv11`).
  - Mechanizm bufora powtórek (`replay-buffer.c` w `libobs/util` i `obs-outputs`).

### B. Nowe moduły PlayTape (Moduły / Wtyczki OBS)
Wszelka logika biznesowa specyficzna dla PlayTape jest implementowana w postaci izolowanych modułów ładowanych przez mechanizm wtyczek OBS lub jako dedykowana biblioteka usług:

1. **`playtape-game-detector`**:
   - Monitorowanie aktywnego procesu pierwszoplanowego w Windows (`GetForegroundWindow`, hooki systemowe `SetWinEventHook` dla `EVENT_SYSTEM_FOREGROUND`).
   - Heurystyka rozpoznawania gier (wykluczenie przeglądarek, aplikacji biurowych, analiza modułów DirectX/Vulkan w procesie, baza znanych tytułów).
   - Zerowy narzut na CPU w stanie spoczynku (reakcja na zdarzenia OS, brak agresywnego pętlowego odpytywania).

2. **`playtape-replay-controller`**:
   - Zarządzanie cyklem życia bufora powtórek na podstawie sygnałów z `playtape-game-detector`.
   - Automatyczny start bufora po wejściu do gry; automatyczne bezpieczne zatrzymanie i zwolnienie pamięci RAM/VRAM po wyjściu z gry (z konfigurowalnym opóźnieniem / grace period).
   - Tryb manual override (wymuszenie działania ciągłego lub całkowite wyłączenie automatyki).

3. **`playtape-clip-indexer`**:
   - Nasłuchiwanie sygnału zapisu bufora powtórek (`OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED`).
   - Ekstrakcja metadanych: tytuł gry, data/godzina, czas trwania, rozdzielczość, bitrate, miniatura klatki kluczowej.
   - Lokalne składowanie w lekkiej bazie (np. SQLite / JSON indeks).

### C. Warstwa Prezentacji (Natywny Frontend Qt 6)
- **UI PlayTape** zastępuje klasyczny, skomplikowany układ doków OBS nowym, ergonomicznym widokiem:
  - **Status Dashboard**: wskaźnik wykrytej gry, status bufora, czas bieżący bufora, skróty klawiszowe, wskaźnik obciążenia enkodera.
  - **Clip Gallery**: widok siatki/listy zapisanych powtórek z miniaturami, filtrowaniem po grze i dacie.
  - **Quick Player & Trimmer**: natywny odtwarzacz wideo z osią czasu umożliwiający bezstratne przycięcie początku/końca (remux/stream copy bez ponownej kompresji).
  - **Uproszczony Kreator Ustawień**: intuicyjny wybór jakości (Preset: Performance / Balanced / Ultra) z automatycznym doborem enkodera sprzętowego.
- Klasyczne zaawansowane panele OBS (zaawansowane sceny, zaawansowane audio, streaming) pozostają dostępne w trybie zaawansowanym / serwisowym (opcjonalnym).

---

## 3. Strategia Alokacji Zasobów i Efektywności

1. **Zarządzanie Pamięcią Bufora Powtórek**:
   - Bufor powtórek alokuje przestrzeń w pamięci RAM lub na szybkim nośniku tymczasowym.
   - Gdy żadna gra nie jest uruchomiona, bufor jest zwalniany, co pozwala zaoszczędzić od 500 MB do kilku GB pamięci operacyjnej oraz redukuje aktywność enkodera GPU do 0%.
2. **Bezinwazyjny Przechwyt Obrazu**:
   - Wykorzystanie natywnego haka graficznego OBS (`graphics-hook64.dll`), który przekazuje klatki bezpośrednio w pamięci GPU bez kopiowania przez magistralę PCIe do pamięci RAM CPU (Zero-Copy Texture Sharing).
3. **Izolacja Błędów**:
   - Awarie modułu detekcji gier lub biblioteki klipów nie destabilizują procesu nagrywania libobs.
