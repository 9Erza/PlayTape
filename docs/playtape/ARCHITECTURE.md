# PlayTape — Architektura Systemu (System Architecture)

## 1. Przegląd Architektury Warstwowej

PlayTape wykorzystuje wielowarstwową architekturę, w której kluczową zasadą jest **separacja odpowiedzialności** oraz **minimalizacja modyfikacji rdzennego silnika libobs**.

```
+--------------------------------------------------------------------------+
|                       PlayTape Presentation Layer                        |
|  +--------------------+  +----------------------+  +------------------+  |
|  |  Foundation Dock   |  | Clip Library & Trim  |  |  Settings & Tray |  |
|  | (Qt 6 Dark/Teal)   |  | (Qt 6 Media Player)  |  | (Status/Hotkeys) |  |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                       PlayTape Core Module (playtape-core)               |
|  +---------------------+  +--------------------+  +-------------------+  |
|  | ServiceManager      |  | Config (JSON safe) |  | ObsFrontendGateway|  |
|  | (Lifecycle/Uptime)  |  | (Persistence)      |  | (Event Dispatcher)|  |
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

### B. Moduł rdzenny PlayTape (`plugins/playtape-core`)
Zaimplementowany w etapie M1-A jako natywna wtyczka OBS o modularnej strukturze wewnętrznej:

```
plugins/playtape-core/
|-- CMakeLists.txt              # Rejestracja modułu, definicja testów jednostkowych
|-- plugin_main.cpp             # OBS_DECLARE_MODULE, obs_module_load/unload, lifecycle hooki
|-- core/
|   |-- logger.hpp/.cpp         # Sformatowane logowanie diagnostyczne [playtape-core]
|   |-- config.hpp/.cpp         # Trwała konfiguracja JSON (bezpieczny zapis, katalogi)
|   |-- service_manager.hpp/.cpp# Zarządzanie usługami i czasem działania modułu
|-- frontend/
|   |-- obs_frontend_gateway.hpp/.cpp # Asynchroniczne mostkowanie zdarzeń OBS Frontend API
|   |-- foundation_dock.hpp/.cpp      # Natywny panel Qt 6 (DPI-aware, motyw grafit/turkus)
|-- platform/windows/
|   |-- platform_win.hpp/.cpp   # Pobieranie szczegółów Windows 11 / x64
|-- data/locale/
|   |-- en-US.ini               # Lokalizacja angielska
|   |-- pl-PL.ini               # Lokalizacja polska
|-- tests/
|   |-- test_core_foundation.cpp# Testy jednostkowe bez środowiska graficznego
```

### C. Warstwa Prezentacji (Natywny Frontend Qt 6)
- **Panel diagnostyczny `PlayTape — Foundation`**:
  - Rejestrowany przez `obs_frontend_add_dock_by_id` z identyfikatorem `playtape_foundation`.
  - Dostępny w menu **Docks** oraz jako skrót w menu **Tools**.
  - Odczytuje w czasie rzeczywistym stan silnika: wersję OBS Studio, aktywność nagrywania (z uwzględnieniem pauzy), status bufora powtórek, transmisji na żywo oraz wirtualnej kamery.
  - Motyw wizualny: paleta grafitowa (`#16171a`, `#1e2025`, `#2b2f38`) z akcentem turkusowym (`#00d2c4`) i kolorystycznymi indykatorami statusu (zielony, czerwony, bursztynowy, fioletowy).

---

## 3. Strategia Alokacji Zasobów i Efektywności

1. **Zarządzanie Czasem Procesora (Zero-Polling IDLE)**:
   - Panel aktualizuje dane o statusach **zdarzeniowo** w momencie nadejścia sygnału z `obs_frontend_event_cb`.
   - Lekki zegar aktualizacji czasu (`QTimer`, interwał 1s) uruchamia się **wyłącznie**, gdy panel jest widoczny (`showEvent`).
   - W momencie ukrycia panelu lub jego zamknięcia (`hideEvent`, `QEvent::User + QEvent::Close`) timer jest natychmiast zatrzymywany, redukując narzut modułu do 0.0% CPU.
2. **Bezinwazyjny Przechwyt Obrazu**:
   - Wykorzystanie natywnego haka graficznego OBS (`graphics-hook64.dll`), który przekazuje klatki bezpośrednio w pamięci GPU bez kopiowania przez magistralę PCIe do pamięci RAM CPU (Zero-Copy Texture Sharing).
3. **Izolacja Błędów**:
   - Awarie modułu lub błędy deserializacji JSON nie wpływają na stabilność procesu nagrywania `libobs`.
