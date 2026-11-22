# Pociski startują zbyt wysoko nad strzelcem

Zakres: kusznik (bełt), łucznik (strzała), procarz (kamień). Źródła: nasz kod, research `combat-projectiles.md`,
kopia Remake'a (`R:` = `D:\Projekty\kam_remake_ref\src\`, r16397 / `c24539f`; zmiany po r16397 nie dotykają toru).

## 1. Gdzie rysowany jest pocisk (progress = 0) i strzelec

Układ: kafle, 0-based, róg kafla strzelca = (x, y), teren o wysokości 0. Remake liczy 1-based i odejmuje `−1` w
`AddProjectile` (`R:render/KM_RenderPool.pas:1025-1026`; **Internal**), po przeliczeniu na 0-based wynik jest ten sam.

| Element | Nasz kod | Remake (po przeliczeniu na 0-based) |
|---|---|---|
| Strzelec, stopy | `(x+0,5; y+0,6)`, `unit_sprites.cpp:23-24, 178-179` | `(x+0,5; y+0,6)`, `UNIT_OFF_X/Y = −0,5/−0,4` (`R:res/KM_ResUnits.pas:188-189`) **Observable** |
| Start toru | `from + OFFSET`, `projectile.cpp:153-157` | `aStart + OFFSET` (`R:KM_Projectiles.pas:264-265`) |
| Pocisk przy u=0 | start `− 0,4` w Y, `projectile_sprites.cpp:36-39` | start `− 0,4` w Y (`R:KM_Projectiles.pas:388`) |
| Kotwica sprite'a | `x·40 + pivotX`, `y·40 + pivotY` (górny lewy róg), `unit_sprites.cpp:302-303` | `P + pivot/40 − 1` (dolny róg; ten sam punkt po przeliczeniu) |

Różnica nad płaskim terenem: **0 kafli** (kod porównany linia po linii; wnioskowane z kodu, nie z uruchomienia gry).
Tabele przesunięć w `assets_src/units/combat.json:36-40` zgadzają się z researchem §5.

Punkt startu względem stóp (płasko, `dy` = start − 0,4 − 0,6):

| Typ | Kierunek | Start (x, y) | Nad stopami | W prawo |
|---|---|---|---|---|
| bełt | E | `(0,5; 0,35−0,4)` | 0,65 | 0,0 |
| bełt | N | `(0,5; 0,2−0,4)` | 0,80 | 0,0 |
| strzała | E | `(0,7; 0,3−0,4)` | 0,70 | +0,2 |
| strzała | N | `(0,5; 0,2−0,4)` | 0,80 | 0,0 |
| kamień | E | `(0,7; 0,3−0,4)` | 0,70 | +0,2 |
| kamień | N | `(0,7; 0,2−0,4)` | 0,80 | +0,2 |

Oba silniki celowo startują ok. 0,7 kafla nad stopami (komentarz Remake'a: „launches from the bow not feet”,
`R:KM_Projectiles.pas:387`). To nie jest 1–2 kafle.

## 2. Przyczyna

**Skala wysokości terenu w sim jest 1,7× za duża.** Wysokości w naszym `Terrain` to `round(h_R · 17/10)`
(`game/src/original_map.cpp:117`, `render/terrain_renderer.hpp:20-26`, ADR-0004 pkt 10), a `screenPoint` mnoży je przez
`heightScale1e4 = 300` (0,03 kafla na jednostkę), czyli przez stałą Remake'a `1/33,333` przeznaczoną dla wysokości
Remake'a (`R:common/KM_Defaults.pas:14`).

| Miejsce | Skala | Źródło |
|---|---|---|
| Teren i jednostki (poprawnie) | `3/170 = 0,017647` kafla na jednostkę naszej wysokości | `terrain_renderer.hpp:23-26`, `unit_sprites.cpp:29-31, 454-456` |
| Start i koniec pocisku (błąd) | `300/10000 = 0,03` | `assets_src/units/combat.json:30`, `projectile.cpp:139-141` |

Nadmiar uniesienia `= 0,012353 · h_nasza = 0,021 · h_R` kafla. Przykłady: `h_R=30` → 0,63; `50` → 1,05; `100` → 2,1
kafla. Dotyczy punktu startu (`projectile.cpp:154`) i punktu końca (`:156`) tak samo. Na wysokości 0 błędu nie ma, więc
pasuje do „1–2 kafli” tylko na wzgórzach (**wnioskowane**, nie sprawdzone w grze).

Wykluczone (kod zgodny z Remake'iem): brak `−1` (to konwersja 1-based, nie dotyczy nas), znak `0,4`, podwójne
odjęcie wysokości (`projectile_sprites.cpp` nie woła `liftedPixelY`), skala łuku (łuk przy u=0 wynosi 0), start z rogu
zamiast środka (offsety z tabel). Drobne: Remake próbkuje wysokość w `(x+1, y+1)` jako 0-based (**Internal**, artefakt
konwersji), my w `(x, y)` (róg), jednostka w stopach; różnica rzędu ułamka kafla na zboczu, pomijalna.

## 3. Poprawka

| Co | Gdzie | Zmiana |
|---|---|---|
| Przeliczenie wysokości | `src/sim/src/projectile.cpp:139-140` (`screenPoint`) | Zamienić wysokość naszą na jednostki Remake'a (`× 10/17`) przed mnożeniem przez `heightScale1e4/10000`; dane (`combat.json:30`, test `combat_rules_test.cpp:65`) zostają. Dwa `mulDiv` na `Fixed`; unikać `fromInt(170000)` (przepełnia Q16.16) |
| Komentarz | `projectile.cpp:137` | „wysokość terenu naszej skali (×1,7)” |
| ADR | `docs/decisions/0011-combat.md:91` | Dopisać, że `hY` używa wysokości w jednostkach Remake'a |
| Test | nowy przypadek w `tests/sim/` | Strzał nad terenem o wysokości 85 (h_R = 50): `screenStart.y == y − 1,5 + offset` (±1/65536), a nie `−2,55` |

Warianty: `heightScale1e4 = 176` w danych (błąd 0,27%, do 0,012 kafla przy 255; gorsze, bo ADR-0011 pkt 8 obiecuje
< 10⁻⁵) albo para `num/den` w danych (większa zmiana formatu).

| Pytanie | Odpowiedź |
|---|---|
| Wszystkie trzy typy? | Tak, jedna funkcja `screenPoint` dla bełtu, strzały i kamienia procarza |
| Koniec toru (trafienie)? | Tak, `screenEnd` ma ten sam błąd (`projectile.cpp:156`): pocisk dolatuje 0,021·h_R kafla nad cel. Punkt lądowania w sim (`target`) jest poprawny |
| Sim czy game? | **Sim.** Punkty ekranowe liczy sim, `game` dostaje je gotowe (`snapshot.cpp:76-79`) i nie da się ich naprawić w `projectile_sprites.cpp` |
| Stan i hash? | Tak. `screenStart`, `screenEnd`, `length` i `flightTicks` są w `Projectile::visit` (`projectile.hpp:43-50`), więc zmienia się hash i (na zboczach) tick lądowania: stare zapisy z pociskami w locie i stare replaye na pagórkach nie odtworzą się 1:1. Format zapisu bez zmian (te same pola) |

Weryfikacja po poprawce: strzał na mapie z płaskim terenem (wysokość 0) powinien wyglądać jak dotąd; na wzgórzu pocisk
startuje 0,65–0,8 kafla nad stopami strzelca.
