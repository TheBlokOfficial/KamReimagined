# C12b: mapa kodu (render pocisków: tor, łuk, klatka)

Stan: `main` po C4b/C5a (fd8c2b5). Spec: ADR-0011 pkt 15 (l.141-143), combat.md E16 (l.446-448, 458), research
`combat-projectiles.md` §5 (l.112-153), `animation-interpolation.md` l.88, `sprites-units.md` l.127, 202. Ścieżki od `src/`.
Wniosek wstępny: `ProjectileSnapshot` ma tor i `progress`, ale NIGDZIE nie jest czytany (`projectileSnapshot()` nie ma
konsumenta) i sim jeszcze nie wypełnia punktów ekranowych (przypis 1). Szacunek: ~130 linii produkcyjnych, jeden wycinek.

## Mapa

- `sim/include/kr/sim/snapshot.hpp:56-73` — `ProjectileSnapshot` — SoA po slotach: generation, type, startX/Y, endX/Y, arc, progress (raw Fixed) — źródło danych; do zmiany tylko przy luce (przypis 5)
- `sim/include/kr/sim/world.hpp:252-254` — `World::projectileSnapshot()` — jedyny odczyt dla `game`; zwraca jeden bufor (bez `previous`) — bez zmian
- `sim/src/snapshot.cpp:64-89` — `ProjectileSnapshot::capture` — `progress = elapsed*speed/length` obcięte do 1, `elapsed = tick - fireTick` — bez zmian (przy luce 5: dopisać kolumnę)
- `sim/src/world.cpp:209,419` — capture po `load` i na końcu `tick()` — bez zmian
- `sim/include/kr/sim/unit.hpp:58` — `UnitDefinitions::combat` (`data::CombatRules`) — `world.unitDefinitions().combat.ranged.types` (`RangedUnitRules{unitType, projectile}`, `data/include/kr/data/combat_rules.hpp:46-58`) — mapowanie `ProjectileKind` → typ jednostki → `datRecord` — tylko odczyt
- `data/include/kr/data/unit_dat.hpp:42-45,83-85` — `UnitAction::Special`, `UnitDatRecord::anim(action, dir)` → `AnimLoop{count, steps}` — pętla klatek pocisku = `anim(Special, dir)` rekordu łucznika / kuszownika / rogue — tylko odczyt
- `game/src/unit_sprites.cpp:76-87` — `geometryOf`, `loopStep` — pivot i klatka z pętli — użyć ponownie (przenieść z anonimowej przestrzeni do prywatnego nagłówka albo wywołać z nowego pliku)
- `game/src/unit_sprites.cpp:153-160` — `push` — `SpriteInstance{x, y, spriteWithTeam(archiveBase + step, team), sortKey}` — pocisk: `team = kNoTeam (0)`; wzór do powtórzenia
- `game/src/unit_sprites.cpp:15-44` — `kTile`, `kScale`, `fifthsOf`, `roundFifths` — Fixed kafle → 1/5 piksela → piksel — użyć ponownie dla `start/end` ekranowych
- `game/src/unit_sprites.cpp:270-334` — `buildWorldDrawList` — czyści `out`, dodaje ręka po ręce; zwierzęta ostatnie — kolejność dodania decyduje o remisach klucza; pociski dopisać na końcu (przypis 2)
- `game/include/kr/game/unit_sprites.hpp:67-79` — `WorldDrawList` — `sprites`, `spriteUnits` (równoległy wektor!), `houses`, `batches` — nowe sprite'y muszą dopisać `spriteUnits` pustym id, inaczej `pickUnit` rozjedzie indeksy
- `game/include/kr/game/unit_sprites.hpp:93-96` — `buildWorldDrawList(...)` — sygnatura — dopisać wywołanie `addProjectiles` (nowa funkcja, najlepiej nowy plik `game/src/projectile_sprites.cpp` + `.hpp`) po pętli rąk
- `game/src/game_session.cpp:71-92` — `drawWorldSprites` — `alphaRaw` z `m_alpha` (l.74-75), `unitAlpha(..., m_smoothUnits)` (l.87), `buildWorldDrawList`, `addWorldDrawList`, `finishFrame` — tu przekazać `world.projectileSnapshot()` i alpha; render nie musi się zmieniać
- `game/include/kr/game/unit_sprites.hpp:102-125` — `addWorldDrawList` — wysyła `batches` przez `layer.addSprites` — bez zmian, jeśli pociski są w `Kind::Sprites` (`closeRun`, unit_sprites.cpp:239-250)
- `render/include/kr/render/world_sprite_layer.hpp:106-110` — `WorldSpriteLayer::addSprites` — przyjmuje gotowe `SpriteInstance`, bez klipu; sort `SpriteSorter` stabilny po `sortKey` (l.55-71) — bez zmian
- `render/include/kr/render/sprite_renderer.hpp:21,85-99` — `kSpritePixelsPerTile = 40`, `kSortKeyScale = 5`, `SpriteInstance` — jednostki wyjścia — bez zmian
- `tests/game/unit_sprites_test.cpp` — wzorzec testu draw-listy (17 odwołań) — dopisać: pocisk w `progress` 0 / 0,5 / 1, brak sprite'a przy `count==0`

## Przypisy

1. **Dane z sim są puste do C5b.** `screenStart/screenEnd` pól `Projectile` nikt nie przypisuje (Grep `screenStart` w `sim/src`: tylko odczyt w `snapshot.cpp:75-78`; pole opisane w `projectile.hpp:16-19` jako 0 do lotu). `fireProjectile` (`sim/src/projectile.cpp:152,209`) ustawia `fireTick`, `arc`, nie ustawia `length`, `flightTicks`. Do C5b `progress = 1`, start = koniec = 0; test C12b na ręcznie zbudowanym `ProjectileSnapshot` (pola publiczne). Pociski nie są też usuwane (brak lądowania), więc w grze będą wisieć do C5b.
2. **Kolejność rysowania.** Brak researchu klucza sortowania pocisku (`unit-render.md:3` wyłącza pociski; `simulation.md:189` mówi tylko, że pociski są dodawane po jednostkach i domach). Propozycja: dopisać po `addUnits(kNatureOwner)` (l.333), klucz = y punktu na torze (Fixed → 1/5 px, bez wzniesienia łuku i bez uniesienia terenu, jak jednostki). Do potwierdzenia z użytkownikiem lub krótkim researchem.
3. **Interpolacja.** Snapshot pocisków jest jeden i dyskretny: `progress` dla ostatniego ukończonego ticku (ADR pkt 15: "rysowany z postępu, bez interpolacji"). Odpowiednik jednostek: `unitAlpha(alpha, smoothUnits)` (`unit_sprites.hpp:165-167`); domyślnie (bez `--smooth-units`) pocisk skacze co tick jak w Remake'u. Płynny wariant wymaga przyrostu `speed/length` na tick (luka 5).
4. **Fixed → piksele.** Punkt na torze: `u = progress` (float tylko w game/render), `x = lerp(startX, endX, u)`, `y = lerp(startY, endY, u) − arc·sin(πu) − 0,4` (kafle; research §5 l.124; kamień z wieży `cos(πu/2)` poza zakresem, brak `ProjectileKind` wieży, `combat_rules.hpp:42`). Potem `fifthsOf(raw) → roundFifths` (jak l.37-44) i kotwica `+ sprite->pivotX/pivotY` (l.176-177). NIE wołać `liftedPixelY`: wysokość terenu jest już odjęta w `screenStart/End` (snapshot.hpp:56-58, projectile.hpp:17-18); lerp liniowy między wysokością startu i celu jest zachowaniem Remake'a. `sin` w `float` dozwolone tylko w prezentacji (combat.md:448). Przesunięcie startu per kierunek i typ jest już w `screenStart` (ADR pkt 15 l.142); render go nie dodaje ani nie wczytuje tabel.
5. **Czego brakuje w `ProjectileSnapshot` (zmiana w sim).**
   - Kierunek: kierunek klatki pocisku (8 kierunków `UnitDirection`) wynika z wektora start→koniec; render liczy go sam z `startX..endY`, bez zmiany sim. Reguła wyboru kierunku nie jest w researchu (sprites-units.md:202 podaje tylko klatkę z `UnitActionByPercent`); do ustalenia.
   - Klatka: `frac = min(progress,1)·(count−1)`, krok = `Trunc` (animation-interpolation.md:88), z `anim(Special, dir)`. Wystarcza `progress`.
   - Opcjonalnie (płynny ruch): kolumna `progressStep` = `speed/length` w `sim/include/kr/sim/snapshot.hpp:59-70` i `sim/src/snapshot.cpp:64-89` (+3 linie). Bez niej wariant `--smooth-units` dla pocisków odpada. Zmiana snapshotu nie jest stanem (bez bumpu zapisu).
   - Dźwięk trafienia (C11b, nie C12b): `flightTicks − elapsed` nie ma w snapshocie; `game` czyta `World::projectiles()` (`world.hpp:129`, pola `flightTicks`, `fireTick`).
   - `heightScale1e4` (`combat_rules.hpp:89`) nie jest użyte w sim (Grep `sim/src`: brak); `arc` w snapshocie jest bez skali. Rozstrzygnąć w C5b (sim) albo mnożyć w game; ADR pkt 17: `heightScale1e4 = 300` (nie ustalono, czy to 3,0 w kaflach).
6. **Zestaw sprite'ów.** `Units_a.rxx` (archiwum Units warstwy, `WorldArchive::Units`), te same sloty co jednostki: pociski to NIE osobne indeksy, tylko pętla `Special` rekordu `unit.dat`: Arrow = `bowman` (id 17), Bolt = `crossbowman` (18), SlingRock = `rogue` (25) (`assets_src/units/units.json:20,21,28`, `combat.json:20-22`). Tablica zamiast literałów: dla `kind` znaleźć `RangedUnitRules` z `projectile == kind` → `unitType` → `types.types[unitType].datRecord` (wzór `recordOf`, unit_sprites.cpp:115-123). Rekrut (kamień z wieży) poza zakresem ADR-0011.
7. **Ryzyka.** (a) `spriteUnits` równoległy do `sprites` (przypis w mapie). (b) `generation == 0` = wolny slot; pomijać. (c) Brak widoczności/mgły: stosować `isVisible` do kafla lotu albo pominąć do wprowadzenia mgły (`WorldDrawFilter::visibleTiles`); pociski wylatują poza `unitClip` w poziomie, filtrować po punkcie na torze. (d) Pivot klatki `Special` bywa ujemny; `geometryOf` zwraca `nullptr` dla pustej klatki, wtedy nic nie rysować. (e) Klatka `count == 0` (typ bez `Special` w danych) → pominąć.

## Granice modułów

`docs/architecture/overview.md:43`: `render` zależy od `core, platform, data, sim (tylko odczyt)`; w praktyce `render` dostaje gotowe `SpriteInstance` (`world_sprite_layer.hpp:106-110`). Cała logika pocisków idzie do `game` (zna `sim`, `data`, `render`), w `render` brak zmian.

## Podział

~130 linii (nowy `game/src/projectile_sprites.cpp` ~90, hook w `buildWorldDrawList` i `drawWorldSprites` ~15, ewent. `progressStep` ~5, test ~40 poza limitem). Poniżej 150: jeden wycinek. Wyłączyć "płynny ruch" (kolumna `progressStep` + alpha), jeśli użytkownik go nie chce; wtedy ~110 linii.

## Niejasności

- Reguła kierunku klatki pocisku i klucz sortowania (przypis 2, 5): brak w researchu; nie czytano kodu Remake'a (brief).
- Czy `arc` ma być skalowany `heightScale1e4` i gdzie (przypis 5).
- Czy pocisk ma być widoczny na odkrytym, ale zamglonym kaflu (mgła nie istnieje).
