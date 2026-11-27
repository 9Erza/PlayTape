# PlayTape — Roadmapa

> Propozycja z 2026-11-27, do akceptacji przez właściciela. Agent bierze
> pierwsze niezrobione zadanie z najwyższego etapu, chyba że właściciel
> powie inaczej. Po skończeniu: odhacz tutaj i zaktualizuj `STATUS.md`.

## M6 — Powrót do projektu i stabilizacja (teraz)

- [x] Fork na GitHubie, dokumenty dla agentów (`AGENTS.md`, `STATUS.md`, ta roadmapa).
- [ ] Świeży build z czystego klonu według `AGENTS.md` (sprawdza, czy instrukcje działają).
- [ ] Ponowny test ręczny 0.18.2 w CS2: auto-replay po starcie gry, zapis klipu
      hotkeyem, 4:3 stretched, biblioteka, przycinanie/eksport, tray. Wyniki do `STATUS.md`.
- [ ] Pomiar wpływu na FPS/frametime w CS2 (PresentMon, metodologia z M5-B) — dziś `NOT TESTED`.
- [ ] Naprawa błędów znalezionych w testach (osobne PR-y z testami).

## M7 — Jakość i utrzymanie

- [ ] Prosty CI: build samego `playtape-core` + `test-playtape-core` na `windows-latest`
      (tylko jeśli koszt minut jest akceptowalny; inaczej skrypt lokalny `scripts/ci-local.ps1`).
- [ ] Synchronizacja z nowszym OBS (33.x → aktualne stabilne) według `UPSTREAM_STRATEGY.md`.
- [ ] Test na 2–3 innych grach (np. Valorant/anti-cheat, gra w trybie okienkowym, gra Vulkan).

## M8 — Wydanie publiczne (decyzje właściciela)

- [ ] Decyzja: repo publiczne (wymóg GPL przy dystrybucji binarek) czy dalej prywatne.
- [ ] Podpisywanie instalatora (code signing) i strona pobierania / GitHub Releases.
- [ ] Bezpieczny kanał aktualizacji (`update_manager`) wskazujący na GitHub Releases.
- [ ] README z zrzutami ekranu, krótki przewodnik użytkownika PL/EN.

## Później / pomysły

- Usługi opcjonalne (chmura, hosting klipów, AI-skróty) wyłącznie jako niezależne
  dodatki, zgodnie z `PRODUCT_VISION.md` §4.
