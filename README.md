# KaM Reimagined

Prywatny remake gry **Knights and Merchants** (Joymania, 2000) na nowej, modułowej architekturze w **C++20 + OpenGL 4.6**.
Cel to ta sama gra w odczuciu. Mechaniki i technologia mogą się różnić od oryginału, a każda różnica widoczna dla gracza
jest spisana w [rejestrze odstępstw](docs/design/deviations.md).

Referencją zachowania gry i formatów zasobów jest [KaM Remake](https://github.com/reyandme/kam_remake). Jego kod
nie jest przenoszony.

**Status i plan:** [docs/roadmap.md](docs/roadmap.md).

## Wymagania
- Windows 10/11 i JetBrains CLion (zawiera MinGW-w64, CMake i Ninja)
- Zasoby gry wyeksportowane z KaM Remake ([ADR-0003](docs/decisions/0003-asset-pipeline.md))

Biblioteki pobierają się i budują przy pierwszej konfiguracji. Gotowa gra to plik exe z danymi, bez osobnych instalacji.

## Budowanie
W CLion: otwórz katalog projektu i wybierz preset `debug`. Z terminala, z narzędziami CLion w `PATH`
(ścieżki: [kontrakt projektu](.claude/contract.md#checks)):
```
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

## Sterowanie
Prototyp terenu: kamera i edytor wysokości oraz rodzaju terenu.

| Klawisz / przycisk | Działanie |
|---|---|
| Strzałki, WASD | Przesuwanie kamery |
| Środkowy przycisk myszy + ruch | Przeciąganie mapy |
| Kółko myszy | Zoom o 1 poziom wokół kursora |
| 1, 2, 3, 4 | Zoom 1×, 2×, 3×, 4× (piksele ekranu na teksel) |
| Esc | Wyjście |

Edytor terenu działa tylko z opcją `--terrain-editor`; wtedy dochodzą klawisze i przyciski:

| Klawisz / przycisk | Działanie |
|---|---|
| H | Tryb wysokości |
| K | Tryb rodzaju terenu |
| Q, E | Poprzedni / następny rodzaj: Grass, Dirt, Sand, Stone, Snow, Water, Coal |
| LPM | Tryb wysokości: podnosi wierzchołek pod kursorem; tryb rodzaju: maluje wybrany rodzaj |
| PPM | Tryb wysokości: obniża wierzchołek |

Przytrzymanie przycisku powtarza edycję co tick (o 7 jednostek wysokości). Zakres wysokości wierzchołka to 0–255;
255 to uniesienie o 4,5 kafla. Pasek tytułu pokazuje tryb, rodzaj
oraz kafel, wierzchołek i wysokość pod kursorem.

Opcje wiersza poleceń `kam_reimagined.exe`:
- `--kam-dir <ścieżka>`: katalog KaM Remake (domyślnie zmienna `KR_KAM_REMAKE_DIR`)
- `--map-seed <liczba>`: ziarno generatora mapy
- `--map-size <N | WxH>`: rozmiar generowanej mapy w kaflach, każdy bok 32–1024 (od najmniejszej mapy edytora KaM Remake'a do największej mapy symulacji):
  `N` daje mapę kwadratową, `160x96` szerokość x wysokość; domyślnie `128x128`; wyklucza `--map`
- `--map <plik.map | katalog>`: start na mapie oryginału lub KaM Remake'a (np. `Campaigns\The Shattered Kingdom\TSK01\TSK01.map`)
  zamiast wygenerowanej; wyklucza `--map-seed` i `--map-size`. Dla katalogu mapy (np. `Maps\TSK01`) gra bierze
  `<nazwa katalogu>.map`, a gdy go nie ma, jedyny plik `.map` w katalogu; przy kilku plikach `.map` podaje się plik
- `--scenario <plik.json>`: start na scenariuszu testowym (mały świat opisany tekstem, z rozkazami w tickach, patrz
  `docs/design/scenario-tests.md`) zamiast mapy; ziarno i ręka gracza ze scenariusza, `--seed` i `--hand` je nadpisują;
  wyklucza `--map`, `--map-seed`, `--map-size` i `--terrain-editor`
- `--seed <liczba>`: ziarno meczu (losowość symulacji); bez opcji losowane przy starcie i wypisywane na stdout
- `--frames <liczba>`: zamyka grę po podanej liczbie klatek (testy)
- `--smooth-units`: rysuje jednostki z interpolacją pozycji między tickami (domyślnie wyłączone)
- `--lang <kod>`: język tekstów interfejsu, kod z `data/locales.txt` KaM Remake'a (domyślnie `pol`); nieznany kod
  daje ostrzeżenie i język `eng`
- `--hand N`: ręka, którą steruje gracz; tylko ręka sterowana przez człowieka, inaczej pierwsza taka (z ostrzeżeniem)
- `--terrain-editor`: włącza edytor terenu (klawisze H, K, Q, E oraz LPM i PPM, patrz Sterowanie)

## Struktura
| Ścieżka | Zawartość |
|---|---|
| `src/<module>/` | Moduły silnika i gry (`include/kr/<module>/` publiczne API, `src/` implementacja) |
| `tests/` | Testy jednostkowe i testy determinizmu |
| `tools/` | Narzędzia pomocnicze |
| `cmake/` | Funkcje CMake (`kr_add_module`) i zależności |
| `docs/architecture/` | Architektura i granice modułów |
| `docs/decisions/` | Rejestr decyzji (ADR) |
| `docs/design/` | Notatki projektowe, rejestr odstępstw, przeglądy projektów |
| `docs/research/` | Wiedza o oryginalnej grze, KaM Remake i bibliotekach |
| `CLAUDE.md`, `.claude/contract.md` | Zasady projektu; proces pracy agentów: przebieg, sprawdzenia, dokumenty, decyzje |

## Dokumentacja
- [Roadmapa](docs/roadmap.md)
- [Architektura](docs/architecture/overview.md)
- [Zasady projektu](CLAUDE.md) i [kontrakt pracy agentów](.claude/contract.md)
- [Decyzje](docs/decisions/)
- [Odstępstwa od oryginału](docs/design/deviations.md)
- [Rozpoznanie KaM Remake](docs/research/kam-remake/)
