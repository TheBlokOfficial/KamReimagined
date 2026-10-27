# 2026-10-27: sesja 45, przegląd kodu walki

## Zakres

- W zakresie: przegląd `b418680..main` (~3900 dodanych linii w `src`/`tests`, wycinki C0a–C8a, C12a–C12b):
  recenzenci w czterech obszarach (walka wręcz i śmierć; pociski i ich render; oddział, ruch i cel „dom”; świat,
  zapis, zdarzenia, determinizm), `test-writer` dla brakujących testów-kotwic ADR-0011 w trzech obszarach (wręcz,
  HP/śmierć/oddział, pociski), poprawki jednym implementerem na obszar, pełny `check`, przesunięcie znacznika
  „Ostatni przegląd kodu” w roadmapie.
- Poza zakresem: nowe wycinki walki (C6 i dalej), `standard2`, porządki worktree.

## Log decyzji

- Recenzenci bez nadpisania modelu (opus): logika `sim` z determinizmem i zapisem.
- Testy `test-writer`a w trzech nowych plikach zarejestrowanych z góry przeze mnie, żeby równoległe agenty nie
  edytowały `tests/CMakeLists.txt`; pracują w głównym checkoucie, każdy we własnym katalogu builda, commit tylko
  swojego pliku na `main` (same testy).

## Odłożone

