# ADR-0002: Fundamenty symulacji

- **Status:** Accepted (2026-10-18, rewizja 2)
- **Data:** 2026-10-18
- **Poziom decyzji:** D2
- **Przegląd:** [docs/archive/reviews/simulation-core.md](../archive/reviews/simulation-core.md)
- **Zmiany rewizji 2:** kolejność faz, komendy, arytmetyka ruchu, RNG (Philox4x32-10), `EntityId<T>`, snapshot, hash, otwarte pytania.
- **Poprawka (2026-11-20):** pkt 2 i 3 zgodne z [sim.md](../architecture/sim.md): fazy i sloty ticku, kanoniczny porządek komend (kod jeszcze go nie stosuje).

## Kontekst
Gra ma zachowywać się jak oryginał w odczuciu (czasy, liczby, zasady, UI), a nie bit-w-bit. Symulacja ma obsługiwać
lockstep multiplayer i replaye oraz dać się testować headless.
Rozpoznanie: [simulation.md](../research/kam-remake/simulation.md), [architecture.md](../research/kam-remake/architecture.md).

KaM Remake rozwiązał to inaczej: floaty (zabezpieczone słowem sterującym FPU), globalny RNG, surowe wskaźniki
z ref-countingiem, render czytający żywe obiekty, kontrola desynców tylko przez stan RNG, zapisy bez wersjonowania.

## Decyzja

1. **Tick:** stały, 10 Hz (100 ms). Prędkość gry zmienia tylko tempo ticków w czasie rzeczywistym (nadrabianie do
   100 ticków na aktualizację). Wszystkie czasy w grze liczymy w tickach. Ticki numerowane od 1.

2. **Kolejność ticku:** fazy system-major (każda faza obsługuje wszystkie encje danego typu, po slotach).
   Kolejność zapisana jawnie w `sim::World::tick`. Tabela faz, sloty przyszłych systemów i kolejność wewnątrz faz są
   w [sim.md](../architecture/sim.md) „Tick order” i tylko tam się je zmienia. W skrócie: regeneracja HP → wzrost
   terenu ([ADR-0004](0004-terrain.md)) → grupy → jednostki (ludzie, potem zwierzęta) → budynki → szkoły → pociski →
   (widoczność) → komendy (pkt 3) → sweep usunięć (pkt 6) → aktualizacja przejezdności → przydział budowniczych →
   logistyka ([ADR-0015](0015-economy-g1.md) pkt 10) → (cele) → (wyzwalacze) → snapshot (pkt 8).
   - Skrypty nie mają fazy na początku ticku: wyzwalacze działają na końcu i czytają zdarzenia bieżącego ticku. AI
     nie ma fazy w ticku: czyta stan między tickami i wysyła komendy.

   - Remisy w ticku (dwa cele w tym samym ticku, rezerwacja tego samego kafla, dwóch tragarzy po ten sam towar)
     rozstrzyga jawna reguła zależna od stanu, a nie kolejność rąk. Szczegóły: [przegląd §4, K1](../archive/reviews/simulation-core.md).

3. **Komendy:** jedyna droga zmiany stanu z zewnątrz to `sim::Command` z numerem ticku.
   - Komendy ticku N wykonują się w fazie komend ticku N, po jednostkach i pociskach, a ich efekt jest widoczny
     w stanie po ticku N (SP: opóźnienie 0); jednostki działają na nim od ticku N+1.
   - Źródła: gracz, sieć, replay i AI. AI nie mutuje stanu bezpośrednio, tylko emituje komendy do kolejki bieżącego
     ticku, więc widoczny moment działania się nie zmienia.
   - Kanoniczny porządek wykonania: `(handIndex, seq)`, gdzie `seq` to kolejność wydania w obrębie ręki, a komendy
     bez ręki (`kNoHand`) idą na końcu, niezależnie od kolejności przyjścia pakietów. Kod stosuje dziś kolejność
     `enqueue`; stabilne sortowanie po ręce w `tick()` to osobny slice zmieniający zachowanie
     ([sim.md](../architecture/sim.md) „Where the code is today”).
   - Ładunek: `std::variant` struktur POD, wersjonowany kodek binarny, cel jako `EntityId<T>` walidowany w O(1).
   - Komendy nie zużywają RNG.

4. **Arytmetyka:** w stanie symulacji nie ma `float` ani `double`.

   | Zasada | Opis |
   |---|---|
   | Fixed-point | `Fixed` z `core` (Q16.16) dla wyrażeń z Remake'a, weryfikowanych testami |
   | Ruch na licznikach | pozycja w kroku to całkowity `step ∈ [0, stepTotal]`, `stepTotal` per typ i kierunek kroku ([ADR-0009](0009-movement.md) pkt 1); `Fixed` tylko do wyprowadzeń (render, hit-testy) |
   | Odległości | kwadraty w int64 (helper `distSq`); Q16.16 zawija się przy mapach do 1024×1024 |

5. **RNG:** counter-based, bez stanu globalnego. Szczegóły API i wektory KAT: [przegląd §3](../archive/reviews/simulation-core.md).
   - **Algorytm:** Philox4x32-10 (`constexpr` w `core`). Zastępuje Park-Millera.
   - **Klucz:** `RngKey{seed, domain, salt, subject, nonce}`. `nonce` domyślnie numer ticku.
   - **Stan:** w symulacji i w zapisie RNG zajmuje tylko `seed` (64 bit, wybierany przez hosta, zapisany w nagłówku
     zapisu i replaya). Numer ticku jest zapisywany osobno.
   - **Strumień:** `RandomStream` to lekka wartość na stosie, tworzona raz na początku aktualizacji encji lub kafla
     i przekazywana w dół. Nigdy nie trzymana w stanie.
   - **Reguły:**
     - jeden strumień na `(domain, salt, subject)` na tick; `sim::World::rng(RngDomain, subject, salt = 0)`
     - każde wywołanie zużywa jedno u32, bez odrzucania próbek
     - domeny sekwencyjne (skrypty, planer AI ręki) używają `subject = 0` lub `subject = handIndex`
     - zakaz `std::uniform_*_distribution` (definicja zależna od implementacji); rozkłady tylko przez API `RandomStream`
     - wartości `RngDomain` są append-only (replaye, zapisy)
     - losowość prezentacji (warianty dźwięków) ma osobny, niedeterministyczny RNG poza symulacją. Symulacja emituje
       zdarzenie (np. `UnitHit{id, kind}`), a nie losuje dla prezentacji
   - **Domeny:** `MapInit` (`nonce` = stałe 0, stałe ziarno mapy), `MapGen` (zastępuje xorshift RMG), `Combat`,
     `Projectile`, `Animal`, `Terrain`, `Unit`, `Ai`, `Script`.
   - **Usunięte:** `Rng::getSeed/setSeed` jako mechanizm kontroli, losowanie w protokole (random check, `Rand` w replayu).
     Kontrolę spójności przejmuje hash (pkt 9).
   - **Diagnostyka (debug):** strażnik zgłasza duplikaty kluczy strumieni w tym samym ticku; `KR_RNG_TRACE` loguje
     `(tick, domain, salt, subject, drawCount)`.

   API w skrócie (`RandomStream`):

   | Metoda | Rozkład | Odpowiednik w Remake'u |
   |---|---|---|
   | `below(max)` | jednostajny [0, max) | `KaMRandom(max)` |
   | `between(lo, hi)` | jednostajny [lo, hi] | |
   | `signedRange(r)` | jednostajny [−r, r] | `KaMRandomI2` |
   | `chance(num, den)` | P = num / den | |
   | `unit()` | [0, 1) | |
   | `belowFixed(max)` | [0, max) w rozdzielczości raw | `KaMRandomS1` (kwantyzacja 1/10000 pominięta) |
   | `signedFixed(r)` | [−r, r] w rozdzielczości raw | `KaMRandomS2` (przekroczenie górnej granicy pominięte) |

6. **Encje:**
   - Jedyny identyfikator: `EntityId<T>` = indeks slotu (32 bit) + generacja (32 bit). Używany w komendach, zapisach,
     replayach i skryptach. Zastępuje osobny UID z permutacją.
   - Pule per typ (`pool[unit]`, `pool[house]`, `pool[group]`). Free-lista LIFO, deterministyczna. Zapis zachowuje
     numery slotów i dziury.
   - Iteracja zawsze po indeksie slotu, nigdy po kontenerze haszującym.
   - Brak ref-countingu i wskaźników między encjami. Posiadacz uchwytu sprawdza jego ważność przy użyciu.
   - Śmierć: flaga `dying` ustawiana od razu (celowanie w tym samym ticku ją widzi), usunięcie w sweepie na końcu ticku.

7. **Zachowanie jednostek i budynków:** dwuwarstwowe: **Zadanie** (maszyna faz z jawnym `phase`) → **Akcja** (krok na tick).
   - Typ jednostki lub budynku to dane (definicja) plus tag rodzaju. Bez hierarchii klas i obiektów wirtualnych na stercie.
   - Zadania i akcje to warianty POD w `std::variant`: serializacja i hash są trywialne.
   - Typy zadań i akcji są w kodzie. Parametry (liczby kroków animacji, czasy pracy, receptury) są w danych.

8. **Snapshot do interpolacji (prezentacja):** symulacja udostępnia snapshot pozycji (poprzedni i bieżący).
   Render, audio i UI czytają widoki tylko do odczytu.

   | Aspekt | Decyzja |
   |---|---|
   | Zawartość | Encje ruchome (jednostki, zwierzęta, pociski). SoA gęste po indeksie slotu: `generation`, `posX/posY` (raw Fixed), `direction`, `animId`, `animStep`, `owner`, `flags` (`kNoInterpolate` przy wejściu do budynku, spawnie, teleporcie) |
   | Bufory | `prev` i `curr` po stronie konsumenta (`game`), zamieniane wskaźnikiem. Symulacja wypełnia `curr` na końcu ticku, po komendach i sweepie |
   | Dopasowanie | `prev[slot]` ważny, gdy `prev.generation[slot] == curr.generation[slot]`. Inaczej rysowany jest `curr` bez interpolacji. O(1), bez map |
   | Nadrabianie | Przy serii ticków w jednej klatce wypełniane tylko dwa ostatnie |
   | Alfa | `alpha = czasOdTicku / interwał(speed)`, `tickLag = 1 − alpha`. Float wyłącznie w renderze. Pozycja = lerp(prev, curr) |
   | Animacje | Klatki zmieniają się co tick, bez interpolacji |
   | Reszta stanu | Budynki, teren i FOW: render czyta widoki `const` między tickami, bez interpolacji |
   | Przyszłość | Wątek symulacji: trzy bufory i kopia brudnych chunków |

9. **Kontrola spójności:** hash stanu (zastępuje kontrolę przez RNG).

   | Aspekt | Decyzja |
   |---|---|
   | Źródło prawdy | Jeden szablon `visit(Archive&)` na typ stanu. `SaveArchive`, `LoadArchive` i `HashArchive` (na `StateHasher`) używają tego samego kodu. Pole dodane do zapisu trafia do hasha automatycznie |
   | Hierarchia | `world` = hash z `{tick, seed, terrainRoot, pool[...], hands[], projectiles, scripts, ai}`. `terrainRoot` = hash z hashy chunków 32×32 |
   | Inkrementalność | Chunk ma bit `dirty` ustawiany przy mutacji kafla. Przeliczane są tylko brudne chunki. Pule liczone w całości |
   | Algorytm | FNV-1a 64 bit; ewentualna zmiana po benchmarku: Q-H4 |
   | Częstotliwość | MP: `world` co tick, 8 B w pakiecie komend. Replay: co K = 10 ticków. Testy: co tick |
   | Desync | Przy niezgodności peery wymieniają podhashe w dół drzewa (chunk, slot). Stan encji zrzucany do pliku diagnostycznego |
   | Cache | Cache (np. pathfinding) albo jest w hashu, albo jest dowodnie odbudowywalny z hashowanego stanu. Decyzja przy definicji cache |

10. **Zapis i replay:**
    - Jawnie wersjonowany schemat. Symetryczne `save`/`load` na tym samym `visit(Archive&)` (pkt 9).
    - Zapis świata: `sim::saveWorld`/`loadWorld` (`world_save.hpp`), nagłówek u32 magic `KRWS` + u32
      `kWorldSaveVersion`. Do pierwszego wydania bez migracji: zapis innej wersji jest odrzucany.
    - Strażnik formatu: `core::SchemaArchive` liczy odcisk samego układu pól (rodzaj i szerokość, nazwy markerów,
      bez wartości). Test trzyma tabelę `{wersja, odcisk}` tylko do dopisywania; zmiana układu bez podbicia wersji
      go łamie, zmiana zachowania symulacji nie.
    - Markery sekcji w buildach debug.
    - Replay: stan początkowy (`seed` i mapa) + `{tick, hand, seq, command}` + hash co K ticków.

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Floaty ze ścisłymi ustawieniami IEEE | Ryzyko różnic między kompilatorami i flagami (FMA, SSE vs x87), trudne do upilnowania |
| ECS ogólnego przeznaczenia (EnTT) | Kolejność iteracji i usuwanie wymagają dodatkowej dyscypliny. Własne pule są prostsze. Wrócimy, gdy pule się rozmnożą |
| Bit-zgodność z replayami i zapisami Remake'a | Niemożliwa (inne floaty, brak wersji). Celem jest zgodność zachowania |
| Park-Miller (A = 16807, M = 2^31−1) | Sekwencyjny stan, okres 2^31, słaba jakość statystyczna. Sekwencja nie jest obserwowalna, więc nie ma argumentu za nim |
| PCG32 / xoshiro z osobnymi strumieniami | Nadal sekwencyjne i zależne od kolejności; stan każdego strumienia trzeba zapisywać |
| SplitMix64 jako hash klucza | Brak formalnej gwarancji jakości dla strukturalnych liczników |
| Squares | Wymaga specjalnych kluczy |
| Globalny strumień RNG z losowaniem w protokole | Wydanie komendy zmienia losowość walk gdzie indziej; desync trudny do zlokalizowania |
| Osobny UID z permutacją i mapa UID → uchwyt | Zbędna warstwa; `EntityId<T>` wystarcza |
| Skan terenu co 200. kafla | O(liczba kafli) na tick; harmonogram daje ten sam rytm przy koszcie O(aktywne) |
| Hierarchia klas jednostek (dziedziczenie) | Wirtualne obiekty na stercie, trudny zapis i hash |
| AI mutujące stan bezpośrednio | Dwie ścieżki walidacji; AI przez komendy daje jedną |

Szczegóły: [przegląd §2–6](../archive/reviews/simulation-core.md).

## Konsekwencje
- **Zyskujemy:** desync wykryty w ticku, w którym powstał, i zlokalizowany do sekcji, chunku lub encji. Losowanie w jednym
  systemie nie zmienia wyników w innych. Koszt terenu i wzrostu proporcjonalny do aktywnych kafli.
- **Tracimy:** wygodę globalnego RNG i prostotę hierarchii klas. Każde losowanie wymaga jawnego klucza.
- **Do zrobienia:**
  - `core`: fixed-point, `distSq` w int64, Philox4x32-10 z wektorami KAT, `RngKey` i `RandomStream`, `StateHasher`, `Archive` (save, load, hash). To pierwsze zadania implementacyjne.
  - Każda mechanika z Remake'a: research (formuły, liczby) → test z liczbami z oryginału → implementacja. Testy: [przegląd §8](../archive/reviews/simulation-core.md).
  - Każda widoczna poprawka wierności (kadencja, liczba) trafia do [deviations.md](../design/deviations.md).
  - Harmonogram terenu: [ADR-0004](0004-terrain.md).

## Otwarte

| ID | Pytanie | Adresat / wejście |
|---|---|---|
| Q-T4 | ~~Kadencja logistyki~~ Rozstrzygnięte dla logistyki: [odstępstwo #31](../design/deviations.md), [ADR-0015](0015-economy-g1.md) pkt 9–10. Kadencja konstrukcji otwarta (G2) | Research: `KM_Hand.pas:2099-2135` | — |
| Q-T5 | Jaka jest dokładna `f(tileIndex)` (`TERRAIN_PACE`) i co dzieje się poza skanem (np. padające drzewa co tick)? | Research: `KM_Terrain.pas:5410+`. Test przypinający. [ADR-0004](0004-terrain.md) |
| Q-T7 | Czy zdarzenia skryptów mogą iść do kolejki opróżnianej na końcu fazy encji (ten sam tick) bez łamania skryptów, np. `ProcUnitDied` czytającego stan martwej jednostki? | ADR skryptów: przegląd użyć w kampaniach i mapach Remake'a |
| Q-C5 | Czy Remake w MP pokazuje potwierdzenie rozkazu w chwili kliknięcia, czy dopiero po wykonaniu komendy? | Research: GIP i UI. Jeśli po wykonaniu, natychmiastowe potwierdzenie jako odstępstwo w deviations.md |
| Q-H4 | Ile kosztuje `HashArchive` (FNV-1a bajt po bajcie) przy 1024² i typowej liczbie brudnych chunków? Powyżej 1 ms: XXH3-64 albo FNV na słowach 64 bit | Benchmark po implementacji `Archive` |
| Q-E6 | Czy AI działa na wszystkich peerach (deterministycznie), czy tylko u hosta z rozsyłaniem komend? | ADR sieci, po MVP |
