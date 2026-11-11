# PlayTape — Wizja Produktu (Product Vision)

## 1. Misja Projektu

**PlayTape** to nowoczesna, zoptymalizowana i lekka aplikacja desktopowa dla systemu Windows 11 (x64), stworzona z myślą o graczach oraz twórcach treści, którzy potrzebują niezawodnego narzędzia do automatycznego rejestrowania klipów (Replay Buffer), nagrywania rozgrywki oraz zarządzania lokalną biblioteką wideo.

Aplikacja powstaje na bazie sprawdzonego, wydajnego silnika **OBS Studio (C++ / Qt 6)**, jednak z radykalnie przedefiniowanym doświadczeniem użytkownika (UX):
- **Clips & Replay First**: Nacisk położony na automatyczne nagrywanie w buforze pamięci i natychmiastowe zapisywanie klipów z ostatnich minut/sekund gry.
- **Inteligentne oszczędzanie zasobów**: Bufor powtórek nie działa niepotrzebnie w tle na pulpicie — aktywuje się wyłącznie po wykryciu uruchomionej gry (z opcją wymuszenia ręcznego).
- **Zintegrowana biblioteka multimediów**: Wbudowany menedżer klipów, szybki podgląd, proste przycinanie i eksport bez konieczności otwierania zewnętrznych programów montażowych.
- **Streaming jako opcja**: Zaawansowane funkcje transmisyjne OBS pozostają w pełni sprawne pod maską, lecz nie dominują interfejsu użytkownika.

---

## 2. Grupa Docelowa i Problem do Rozwiązania

### Kto skorzysta z PlayTape?
1. **Gracze PC**, którzy chcą zapisywać efektowne akcje, błędy i zwycięstwa jednym skrótem klawiszowym, nie obciążając komputera ociężałymi pakietami producentów kart graficznych (np. oprogramowanie z wymogiem logowania, telemetrią czy nadmiernym zużyciem pamięci).
2. **Twórcy materiałów wideo (YouTube, TikTok, Shorts)** szukający natychmiastowego dostępu do posortowanych klipów z konkretnych gier bez przeszukiwania wielogodzinnych surówek.
3. **Użytkownicy ceniący prywatność i kontrolę**, poszukujący darmowego, otwartoźródłowego rozwiązania bez wymuszonego logowania i bez zbędnych usług w chmurze.

### Główne bolączki obecnych rozwiązań:
- **Zwykły OBS Studio**: Skierowany do realizatorów transmisji i streamerów. Skomplikowany interfejs scen, źródeł, mikserów i doków odstrasza graczy, którzy chcą po prostu nagrywać powtórki.
- **Oprogramowanie producentów GPU (ShadowPlay / Radeon Software)**: Często powiązane z wymogiem konta, telemetrią, podatne na awarie po aktualizacjach sterowników, o ograniczonej elastyczności konfiguracji kodeków i ścieżek audio.
- **Aplikacje trzecie oparte na Electron / Web**: Ogromne zużycie pamięci RAM, narzut na procesor w tle, negatywny wpływ na FPS w grach kompetytywnych.

---

## 3. Kluczowe Filary Architektury Produktu

| Filar | Założenie PlayTape |
|---|---|
| **Wydajność (Zero FPS Drop)** | Wykorzystanie natywnego pipeline'u C++ libobs z akceleracją sprzętową D3D11/D3D12/Vulkan i enkoderami GPU (AMF, NVENC, QSV). |
| **Natywne UI (Qt 6)** | Żadnych wrapperów webowych (Electron, WebView2) w głównym interfejsie — natywna responsywność, niski ślad pamięciowy. |
| **Smart Game Hooking** | Automatyczne wykrywanie procesu gry i zarządzanie cyklem życia bufora powtórek. |
| **Lokalna prywatność** | Wszystkie nagrania, konfiguracje i metadane przechowywane lokalnie na dysku użytkownika. |
| **Dwujęzyczność (PL / EN)** | Pełne wsparcie dla języka polskiego i angielskiego od pierwszej wersji. |

---

## 4. Model Dystrybucji i Etyka Otwartości

- **Free & Open Source**: PlayTape jest i pozostanie darmowym oprogramowaniem o otwartym kodzie źródłowym, dostępnym dla każdego bez opłat licencyjnych.
- **Brak paywalli na funkcje lokalne**: Podstawowe możliwości — nagrywanie, bufor powtórek, zarządzanie klipami, profile kodowania — nigdy nie będą sztucznie ograniczane.
- **Przyszłe usługi opcjonalne (Premium)**: Ewentualne funkcje płatne w przyszłości będą wyłącznie niezależnymi usługami zewnętrznymi (np. opcjonalna synchronizacja w chmurze, hosting klipów, generowanie automatycznych skrótów przez AI), w żaden sposób nieingerującymi w autonomię lokalnej aplikacji.
- **Niezależność marki**: PlayTape posiada własną tożsamość wizualną. Projekt nie używa logotypów OBS Studio, nie podszywa się pod oficjalny projekt OBS i wyraźnie komunikuje rolę silnika upstream w dokumentacji oraz oknie „O programie”.
