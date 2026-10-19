# Woda: dither przy niecałkowitym zoomie

Diagnoza po ocenie wizualnej (sesja 7). Kod: `src/render/src/terrain_shaders.hpp`, `kMinDitherStep` i `averagesDither`. Zoom i skala: [deviations.md #7](deviations.md).

## Jak działa teraz
- Kafle wody KaM to szachownica 1 teksela w dwóch kolorach (np. kafel 192: turkus i brąz). Oddaje kolor pośredni.
- Shader ma dwa tryby i przełącza je progiem `kMinDitherStep = 0,75` teksela na piksel ekranu (dłuższa oś footprintu piksela):
  - **uśrednianie**: footprint ≥ 0,75, czyli skala ≤ 1,33 px/teksel, czyli zoom ≤ ok. 1,07 przy kaflu 40 px. Piksel bierze średnią bloku 2×2 tekseli, więc woda jest gładka, bez szachownicy;
  - **nearest**: footprint < 0,75. Każdy teksel jest blokiem pikseli. Przy skali niecałkowitej kolumny i wiersze tekseli mają na przemian 1 i 2 piksele, więc szachownica daje mory (pasy 2/1 px).
- Uśredniany jest tylko kafel bazowy wody i jego klatki animacji. Warstwy przejść (piasek albo trawa na wodzie) są rysowane nearest.

## Objawy i przyczyny

| Objaw | Przyczyna |
|---|---|
| Przy jednym zoomie (ok. 1,07) cała woda nagle traci szczegóły | Twardy próg: wszystkie płaskie kafle wody przechodzą w uśrednianie przy tej samej skali |
| Pochylone kafle rozmywają się już przy większym zoomie | Na zboczu kafel jest ściśnięty w pionie, więc footprint piksela jest większy i próg wypada przy wyższym zoomie |
| Przybrzeżne kafle się nie rozmywają; szachownica przy gładkiej wodzie | Kafle przejść nie są uśredniane, a ich część wodna to ten sam dither |
| Mory na wodzie powyżej progu | Nearest przy skali niecałkowitej (1,33–ok. 3) |

## Kierunki naprawy (do decyzji po pokazaniu w grze)
1. **Spójny brzeg:** uśredniać też teksele dithera w kaflach przejść, na przykład z flagą „dither wody” per teksel albo per kafel w danych kafli. Usuwa szachownicę przy gładkiej wodzie. D2.
2. **Płynne przejście zamiast progu:** mieszać tryb uśredniony i nearest w funkcji footprintu, np. w przedziale 0,5–0,75 teksela na piksel. Usuwa nagły przeskok, ale w przedziale przejściowym mory zostaje. D2.
3. **Próg zależny od skali, a nie od footprintu:** jeden próg dla całego ekranu, więc zbocza i płaskie kafle przełączają się razem. D2.
4. **„Sharp bilinear” dla całego terenu:** przy skali niecałkowitej wnętrze teksela zostaje nearest, a tylko piksele na granicy tekseli są mieszane. Usuwa nierówne kolumny 1/2 px na wszystkich kaflach, nie tylko na wodzie. Zmienia wygląd „nearest” z #7, więc to D3.

Rekomendacja: 1 + 3 jako minimum, potem pokazać użytkownikowi 4 jako wariant do porównania.
