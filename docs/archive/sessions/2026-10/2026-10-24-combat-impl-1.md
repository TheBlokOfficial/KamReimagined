# 2026-10-24: sesja 29 — implementacja walki, część 1

## Zakres

Według [raportu sesji 28](2026-10-24-combat-plan.md), „Następne sesje” pkt 1 i [roadmapy](../../../roadmap.md), sekcja
„Następna sesja (29)”: research R1–R4 i wycinki C0a–C2b według [ADR-0011](../../../decisions/0011-combat.md).

- W zakresie: R1–R4, C0a, C0b, C1a, C1b, C2a, C2b (tyle, ile pozwoli budżet; ścieżka krytyczna najpierw).
- Poza zakresem: C3a i dalej; ruina zniszczonego domu (zostaje przy ADR-ze domów).
- Budżet: ~35% limitu użytkownika na start; wycinki małe według kontraktu (Pipeline → Rozmiar briefów).

## Log decyzji

- Ruina zniszczonego domu zostaje przy ADR-ze domów (użytkownik oddał decyzję) — ruina to zmiana terenu
  (`AddHouseRemainder`) sprzężona z ogniem i budową na pogorzelisku, czyli materia ADR-u domów; C8b jest już blisko
  limitu ~300 linii. ADR-0011, Konsekwencje bez zmian.

- R2, R3 zgodne z domyślnymi decyzjami ADR-0011; wyjątek R2 Q3: umierający jest kandydatem hit-testu pocisku
  (zasłania żywego w oknie 4×4). Zużycie RNG nie jest obserwowalne (własny RNG); czy #23 obejmuje umierających —
  rozstrzygnąć przed C5b.
- #23 obejmuje umierających (`DieTask`/`VanishTask` = zwłoki od pierwszego ticku śmierci) — wiersz ADR-u
  „nieistotne dla hit-testu przy #23” jest więc trafny; ADR bez zmian.
- R1 zgodny z ADR-0011 pkt 3 (`!SET_ALLIANCE` jednostronnie, `v == 1` sojusznik, natura zawsze sojusznikiem).
- R4: Remake nie ma paska HP jednostki ani podpowiedzi „Owner” przy kursorze; „Owner: %s” (tekst 1113) to podpowiedź
  flagi w panelu zaznaczonego obiektu; pasek w panelu jednostki to Condition. Zakres C11b do poprawienia w roadmapie.
- C0b równolegle z C0a (rozłączne pliki, C0b nie czyta danych walki), oba w worktree.
- Q5 (C0a, prawdziwe dane): `Count(Work)` stały we wszystkich kierunkach (wręcz i konni 12, łuk 18, kusza 28, procarz
  30); `Count(Die)` zależy od kierunku. Domyślne „bez zerowania fazy przy obrocie” zostaje; #24 nieaktywne (procarz
  30 ≥ 15).
- C0a ma ~660 linii produkcyjnych przy limicie ~300 (walidacja parsera) — przyjęte, review oceni uproszczenia.
- deviation: test-writer dla C0a pominięty — implementer napisał testy parsera, walidacji i prawdziwych danych
  (7 przypadków); osobny wycinek testów parsera powieliłby je.
- deviation: test-writer dla C0b pominięty — ~160 linii, testy implementera pokrywają całą specyfikację (relacja
  domyślna, asymetria, natura, import, zapis-odczyt-hash, przekątna); review sprawdza braki. Budżet sesji ~35%.
- C0a scalony (`b66480b`, 679/679), C0b scalony (`8887e0b`, 685/685 po scaleniu z `main`, check uruchomił
  orkiestrator).
- C1a i C2a równolegle: `isDeadOrDying` należy do C1a (unit.hpp); C2a ma tymczasowy helper na `VanishTask`,
  podmieniany przy drugim scaleniu.

- deviation: koniec bez skilla `end` — budżet użytkownika wyczerpany (3%); C1a i C2a przerwane w toku.

## Zrobione

- Research R1–R4 (`91ec6a1`): combat-alliances, combat-tiebreaks, combat-archer-house-route, combat-ui-hp-owner.
- C0a dane walki na `main` (`b66480b`); C0b sojusze, `RngDomain` 4–6, szkielet `combat_policy` na `main` (`8887e0b`).
- C1a (`feat/combat-hp`) i C2a (`feat/combat-detect`) przerwane: gałęzie w worktree mogą zawierać niedokończoną
  pracę bez commita — do sprawdzenia albo odrzucenia; najprościej zlecić od nowa.

## Wnioski

- Limit linii nie trzyma kosztu: C0b (~160 linii) kosztował ~138k tokenów, C0a ~158k. W `sim` dominuje czytanie,
  więc brief musi podawać wąskie zakresy linii (`world.cpp`, `unit.hpp`), nie całe pliki; cel ≤ ~80k na wycinek.

## Następne sesje

1. Walka, część 2: C1a i C2a od nowa (briefy jak w tej sesji, węższe zakresy czytania), potem C1b, C2b, review
   i test-writer.
2. Poprawka C11b w roadmapie według R4 (niżej).

## Odłożone

- Roadmapa C11b: bez paska HP jednostki (nie ma go w oryginale); pasek HP domu w panelu domu (`cur/max`, 55×15),
  podpowiedź flagi „Owner: %s” w panelu, nazwa ręki według R4.
- R3 doprecyzowania do C9: `d` = minimum po komórkach domu, pierwszy węzeł A* w zasięgu `<= 10,99`, +200 kosztu za
  kafle innych atakujących, strzelec za blisko (`< 4`) tylko `Stay(20)` (r16397; #19 to zmienia).
