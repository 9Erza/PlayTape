# PlayTape — Propozycja trybu awaryjnego (REL-07 / U-5)

> Status: propozycja. Nie zaimplementowano. Decyzja należy do właściciela.

## Problem

Dwie awarie z rzędu (crash OBS/PlayTape, sterownik GPU, anty-cheat) mogą
przytrafić się przy każdym starcie, jeśli problem jest w konfiguracji (np. zły
enkoder, uszkodzona scena, niekompatybilny filtr). OBS ma safe mode, ale PlayTape
ma własne profile i sceny — użytkownik może nie wiedzieć, co wyłączyć.

## Propozycja

1. `CrashRecoveryManager` zapisuje licznik kolejnych nieczystych zamknięć
   (już ma `session_sentinel.json`). Licznik rośnie przy starcie po crashu,
   zeruje się po `shutdown_cleanly()`.
2. Po **2 kolejnych** nieczystych startach PlayTape pokazuje jedno okno:
   „Ostatnie uruchomienia zakończyły się awarią. Uruchomić w trybie bezpiecznym?”
   - **Tryb bezpieczny:** brak auto-replay, brak Smart Clips, brak autostartu,
     podgląd wyłączony, enkoder H.264 (sprzętowy → x264), profil `default`.
   - **Nie teraz:** normalny start, licznik dalej rośnie.
   - **Wyłącz pytanie:** zapis `safe_mode_prompt_disabled=true`.
3. Tryb bezpieczny jest jednorazowy (nie zapisuje się w configu jako stały).
   Po czystym zamknięciu licznik wraca do zera.
4. Diagnostyka pokazuje licznik i ostatnie 3 znaczniki czasu awarii.

## Czego nie robić

- Nie usuwać scen, profili ani nagrań „w naprawie”.
- Nie uruchamiać automatycznie trybu bezpiecznego bez pytania (użytkownik może
  właśnie testować niestabilną grę).
- Nie wysyłać raportu nigdzie automatycznie.

## Testy

- jednostkowe: licznik rośnie/zeruje się, decyzja po 2 awariach, jednorazowość;
- właściciel: symulacja dwóch crashy (`--simulate-crash` + zabicie procesu),
  start z pytaniem, tryb bezpieczny, powrót do normalnego po czystym zamknięciu.
