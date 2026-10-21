# 2026-10-21: rozmowa o AI przeciwnika i generatorze map

## Zakres

Sesja rozmowy bez implementacji: jak zbudować AI przeciwnika (z siecią neuronową i bez), walka i mgła wojny w AI,
edytor warstwowy i losowy generator map. Użytkownik pokazał zrzuty ręcznych map społeczności Remake'a, konfigurator
i przykład losowej mapy Remake'a. Na koniec zapis ustaleń w dokumentach.

## Zrobione

- Nowe notatki projektowe: [ai-notes.md](../design/ai-notes.md) i [map-generator-notes.md](../design/map-generator-notes.md).
- [mechanics-notes.md](../design/mechanics-notes.md): węgiel, kamień, kafle przejść tylko z edytora, problemy
  Remake'a z terenem, mapami i AI.
- [deviations.md](../design/deviations.md): #15 „teren po wydobyciu kamienia”.
- [roadmap.md](../roadmap.md), „Kierunki produktu”: odsyłacze do notatek i #15.

## Ustalenia z rozmowy

- AI: uczciwa percepcja przez mgłę z pamięcią i zwiadem; mapa zagrożenia i manewry konnicy i pik; sieć neuronowa
  tylko w walce taktycznej jako drugi etap; AI liczone u hosta jako najprostsza droga do determinizmu.
- Mapy: dobre ręczne mapy składają się ze stref, barier i przejść; losowe mapy Remake'a to szum, bo parametry
  generatora opisują ilości, a nie relacje. Losowy generator i edytor to ta sama maszyna warstw intencji.
- Analiza terenu (regiony, przesmyki) jako jeden moduł dla edytora, raportu sprawiedliwości, AI i strojenia
  generatora metrykami z dobrych map.

## Decyzje użytkownika

- Teren po wydobyciu kamienia trzeba naprawić (Remake zostawia podwyższenie nie do zabudowy): kierunek #15.

## Otwarte

- Research przed AI: premie walki (typy jednostek, atak od tyłu lub z boku), zasięg widzenia.
- Research przed generatorem: kafle i obiekty przejść (orientacje, przechodniość), płycizny, węgiel, wydobycie
  kamienia (wysokość, kafel po wydobyciu, zachowanie KaM 2000), wyczerpanie gór złota i żelaza.
- Zrzuty ekranu map nie są w repo (grafika gry); opisy są w notatkach. Przy strojeniu generatora potrzebne będą
  pliki `.map` tych map.

## Następne sesje

Bez zmian: [roadmap.md](../roadmap.md), „Następna sesja (16)”. Tematy z tej rozmowy czekają na walkę, ADR mgły
wojny i własny format mapy.

## Stan

- Zmiany tylko w dokumentach; build nie był uruchamiany.
- Commit na gałęzi sesji `claude/confident-cerf-um2rmk` (wymóg środowiska), nie prosto na `main`, jak chce kontrakt;
  do przeniesienia na `main` przez fast-forward.
