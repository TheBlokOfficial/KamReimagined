# 2026-10-24: sesja 31, tryb ruchu alternatywnego

## Zakres

- W zakresie: tryb ruchu alternatywnego (odstępstwo #25): mapa kodu, notatka projektowa, design review, ADR;
  przełącznik `standard` / `alternatywny` (ustawienie meczu z argumentu uruchomienia, zapis, replay, hash);
  implementacja kandydatów z [movement-recon](../design/movement-recon/README.md) (F6, W2, W1b, R4, P2,
  `orderDoneEvery` 3) za przełącznikiem; testy.
- Poza zakresem: opcja hosta lub świata w UI, walka część 2, zmiany trybu standardowego.

## Log decyzji

- deviation: build na Linuksie (`build/linux`, GCC 13, `KR_WARNINGS_AS_ERRORS=OFF`, GLFW bez X11/Wayland, zależności
  z klonów git w scratchpadzie) zamiast `check` z kontraktu — sesja w chmurze; pełny `check` u użytkownika.
- deviation: commit na gałąź sesji `claude/ecstatic-ramanujan-bxk364` zamiast na `main` i gałęzi funkcji — chmura
  pozwala pushować tylko na gałąź sesji; gałąź sesji 30 (`claude/cool-newton-gs4i9a`) scalona do niej.
- Rozmiar wycinków (użytkownik, sesja 31): każdy wycinek agenta do ~120k tokenów kontekstu; większe dzielić.
- ADR-0012 Accepted po design review; przyjęte wszystkie poprawki przeglądu (E1 niezmiennik jako trajektoria, bez
  wczytywania v2; E3 akcesor i flagi elementów; E5 rezerwacje w korektach; E7 ochrona tylko przed własną grupą; E8
  tick wymarszu odporny na korekty, tylko grupa stojąca; E9 offsety w stanie; E10 definicje, start 10) — wszystkie
  rankowalne obiektywnie (poprawność, determinizm), bez zmiany zakresu.
- deviation: Pipeline „wycinek z nowym ADR-em to dwie sesje” — ADR i implementacja w jednej rozmowie; kontekst
  orkiestratora mały, użytkownik chce testu w grze; implementacja po commicie ADR-u.

## Odłożone
- Linux: `tests/core/state_hasher_test.cpp:25` i `archive_test.cpp:50` — `static_assert` z `long` nie przechodzi pod GCC/Linux (`int64_t` = `long`); MinGW OK. Build z `-k 0`.
- I1 zużył ~150k tokenów (ponad limit 120k); kolejne briefy z zakresami linii zamiast całych plików.
- Review I1 (do wycinka testów): test pkt 11 z obcym, który nigdy nie schodzi z kafla rezerwacji (rozkaz kończy się po
  `leaderExtraCorrections`); testy odrzucenia rezerwacji przy wczytaniu (slot nierosnący/zdublowany, ≥ liczba
  członków, kafel poza mapą). Do obejrzenia na poligonie: członek `!exact` stojący na kaflu rezerwacji dowódcy zużywa
  wspólny budżet (`suits`, group_order.cpp:333).
