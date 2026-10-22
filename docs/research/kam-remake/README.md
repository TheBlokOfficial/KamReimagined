# Rozpoznanie KaM Remake

Wiedza o referencyjnym [KaM Remake](https://github.com/reyandme/kam_remake) (Delphi/Free Pascal, ~190k LOC w `src/`
bez bibliotek zewnętrznych). Pierwsza analiza objęła commit `c24539f` (2026-10-17).

**Lokalna kopia referencyjna:** `D:\Projekty\kam_remake_ref` (checkout `c24539f`, poza repo, tylko do odczytu).
Agentom podajemy tę ścieżkę w briefie. Nie budujemy jej, nie uruchamiamy i nie modyfikujemy.

**Wersja wzorcowa to wydanie r16397** (instalacja gry, [ADR-0003](../../decisions/0003-asset-pipeline.md) pkt 3), nie
checkout `c24539f`, który jest nowszy. Zmiany po r16397 wymienia sekcja `KaM Remake Beta r_____` na początku
`Changelog.txt` w kopii referencyjnej; zachowanie z tych wpisów nie jest wzorcem, dopóki architekt go nie przyjmie.

Raporty pisze agent `researcher` (lub agenci badawczy). Odwołania `path:line` dotyczą repo KaM Remake.

| Raport | Temat |
|---|---|
| [architecture.md](architecture.md) | Struktura kodu, moduły, globalny stan, sprzężenia, czego unikać i co warto zachować |
| [data-formats.md](data-formats.md) | Formaty zasobów: sprite'y, palety, teren, mapy, misje, definicje, dźwięki, zapisy |
| [simulation.md](simulation.md) | Tick, determinizm, multiplayer, encje, ekonomia, pathfinding, walka, render, skrypty |
| [terrain-pace.md](terrain-pace.md) | Faza skanu terenu (`TERRAIN_PACE=200`, `f(idx) = idx mod 200`), zanik, wzrost i odczyty `JamMeter`, co jeszcze robi skan |
