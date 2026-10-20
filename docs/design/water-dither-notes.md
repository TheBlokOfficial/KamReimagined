# Woda: dither przy niecałkowitym zoomie

Diagnoza po ocenie wizualnej. Kod: `src/render/src/terrain_shaders.hpp`. Zoom i skala: [deviations.md #7](deviations.md). Reguła wynikowa: [deviations.md #9](deviations.md).

## Stan

Woda rysowana nearest per teksel jak reszta terenu i jak w Remake'u, przy każdym zoomie, bez uśredniania dithera.
Pasy przy niecałkowitym zoomie i na ściśniętych zboczach są akceptowane. Reguła wiążąca: [deviations.md #9](deviations.md).

## Mechanizm

Kafel wody to szachownica 1 teksela w dwóch kolorach, czyli dither na kolor pośredni.
Przy skali niecałkowitej nearest daje część tekseli 2 px, a część 1 px, więc na szachownicy powstają regularne pasy (mory).
Na zboczach, gdzie wiersze tekseli są pomijane nierówno, pasy układają się wzdłuż poziomic.
Średnia bloku 2×2 daje dokładnie zamierzony kolor pośredni.

## Kierunki naprawy

| # | Kierunek | Stan | Decyzja |
|---|---|---|---|
| 1 | Spójny brzeg: uśredniane teksele dithera wody w kaflach przejść i warstwach | Wycofane (sesja 9) | D2 |
| 2 | Płynne przejście zamiast progu: mieszanie trybów w przedziale 0,5–0,75 teksela na piksel | Niepotrzebne (brak progu) | D2 |
| 3 | Próg zależny od skali ekranu, a nie od footprintu | Zastąpione przez „zawsze uśredniaj” (sesja 8) | D2 |
| 4 | „Sharp bilinear” dla całego terenu | Odrzucone przez użytkownika (sesja 8) | D3, [deviations.md #7](deviations.md) |
| 5 | Bez uśredniania, nearest jak w Remake'u | Przyjęte (sesja 9), do wdrożenia | D3 |
