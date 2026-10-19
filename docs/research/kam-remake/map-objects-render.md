# Rysowanie obiektów mapy (drzewa, kamienie, krzewy, zboże, winorośl) w KaM Remake

Status: **kompletny co do pytań 1-7**, z lukami oznaczonymi "niezweryfikowane" (patrz §9). Kontekst formatu `mapelem.dat` i zbiorów sprite'ów: `sprites-mapelem.md` (nie powtarzam).

Skróty: `Ref` = `D:\Projekty\kam_remake_ref\src\`. Tagi: **[Obs]** = widoczne dla gracza, **[Int]** = wewnętrzne Remake'a. Stałe: `CELL_SIZE_PX = 40` (`common\KM_Defaults.pas:13`), `CELL_HEIGHT_DIV = 33.333` (`:14`).

## 1. Pozycja sprite'a na ekranie [Obs]

Wszystko w jednostkach kafelka (1 = 40 px przy zoom 1), oś Y w dół. `RenderMapElement1` (`Ref\render\KM_RenderPool.pas:581-627`), obiekt w `Land[Y,X].Obj` (X,Y są 1-based):

| Krok | Wzór | Linia |
|---|---|---|
| Kotwica | `pX = X-1`, `pY = Y-1` (lewy górny wierzchołek kafla (X,Y), czyli wierzchołek `Land[Y,X]`) | `:616-617` |
| Klatka referencyjna | `Id0 = Step[1] + 1` (zawsze pierwsza klatka animacji, niezależnie od bieżącej) | `:612` |
| Stopa (do wysokości i sortowania) | `gX = pX + (Pivot[Id0].X + Size[Id0].X/2) / 40`; `gY = pY + (Pivot[Id0].Y + Size[Id0].Y) / 40` | `:618-619` |
| Róg sprite'a | `cornerX = pX + Pivot[Id].X / 40`; `cornerY = pY - RenderHeightAt(gX,gY) + (Pivot[Id].Y + Size[Id].Y) / 40` (`Id` = bieżąca klatka) | `:620-621` |
| Rysowanie | quad: lewy dolny róg `(rX, rY)`, rośnie w górę o `pxHeight/40`, w prawo o `pxWidth/40`; `rX = Round(cornerX*40)/40`, `rY` analogicznie (przyciągnięcie do pełnego piksela przy zoom 1) | `:1207-1222`, `Ref\utils\KM_Utils.pas:40-43` |

Czyli lewy górny róg obrazu = `(pX + Pivot.X/40, pY - h + Pivot.Y/40)`. `Pivot` z RXX jest ze znakiem (zwykle ujemny Y: sprite sięga w górę od kotwicy).

Wysokość terenu:
- `RenderHeightAt(x, y)` (`Ref\terrain\KM_Terrain.pas:5172-5186`): `Xc = Trunc(x)`, `Yc = Trunc(y)` (clamp 0..MapX-1 / MapY-1), dwuliniowa interpolacja 4 wierzchołków `LandExt[Yc+1..Yc+2, Xc+1..Xc+2].RenderHeight` (indeks 1-based), wynik `/ CELL_HEIGHT_DIV`. Interpolacja `Mix(a,b,t) = a*t + b*(1-t)` (`Ref\utils\KromUtils.pas:345-348`); wzdłuż X `Mix(prawy, lewy, Frac(x))`, wzdłuż Y `Mix(dolny, górny, Frac(y))`, więc to zwykła bilinearna.
- Jednostka: bajt wysokości wierzchołka / 33.333 = kafelków; przy zoom 1 to **1.2 px na jednostkę wysokości** (40/33.333). Wierzchołek terenu jest rysowany w `(X-1, Y-1 - h/33.333)` (`Ref\render\KM_RenderTerrain.pas:954-957`), więc obiekt i teren używają tej samej konwersji.
- `RenderHeight` = `Height`, chyba że warstwa `mlFlatTerrain` włączona (wtedy `HEIGHT_DEFAULT`) (`Ref\terrain\KM_TerrainTypes.pas:311-317`). Domyślne warstwy: obiekty, domy, jednostki, nakładki (`Ref\game\KM_GameParams.pas:125`).
- **Wysokość liczona raz dla stopy klatki 1** (`gX,gY` z `Id0`), a nie dla bieżącej klatki: sprite nie "skacze" w pionie w trakcie animacji, mimo zmiennego rozmiaru klatek. Wysokość jest wartością w jednym punkcie (stopa sprite'a), nie wierzchołka kotwicy.

Kamienie, krzewy, pniaki i drzewa idą tą samą ścieżką (`RenderMapElement`, `:570-578`). Wyjątek: `WineOrCorn` (niżej).

### 1.1 Zboże i winorośl (`RenderMapElement4`, `:631-679`) [Obs]

Wszystkie podsprite'y kotwiczone względem `(aLocX, aLocY)` bez odejmowania 1; przesunięcia `-0.75/-0.25` dają pozycje wewnątrz kafla `(X-1..X, Y-1..Y)`. Wysokość i stopa liczone jak wyżej, ale per podsprite (z jego `aLocSubX/Y` zamiast `pX/pY`) (`:644-647`).

| Obiekt | Podsprite'y (kolejność dodania, klatka animacji, pozycja X, Y) | Linia |
|---|---|---|
| Winorość (54..57), "double" | (`step`, X-0.75, Y-0.6), (`step+1`, X-0.25, Y-0.6) | `:667-671`, `:575` |
| Zboże (58, 59 i inne `WineOrCorn`) | (`step`, X-0.75, Y-0.75), (`step+1`, X-0.25, Y-0.75), (`step+1`, X-0.75, Y-0.25), (`step`, X-0.25, Y-0.25) | `:673-678` |

Uwaga: `aIndex in [54..57]` oznacza "dwa sprite'y"; komentarz w kodzie mówi, że wszystkie inne `WineOrCorn` są "doubles", ale kod daje cztery dla nie-winorośli (`:574-575` vs `:667-678`) - komentarz jest mylący, obowiązuje kod. Dla `WineOrCorn` nie ma specjalnego traktowania `Count=0` ani `OBJ_BLOCK`.

## 2. Animacja [Obs]

| Aspekt | Reguła | Linia |
|---|---|---|
| Licznik | globalny `gTerrain.AnimStep` (Cardinal), `+1` na każdy tick gry w `TKMTerrain.UpdateState`; w edytorze `IncAnimStep` | `Ref\terrain\KM_Terrain.pas:5431`, `:5218-5221`, `Ref\game\KM_Game.pas:3279` |
| Tempo | 1 klatka na tick; tick = `SpeedPace / speed` = **100 ms** przy x1 (`SPEED_PACE_DEFAULT = 100`) | `Ref\common\KM_Defaults.pas:319`, `Ref\game\KM_Game.pas:2857-2860` |
| Klatka | `step = (AnimStep mod Count) + 1`; sprite = `Step[step] + 1` (przy wyłączonej interpolacji) | `Ref\res\KM_ResInterpolation.pas:160,173` |
| Faza per obiekt | **brak**: wszystkie obiekty z tym samym `Count` animują się synchronicznie; nie ma offsetu z x/y | `KM_RenderPool.pas:493,611` |
| Pętla | statyczne `RenderMapElement` zawsze `aLoopAnim = True`; po `Count` klatkach wraca na 1 | `:577` |
| Interpolacja | `GFX.InterpolatedAnimations` domyślnie `False`; po włączeniu 8 podkroków (`INTERP_LEVEL = 8`) z sprite'ów dodatkowych w `.rxa` [Int]. Dla wiernego odtworzenia: ignorować | `Ref\settings\KM_GameSettings.pas:493`, `KM_ResInterpolation.pas:9,162-165` |
| Zamrożenie | tylko gdy `DynamicFOW` (domyślnie `False`) i kafel w mgle (rewelacja <= 128): `AnimStep := 0` | `KM_RenderPool.pas:606-610`, `KM_GameParams.pas:130` |
| Zboże | pary klatek `step` i `step+1` w jednym kaflu (przesunięcie o 1 tick w obrębie kafla) | `:669-677` |

### 2.1 Padające drzewa [Obs]

- Ścięcie (`FallTree`): na polu od razu zostaje obiekt pniaka, a do listy `FallingTrees` trafia (pozycja, id obiektu "Fall", `startTick = AnimStep`) (`Ref\terrain\KM_Terrain.pas:3233-3243`).
- Rysowanie: `RenderMapElement1(obj, AnimStep - startTick, x, y, aLoopAnim=False)` po wszystkich statycznych obiektach (`KM_RenderPool.pas:497-502`). Klatka = `((AnimStep - start) mod Count) + 1`.
- Koniec: gdy `AnimStep >= start + Count - 1`, `ChopTree` usuwa animację (`KM_Terrain.pas:5434-5436`) w `UpdateState`, przed następnym renderem. Widoczne klatki to 1..Count-1 (ostatnia nigdy nie jest narysowana; niezweryfikowane czy jest pusta). Czas = (Count-1) × 100 ms.
- `aLoopAnim=False` wyłącza tylko podkroki interpolacji na ostatniej klatce; bez interpolacji bez znaczenia.
- Dźwięk `sfxTreeDown` tylko gdy kafel w pełni odkryty (`:3244-3245`) [Obs, audio].

## 3. Kolejność rysowania [Obs]

Kolejność klatki (`KM_RenderPool.pas:285-365`):

1. Teren bazowy (`RenderBase`, z depth testem; zawiera kafle, drogi, pola jako warstwy terenu, cienie/światło terenu) (`:307-314`).
2. Depth test wyłączony (`:318`); nakładki (`RenderFences`, `RenderPlayerPlans`: płotki, plany pól/domów/dróg) (`:320-324`).
3. `fRenderList.Clear`; do listy dodawane w kolejności: obiekty terenu (`CollectTerrainObjects`), padające drzewa, tabliczki planów (`:338`, `:479-517`); potem `gHands.Paint` (domy i jednostki), `gProjectiles.Paint` (`:342-343`).
4. `SortRenderList` + `Render` (`:348-349`).
5. **FOW** jako mnożący overlay `glBlendFunc(GL_ZERO, GL_SRC_COLOR)` (`:354`, `Ref\render\KM_RenderTerrain.pas:1052-1074`), na końcu - przyciemnia także obiekty.
6. UI kursora, alerty.

Zatem obiekty są rysowane **po całym terenie, drogach i planach**, razem z domami i jednostkami w jednej liście sortowanej. Pola uprawne (teren) są pod obiektami; zboże/winorość to obiekty na polu.

Klucz sortowania: `Feet.Y` (float, rosnąco - mniejsze Y rysowane pierwsze, czyli bliżej góry ekranu na spodzie) (`:1997-2086`). `Feet.X` nie bierze udziału. Sort **stabilny** (merge sort, remis `<=` zachowuje kolejność dodania) (`:2031,2082`). Skutek remisów: obiekty (wiersz po wierszu: pętla `I` zewnętrzna, `K` wewnętrzna, `:489-494`) przed padającymi drzewami, przed domami/jednostkami.

`Feet.Y` per typ:

| Typ | `Feet.Y` | Linia |
|---|---|---|
| Obiekt mapy | `(Y-1) + (Pivot[Id0].Y + Size[Id0].Y)/40` (spód klatki 1, wysokość terenu NIE wliczona) | `:619,625` |
| Zboże/winorość | `aLocSubY + (Pivot0.Y + Size0.Y)/40` | `:645,652` |
| Jednostka | `pY + (Pivot[idStill].Y + Size[idStill].Y)/40` | `:1054,1060` |
| Dom | `Loc.Y + max(groundWood, groundStone)/40 - 1.5` | `:788-792` |

Dzieci (flagi, cienie dołączone, kolejne warstwy domu, `NewInst=False`) rysowane zaraz po rodzicu (`:2213-2220`). Obiekty mapy nie mają dzieci.

## 4. Cienie i alfa [Obs / Int]

| Fakt | Linia |
|---|---|
| Sprite'y w RXX mają cień jako **czarne piksele** `$FF000000` (szachownica z oryginału); piksele nieczarne i nieprzezroczyste = obiekt | `Ref\utils\algorithms\KM_SoftShadows.pas:69-89` |
| `ssOnlyShadow` dla całego `rxTrees`: konwertuje tylko czarne piksele cienia, kolor obiektu nietknięty | `Ref\res\KM_ResSprites.pas:341`, `:367-369` |
| Konwersja: cień = czarny (RGB 0), alfa = `Round(rozmyty * 150)` (`SHADING_LEVEL = 150` z 255, czyli ok. 59% krycia), rozmycie `BLUR_RADIUS = 2.0` px (stożek `2 - odległość`), cień rozlewa się także na przezroczyste piksele obok cienia; izolowane piksele cienia (1 sąsiad) odrzucane | `KM_SoftShadows.pas:40-41,191-225,273`, `:355-365` |
| Konwersja jest robiona **offline** w `Utils\RXXPacker` (`SoftenShadowsRange(1, Count)` dla Trees, Houses, Units), wynik zapisany jako `Trees_a.rxx` i (z doklejonymi sprite'ami interpolacji) `Trees.rxa` | `Ref\..\Utils\RXXPacker\KM_RXXPacker.pas:149-201` |
| W runtime przy `GFX.AlphaShadows = True` (**domyślnie**): ładowane `Trees.rxa` jeśli istnieje, inaczej `Trees_a.rxx`, inaczej `Trees.rxx`. W instalacji są wszystkie trzy pliki | `KM_GameSettings.pas:406`, `KM_ResSprites.pas:1968-1976,2033-2043`; instalacja: `data\Sprites\Trees.rxx`, `Trees_a.rxx`, `Trees.rxa` |
| Tekstura trees przy alpha shadows: RGBA8 (inaczej RGB5A1) | `KM_ResSprites.pas:1300-1303` |
| Mieszanie: globalnie `glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)` (nie premultiplied), `GL_BLEND` włączone, brak testu alfa dla obiektów | `Ref\render\KM_Render.pas:120-121`, `KM_RenderPool.pas:1210-1223` |
| Kolor wierzchołka `glColor4ub(255,255,255,255)`: sprite bez tintu | `KM_RenderPool.pas:1213` |
| **Cień nie jest osobnym przebiegiem**: jest półprzezroczystymi pikselami w tym samym quadzie co drzewo, więc kolejność = kolejność sprite'a; cień drzewa A może zostać zasłonięty przez późniejszy sprite B, a cień rysuje się nad wcześniej narysowanymi sprite'ami | `:1218-1223`, brak dodatkowych passów w `Render` |
| Filtrowanie tekstur sprite'ów: `ftNearest` (`LINEAR_FILTER_SPRITES = False`) | `KM_ResSprites.pas:1448-1450`, `KM_Defaults.pas:204` |

Wyłączone `AlphaShadows` (czyste `Trees.rxx`, RGB5A1): zachowanie cienia niezweryfikowane (prawdopodobnie czarna szachownica jak w oryginale). Do odtworzenia wystarczy ścieżka `_a`.

Dla importera: użyć `Trees_a.rxx` (te same ID sprite'ów co `Trees.rxx`, 1:1); `Trees.rxa` dodaje tylko sprite'y interpolacji o ID > Count bazowego (niezweryfikowane dokładnie, `KM_RXXPacker.pas:204-216`). Jeśli nasz importer czyta `Trees.rxx` i sam nie zmiękcza cieni, dostanie czarne szachownice zamiast gładkiego cienia - trzeba powtórzyć algorytm powyżej albo użyć `_a`.

## 5. Obiekty nigdy nierysowane [Obs]

| Id | Reguła | Linia |
|---|---|---|
| `OBJ_NONE = 255` | pomijane w pętli kolekcji | `KM_RenderPool.pas:492` |
| `Anim.Count = 0` | pomijane (`Exit`); dotyczy też rekordów 254, 255 (wyzerowane przy wczytaniu) | `:604` |
| `OBJ_BLOCK = 61` | w grze nic; w edytorze czerwony kontur + czerwony quad `$600000FF` | `:592-601`, `KM_TerrainTypes.pas:170` |
| `Id <= 0` z interpolacji | pomijane | `:613` |
| Wierzchołek kotwicy niewidoczny w FOW | pomijane, gdy `CheckVerticeRenderRev(X,Y) <= FOG_OF_WAR_MIN (80)`; bez dynamicznego FOW wartość to 0 lub 255, więc ukryte tylko gdy wierzchołek nieodkryty (rewelacja < 80) | `:572,590`, `Ref\game\KM_FogOfWar.pas:382-399`, `KM_Defaults.pas:531` |
| Warstwa `mlObjects` wyłączona | nic (w grze domyślnie włączona) | `:483` |
| Kafel poza clipRect | patrz §7 | |

Rysowane tylko w edytorze: kwadrat/ramka `OBJ_BLOCK`; podgląd kursora i podświetlenie usuwania (`RenderMapElement(..., aDoImmediateRender, aDeleting)`, `:1707-1708,1881`, `DELETE_COLOR`); `gGame.MapEditor.Paint(plObjects)` (`:485-486`, treść niezweryfikowana). Obiekt 254 (`OBJ_INVISIBLE`) w grze: `Count` z pliku (zakładamy 0 wg `sprites-mapelem.md`), więc niewidoczny.

## 6. Światło i mgła wojny [Obs]

- **Brak oświetlenia terenu na obiektach**: światło/cień terenu (`RenderLight`) dotyczy tylko kafli terenu (`KM_RenderTerrain.pas:954-1035`); sprite'y rysowane z białym kolorem po całym terenie (`KM_RenderPool.pas:1213`). Wzgórzowe cienie terenu nie zaciemniają drzew.
- **Mgła**: obiekty rysowane normalnie, potem cały ekran mnożony teksturą mgły (`GL_ZERO, GL_SRC_COLOR`), więc obiekt w mgle jest przyciemniony jak teren (`:354`). Dodatkowo obiekt jest w ogóle ukryty, gdy jego wierzchołek kotwicy jest nieodkryty (§5).

## 7. Inne obserwacje

| Fakt | Linia |
|---|---|
| Przycinanie do widoku: obiekty z kafli `Left..Right`, `Top..Bottom` z `Viewport.GetClip`; `Bottom` ma **+5 kafli** zapasu "dla wysokich drzew", `Top` -1, `Left/Right` bez zapasu (Left = min 1, **Right = max MapX-1**, **Bottom = max MapY-1**) | `Ref\gui\KM_Viewport.pas:261-273` |
| Skutek [Obs]: obiekty na ostatniej kolumnie (X = MapX) i ostatnim wierszu (Y = MapY) nigdy nie są rysowane; wysokie sprite'y z kafli tuż nad górną krawędzią mogą pojawić się dopiero po wejściu kafla do clip (zapas tylko 1 u góry, pop-in niezweryfikowany wizualnie) | `:263-273` |
| Brak losowych przesunięć pozycji, skali, ani odbić obiektów; jedyna "losowość" to wybór id obiektu przy generowaniu mapy/sadzeniu | cały `RenderMapElement1/4` |
| Przesunięcie pikselowe: pozycja sprite'a zaokrąglana do pełnego piksela ekranu (przy zoom 1) | `:1207-1208` |
| Test klikalności obiektów w grze: brak (UID = 0 dla obiektów, nie wchodzą do selekcji) | `AddSpriteG(..., 0, ...)` `:625` |

## 8. Algorytm do odtworzenia (skrót)

```
dla każdego kafla (X,Y) w clip, Obj != 255, Anim.Count > 0, Obj != 61, wierzchołek (X,Y) odkryty:
  step = (AnimStep mod Count) + 1 ; Id = Step[step] + 1 ; Id0 = Step[1] + 1
  gX = (X-1) + (Pivot[Id0].x + Size[Id0].x/2)/40
  gY = (Y-1) + (Pivot[Id0].y + Size[Id0].y)/40
  h  = bilinear(H, gX, gY)/33.333            // H = bajty wysokości wierzchołków 1-based
  left = (X-1) + Pivot[Id].x/40 ; bottom = (Y-1) - h + (Pivot[Id].y + Size[Id].y)/40
  zaokrągl left/bottom do 1/40 ; dodaj do listy (klucz = gY)
zboże/winorość: 2 lub 4 podsprite'y wg §1.1
padające drzewa: osobna lista, klatka = (AnimStep - start)+1, usuń przy AnimStep >= start+Count-1
sortuj stabilnie po gY rosnąco razem z domami i jednostkami ; rysuj alpha-blend SRC_ALPHA/ONE_MINUS_SRC_ALPHA ; potem FOW
```

## 9. Niezweryfikowane / luki

- Konkretne wartości `Pivot` sprite'ów drzew (czy kotwica to środek dolnej krawędzi kafla, czy wierzchołek): nie odczytano plików `Export\Trees.rxx\1_NNNN.txt` (np. `1_0226.txt` istnieje). Wzór w §1 jest pełny, ale położenie względem kafla wynika z tych pivotów.
- Treść `MapEditor.Paint(plObjects)` oraz dokładny wygląd Count=0 / 254 w edytorze.
- Czy ostatnia klatka padającego drzewa (Count) jest pusta (nigdy nie rysowana, §2.1).
- Dokładna zawartość `.rxa` poza doklejonymi sprite'ami interpolacji.
- Wygląd cieni przy `AlphaShadows = False`.
- Czy `fAnimStep` jest inkrementowany w każdym ticku także przy pauzie/replay (w grze: `KM_Game.pas:3102,3191` wywołują `UpdateState`; pauza ją pomija) - efekt: animacje zatrzymują się z grą [Obs, logiczny wniosek].
