# Woda: dither przy niecałkowitym zoomie

Diagnoza po ocenie wizualnej. Kod: `src/render/src/terrain_shaders.hpp`, `kMinDitherStep` i `averagesDither`. Zoom i skala: [deviations.md #7](deviations.md). Reguła wynikowa: [deviations.md #9](deviations.md).

## Jak działa teraz
- Kafle wody KaM to szachownica 1 teksela w dwóch kolorach (np. kafel 192: turkus i brąz). Oddaje kolor pośredni.
- Shader przełącza dwa tryby progiem `kMinDitherStep = 0,75` teksela na piksel ekranu. Decyzja jest wspólna dla całego ekranu, liczona ze skali ekranu, nie z footprintu pojedynczego kafla:
  - **uśrednianie** (≤ 1,33 px na teksel, zoom ≤ ok. 1,07 przy kaflu 40 px): piksel bierze średnią bloku 2×2 tekseli, więc woda jest gładka;
  - **nearest** powyżej progu: każdy teksel to blok pikseli. Przy skali niecałkowitej kolumny i wiersze mają na przemian 1 i 2 px, więc szachownica daje mory.
- Uśredniane są teksele dithera wody: kafel bazowy i jego klatki animacji, a także teksele dithera w kaflach przejść przy wodzie i w warstwach przejść (piasek albo trawa na wodzie). Które teksele są ditherem wody, wyznacza się z obrazów kafli przy ładowaniu. Teksele lądu zostają nearest.

## Objawy i przyczyny

| Objaw | Przyczyna |
|---|---|
| Przy jednym zoomie (ok. 1,07) cała woda nagle traci szczegóły | Twardy próg: wszystkie płaskie kafle wody przechodzą w uśrednianie przy tej samej skali |
| Pochylone kafle rozmywają się już przy większym zoomie | Na zboczu kafel jest ściśnięty w pionie, więc footprint piksela jest większy i próg wypada przy wyższym zoomie |
| Przybrzeżne kafle się nie rozmywają; szachownica przy gładkiej wodzie | Kafle przejść nie są uśredniane, a ich część wodna to ten sam dither |
| Mory na wodzie powyżej progu | Nearest przy skali niecałkowitej (1,33–ok. 3) |

## Kierunki naprawy

| # | Kierunek | Stan | Decyzja |
|---|---|---|---|
| 1 | Spójny brzeg: uśredniane teksele dithera wody w kaflach przejść i warstwach | Wdrożone (sesja 8) | D2 |
| 2 | Płynne przejście zamiast progu: mieszanie trybów w przedziale 0,5–0,75 teksela na piksel | Nie wdrożone | D2 |
| 3 | Próg zależny od skali ekranu, a nie od footprintu | Wdrożone (sesja 8) | D2 |
| 4 | „Sharp bilinear” dla całego terenu: wnętrza tekseli nearest, mieszane tylko granice tekseli | Dostępne pod F7 do porównania; domyślnie nearest | D3, wybór otwarty ([deviations.md #7](deviations.md)) |
