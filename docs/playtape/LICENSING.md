# PlayTape — Polityka Licencyjna i Zgodność Prawna (Licensing & Legal Compliance)

## 1. Status Licencyjny OBS Studio (Upstream)

Oryginalny kod źródłowy OBS Studio jest objęty licencją:
**GNU General Public License version 2 (GPL-2.0) lub dowolnej późniejszej (GPL-2.0-or-later)**.

### Zasady nienaruszalności w projekcie PlayTape:
1. **Zachowanie atrybucji**:
   - Wszystkie oryginalne nagłówki praw autorskich, plik licencji `COPYING`, lista autorów `AUTHORS` oraz powiązane pliki licencyjne submodułów i bibliotek zależnych pozostają nienaruszone.
   - W oknie „O programie” (About) oraz w dokumentacji PlayTape znajduje się wyraźna informacja o wykorzystaniu silnika OBS Studio oraz atrybucja dla autorów i kontrybutorów projektu OBS Project.
2. **Zakaz usuwania licencji bazowej**:
   - Nie wolno usuwać ani nadpisywać licencji OBS Studio własnymi notami copyright.

---

## 2. Licencjonowanie Zmian i Własnego Kodu PlayTape

Wszelki nowy kod tworzony bezpośrednio w ramach projektu PlayTape (w tym moduły detekcji gier, menedżer biblioteki klipów, kontroler bufora powtórek oraz komponenty interfejsu Qt 6) podlega następującym wytycznym:

- **Licencja projektu**: **GPL-2.0-or-later** (zgodnie z `COPYING` i licencją OBS Studio).
- Qt 6 jest linkowane dynamicznie (LGPLv3/GPLv3), dlatego użytkownik może podmienić biblioteki DLL. FFmpeg z x264 jest częścią buildu GPL.
- Cały kod PlayTape jest udostępniany na zasadach wolnego oprogramowania. Źródła PlayTape są w publicznym repozytorium https://github.com/9Erza/PlayTape. Źródła gotowych zależności są jeszcze uzupełniane (REL-01); do tego czasu nie publikujemy binariów.
- Dokładne teksty licencji wszystkich DLL z paczki są w katalogu `licenses/`, a podsumowanie
  w `THIRD_PARTY_NOTICES.md`; `scripts/verify-package.ps1` sprawdza ich obecność w stagingu
  i instalacji.

---

## 3. Audyt Licencji Zależności Zewnętrznych

| Komponent / Biblioteka | Licencja | Wpływ na dystrybucję binarną PlayTape |
|---|---|---|
| **libobs & frontend** | GPL-2.0-or-later | Wymóg udostępnienia kodu źródłowego całego programu wynikowego. |
| **Qt 6 (Core, Gui, Widgets)** | LGPL-3.0 / GPL-3.0 | Pełna zgodność z dystrybucją na licencji GPLv3. Wymóg zachowania prawa użytkownika do wymiany bibliotek dynamicznych (DLL). |
| **FFmpeg** | LGPL-2.1-or-later / GPL-2.0-or-later | Zależne od flag kompilacji (z x264/gpl staje się GPL). W pełni kompatybilne. |
| **Chromium Embedded Framework (CEF)** | BSD-3-Clause | Licencja permisywna. Wymóg dołączenia noty copyright w pakiecie dystrybucyjnym. |
| **Microsoft Detours** | MIT | Licencja permisywna. Pełna kompatybilność. |
| **mbedTLS** | Apache-2.0 / GPL-2.0-or-later | Kompatybilne z GPLv3. |
| **SQLite (planowane)** | Public Domain / CC0 | Brak ograniczeń prawnych. |

---

## 4. Ochrona Znaków Towarowych i Tożsamość Marki (Trademark Guidelines)

1. **Brak asocjacji**:
   - Nazwa „PlayTape” stanowi niezależną tożsamość.
   - Projekt w żaden sposób nie sugeruje, że jest oficjalnym produktem, następcą ani partnerem „OBS Project” lub „Open Broadcaster Software”.
2. **Zakaz używania logotypu OBS**:
   - Logotyp i oficjalna symbolika graficzna OBS Studio nie są wykorzystywane jako ikona aplikacji, logo instalatora ani element identyfikacji wizualnej PlayTape.
   - Wszelkie materiały graficzne, ikony i stylistyka interfejsu są tworzone jako unikalne zasoby projektu PlayTape.
3. **Klauzula informacyjna (Disclaimer)**:
   ```
   PlayTape is an independent project and is not affiliated with, endorsed by, 
   or officially connected to the OBS Project or Open Broadcaster Software. 
   OBS and OBS Studio are registered trademarks of their respective owners.
   ```

---

## 5. Model Przyszłych Usług Opcjonalnych (Premium)

- PlayTape jako aplikacja desktopowa jest w 100% wolna od opłat i sztucznych ograniczeń funkcjonalnych.
- Ewentualne przyszłe usługi „Premium” mogą dotyczyć wyłącznie **niezależnych usług sieciowych** (np. opcjonalny hosting wideo w chmurze, infrastruktura serwerowa do współdzielenia klipów, zaawansowane przetwarzanie w chmurze AI).
- Usługi te będą całkowicie odseparowane od aplikacji lokalnej i nie wpłyną na integralność wolnego oprogramowania na stacji roboczej użytkownika.
- **Ograniczenie GPL (audyt 2026-11-27, B-2):** żaden płatny moduł nie może być zamkniętym kodem linkowanym z libobs ani z PlayTape (plugin, DLL). Dopuszczalne są: usługi sieciowe (serwer osobno, klient w PlayTape na GPL), osobne procesy komunikujące się przez IPC/HTTP oraz płatne wsparcie/buildy, które nadal są GPL. Szczegóły: `BACKLOG.md` → M11.
