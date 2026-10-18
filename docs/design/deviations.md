# Rejestr zmian względem oryginału

Zasada: **ta sama gra w odczuciu.** Zmieniamy mechaniki i technologię, ale nie dodajemy treści wymagających nowej grafiki.
Każda świadoma zmiana zachowania gry względem KaM / KaM Remake trafia tutaj.

| # | Obszar | Oryginał | Reimagined | Powód | Status |
|---|---|---|---|---|---|
| 1 | Teren | Gotowe kafle przejść (np. piach+ziemia: róg / krawędź / ćwiartka) | Rodzaj terenu w wierzchołkach + blendowanie w shaderze z tekstur bazowych i masek | Dowolne połączenia, generowanie świata, gładsze przejścia | Proponowane (ADR-0003) |
| 3 | Skala mapy | Maks. 256×256 | Do 1024×1024 (pathfinding hierarchiczny, render w chunkach) | Większe mapy | Proponowane |
| 4 | Model siatki | ID kafla + rogi per kafel + warstwy (niejednoznaczne) | Dual grid: dane na wierzchołkach, wygląd kafla wyliczany | Jedno źródło prawdy | Proponowane |
| 2 | Symulacja | Floaty + kontrola tylko stanu RNG | Fixed-point + hash pełnego stanu | Pewny determinizm, wykrywanie desynców | Proponowane (ADR-0002) |

Kandydaci do omówienia: multiplayer (reconnect, obserwatorzy), generator map, natywne rozdzielczości i skalowanie UI, paleta kolorów graczy.
