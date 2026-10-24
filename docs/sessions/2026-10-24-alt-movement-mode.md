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

## Odłożone
- Linux: `tests/core/state_hasher_test.cpp:25` i `archive_test.cpp:50` — `static_assert` z `long` nie przechodzi pod GCC/Linux (`int64_t` = `long`); MinGW OK. Build z `-k 0`.
