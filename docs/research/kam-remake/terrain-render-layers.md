# Rysowanie kafla terenu: warstwy, blending, animacje, światło wody

Źródło: `D:\Projekty\kam_remake_ref\src\render\KM_RenderTerrain.pas` (dalej `RT`), plus odczyty pomocnicze. Ogólny opis światła i animacji: [terrain.md](terrain.md) §4-5, tu tylko to, czego tam brakuje.
Oznaczenia: **[O]** obserwowalne, **[I]** wewnętrzne (kontekst dla design-reviewera).

## 0. Skrót do odtworzenia w jednym shaderze

Kafel (X,Y) składa się z 4 wierzchołków: NW=(X-1,Y-1), SW=(X-1,Y), SE=(X,Y), NE=(X,Y-1). Dane z `LandExt[Y,X]` (NW), `[Y+1,X]` (SW), `[Y+1,X+1]` (SE), `[Y,X+1]` (NE) (`RT:533-536`).

```
c   = tex(BaseLayer.Terrain, rot = BaseLayer.Rotation mod 4)          // alfa=1, brak blendu istotnego
c   = over(c, anim[j] dla j w AnimLayers(baza), z tą samą rotacją)     // §2
for L in 0..LayersCnt-1 (max 3):                                      // §1
    s = tex(Layer[L].Terrain, Layer[L].Rotation)                      // sprite ma alfę maski WYPIEKANĄ
    a = s.a * (BlendingLvl>0 ? lerp_po_rogach(cornerAlpha) : 1)
    c = c*(1-a) + s.rgb*a
c   = overlay (droga/pole/…)                                          // §5
c   = c * (1 + G(L))        // światło, nasycenie do 1.0 (8-bit framebuffer)  [terrain.md §4]
c   = c * (1 - G(-L))       // cień
```

## 1. Warstwy przejść (`DoTilesLayers`, `RT:650-729`)

| Aspekt | Wartość | Źródło |
|---|---|---|
| Kolejność przebiegów | kafle bazowe, animacje, **warstwy**, nakładki, światło, cień. Komentarz: "TileLayers after water, as water with animation is always base layer" | `RT:1251-1261` |
| Kolejność warstw | pętla Y (zewn.), X (wewn.), a w kaflu `L = 0..LayersCnt-1`. Warstwa 0 pod warstwą 1 i 2. Maks. 3 warstwy na kafel | `RT:695-702`, `KM_TerrainTypes.pas:79-80` |
| Blend func | `glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)`, czyli klasyczny alfa-over; nie ma osobnego trybu dla warstw | `RT:692` |
| Ścieżka | zawsze tryb natychmiastowy (`TILE_LAYERS_USE_VBO = False`), bo "we can use blending here" | `RT:122,666-667` |
| Tekstura warstwy | `Layer[L].Terrain` to indeks **wygenerowanego sprite'a** w `rxTiles` (teren bazowy `BASE_TERRAIN[TerKind]` złożony z maską; alfa maski w piksel­ach). Nie jest to surowy kafel terenu | `RT:708-711`, `KM_ResSprites.pas:1758-1775` (generacja poza zakresem) |
| Rotacja warstwy | **niezależna** od kafla bazowego: `GetTileUV(Layer[L].Terrain, Layer[L].Rotation)`. Baza używa `BaseLayer.Rotation mod 4` | `RT:710`, `RT:636` |
| Mapowanie rotacji | `Rot` k bitów: k=1 tekstura obrócona 90° w prawo, k=2 180°, k=3 270° w prawo (wierzchołki 1..4 = NW,SW,SE,NE; tekstura TL,BL,BR,TR). Rot=1: NW<-BL, SW<-BR, SE<-TR, NE<-TL | `RT:233-270` |
| `BlendingLvl` | **jedno pole na kafel** (`Land.BlendingLvl`), wspólne dla wszystkich warstw kafla; domyślnie `(15+1) div 2 = 8`; zakres 0..15 | `KM_Defaults.pas:363-364`, `KM_Terrain.pas:412,529`, `KM_TerrainPainter.pas:1357,1453` |
| `BlendingLvl = 0` | zwykły quad bez koloru wierzchołków; alfa tylko z tekstury (maska wypieczona) | `RT:716-719` |
| `BlendingLvl > 0` | alfa wierzchołkowa: `RenderQuadTextureBlended` | `RT:541-580` |

### Wzór alfy wierzchołkowej [O]

```
blendFactor = 1 - clamp(BlendingLvl / 15, 0, 1)        // RT:545
alfa_rogu   = cornerOwned ? 1.0 : blendFactor           // RT:555-577, glColor4f(1,1,1,alfa)
```
- `Corners` (bajt na warstwę, bity 0..3; `KM_TerrainTypes.pas:64,197-203`): bit 0 = NW, 1 = NE, 2 = SE, 3 = SW (diagram `|0 1|/|3 2|`, `KM_TerrainTypes.pas:14-18`). Rogi "należą" do warstw; jeden róg ma zwykle jedną warstwę (komentarz `:64`).
- Mapowanie rogów na wierzchołki quada: wierzchołek 1 (NW) <- `corners[0]`; 2 (SW) <- `corners[3]`; 3 (SE) <- `corners[2]`; 4 (NE) <- `corners[1]` (`RT:555-577`).
- Alfa interpolowana liniowo (Gouraud) w quadzie rysowanym jako `GL_TRIANGLE_FAN` 1-2-3-4, czyli trójkąty (NW,SW,SE) i (NW,SE,NE), przekątna NW-SE (`RT:709`). **Uwaga** dla shadera: kształt interpolacji zależy od tej przekątnej, a nie od bilinearnej.
- Efektywna alfa piksela = `alfa_tekstury (maska) × interpolowana alfa_rogu`, bo `GL_TEXTURE_ENV_MODE = GL_MODULATE` (`KM_Render.pas:228`). `glColor4f(1,1,1,1)` przywracane po quadzie (`RT:578`).
- Skala: lvl 15 -> nieposiadane rogi alfa 0 (warstwa znika w tych rogach); lvl 8 (domyślny) -> 0,467; lvl 1 -> 0,933; lvl 0 -> brak modyfikacji.
- W trybie `RENDER_3D` (eksperymentalny, `KM_Defaults.pas:203` = False) alfy rogów w ogóle nie ustawia się (`RT:547-552`). Ignorować.

### Osobliwość [I]
`RT:713-714`: `if terInfo.TerKind = tkCustom then Exit;` wychodzi z całej procedury w środku `glBegin` (bez `glEnd`/resetu blendu) i pomija resztę mapy. Warstwy typu custom nie powinny istnieć w normalnych mapach; nie odtwarzać. Wniosek: w nowym silniku warstwa `tkCustom` = pominąć warstwę (unverified, czy kiedykolwiek występuje).

## 2. Animacje (`DoAnimations` `RT:732-799`, `UpdateVBO` `RT:323-373,494-496`)

Są **dwie ścieżki o różnej semantyce**. Wybór: VBO, gdy `VBOSupported and not RENDER_3D and not DO_DEBUG_TER_RENDER` i `AllTilesOnOneAtlas` (`RT:224-230,749,1243`). Na typowym sprzęcie to ścieżka VBO, ale nie ma gwarancji (flaga zależna od sprzętu).

| | Ścieżka immediate | Ścieżka VBO |
|---|---|---|
| Skąd animacja | tylko `Tileset[BaseLayer.Terrain]` (`RT:776`) | najpierw baza; jeśli baza **nie** ma animacji, to pierwsza warstwa (L=0..), której `BASE_TERRAIN[TerKind warstwy]` ma animację; reszta warstw pomijana (`RT:366-372`, `if not Result ... else Exit`) |
| Rotacja | `BaseLayer.Rotation` (`RT:786`) | baza: `BaseLayer.Rotation mod 4`; warstwa: `Layer[L].Rotation mod 4`, ale kafel animacji to animacja **kafla bazowego danego rodzaju terenu** (`BASE_TERRAIN[...]`), nie sprite'a przejścia (`RT:341,366-370`) |
| Dwie animacje naraz | pętla po `tile.Animation.Layers` (J), każda `HasAnim` rysowana osobno, w kolejności J; `RT:780-792` | to samo, każda w osobnym quadzie, kolejność indeksów (`RT:337-360`) |
| Komentarz w kodzie | – | "every tile can have only 1 animation" (`RT:495`), tzn. 1 *źródło* (kafel), ale wiele warstw anim. tego kafla |
| Mgła | `CheckVerticeRenderRev(K,I) > FOG_OF_WAR_ACT` (160) (`RT:778`) | to samo (`RT:494`) |
| Alfa / blend | `glBlendFunc(SRC_ALPHA, ONE_MINUS_SRC_ALPHA)`, `glColor4f(1,1,1,1)`, sprite rysowany całym quadem bez alf wierzchołkowych (`RT:747,789-790`) | ten sam blend (`RT:747`) |

- Klatka: `Anims[(AnimStep div Frames) mod AnimsCnt]`, wartość `-1` (numeracja 1-based); `0` zostaje 0 (`KM_ResTilesetTypes.pas:308-320`). Faza globalna, bez offsetu per kafel.
- Warunek [O]: animacja jest rysowana, gdy kafel (baza, a w VBO także pierwszy rodzaj terenu warstwy) ma `AnimLayers` w `tiles.json`. Flaga `Water` **nie** jest warunkiem animacji; to dane `AnimLayers` (`RT:333,777`).
- Animacja idzie **przed** warstwami przejść (`RT:1255-1257`), więc warstwa (np. piasek z maską) zakrywa animowaną wodę bazową, a nie odwrotnie. Do tego służy komentarz "water with animation is always base layer".
- Rysowanie "po wodzie" ma konsekwencję: animacja nie dostaje alfy rogów ani `BlendingLvl`. Przejścia woda-ląd to osobne sprite'y z wbudowanym brzegiem (por. terrain.md §5).
- Teren animacji w sprite'ach: czy animowane sprite'y mają przezroczyste piksele (druga warstwa wodospadów) wynika z danych `rxTiles`, nie z kodu. Unverified.

## 3. Światło wody [O]

- Flaga: `fTileset[Land^[Y,X].BaseLayer.Terrain].Water` w `UpdateLighting(X,Y)` (`KM_Terrain.pas:4566`). Czyli **kafel bazowy** kafla (X,Y), którego NW jest tym wierzchołkiem; warstwy przejść i animacje nie mają wpływu. Pole `Water` wczytywane z `tiles.json` klucz `Water` (`KM_ResTileset.pas:791`, zapis `:716`). Wierzchołek na prawo i w dół (X+1,Y) ma więc własną flagę z kafla (X+1,Y). Brzeg mapy (X/Y = 1 lub Map) zawsze `Light = -1`, bez względu na wodę (`KM_Terrain.pas:4557-4558`).
- Formuła: najpierw `sLight = clamp((H[Y,X] - (H[Y+1,X] + H[Y,X-1])/2)/22, -1, 1)`; dla wody `Light = clamp(sLight*WATER_LIGHT_MULTIPLIER + 0.1, -1, 1)` (`KM_Terrain.pas:4564-4569`). `WATER_LIGHT_MULTIPLIER = 1.3` (`KM_Defaults.pas:19,206`; w panelu debug zmienialny, `KM_FormMain.pas:1720`).
- `RenderLight := Light` (kopia, `KM_Terrain.pas:4575`). Renderer czyta tylko `RenderLight` (`RT:295-296,954-964`). Skutek: woda płaska (sLight=0) ma Light=+0,1 -> lekko rozjaśniona (G(0,1)≈ index 25 → 10,5 / 255 ≈ +4% jasności) [wartość pochodna z gradientu `RT:148`].
- Użycie: współrzędna tekstury `glTexCoord1f(RenderLight)` w przebiegu światła, `-RenderLight` w cieniu (`RT:954-964,1025-1035`). Światło idzie **po** nakładkach, więc oświetla też drogi i pola (`RT:1258-1259`).

## 4. Filtrowanie tekstur [O/I]

| Tekstura | Filtr | Mipmapy | Wrap | Źródło |
|---|---|---|---|---|
| Atlasy `rxTiles` (teren, warstwy, animacje) | **GL_NEAREST** (min i mag) | brak (`GL_TEXTURE_MAX_LEVEL = 0`) | `GL_CLAMP` | `KM_ResSprites.pas:1589-1593` (`ftLinear` tylko gdy `LINEAR_FILTER_SPRITES` i `fRT in [rxTrees, rxHouses, rxUnits]`, tiles nie wchodzą), `KM_Render.pas:13,233-240` |
| Gradient światła `fTextG` 256x1 | NEAREST | brak | `GL_CLAMP` | `RT:150` |
| `fTextB` 4x1 (ostre czarne/białe, używana przez mgłę) | NEAREST | brak | `GL_CLAMP` | `RT:152-157` |

Komentarz w kodzie: "Use nearest filter to keep original KaM grainy look" (`KM_Render.pas:233`). Tryb tekstury `GL_MODULATE` (`KM_Render.pas:228`), więc kolor wierzchołka mnoży teksturę.
Konsekwencja dla shadera: światło ma 256 poziomów (NEAREST na tekstury 256x1), a interpolowana wartość `Light` jest kwantyzowana per piksel.

## 5. Inne rzeczy zmieniające wygląd kafla (tylko lista)

| Element | Gdzie | Uwagi |
|---|---|---|
| Nakładki kafla (droga, pola, itp.) | `RenderTileOverlay` `RT:803-840`, `DoOverlays` `:843-861` | widoczne tylko gdy `mlOverlays` w `VisibleLayers`; droga: wybór kafla i rotacji z 16-elementowej tablicy sąsiedztwa `RT:808-812`; inne nakładki `TILE_OVERLAY_IDS[...]`, rot 0 |
| Pola (kukurydza/winnica) w edytorze | `RT:817-821` | tylko MapEd |
| Dig/Road jako nakładki | `RT:823-839` | `TileOverlay` (`toRoad`, inne `<> toNone`) |
| Płoty | `RenderFences` `RT:864-887`, `RenderFence` `:1341` | strony N/E/W/S wg bitów 1,2,4,8 |
| Znaczniki planów gracza (pola, obrys domu) | `RenderPlayerPlans` `RT:891-902`, `RenderMarkup` `:1412` | rysowane na wierzchu mgły |
| Podświetlenie edytora | `DoRenderTile` `RT:1278-1308` | kolor `DoHighlight`, w ścieżce blendowanej ignorowany (`:1301`) |
| Mgła wojny | `RenderFOW` `RT:1052-1128` | poza zakresem; progi: kafel rysowany gdy `> FOG_OF_WAR_MIN=80`, animacja gdy `> FOG_OF_WAR_ACT=160` (`KM_Defaults.pas:531-532`, `RT:273-278`) |
| Wysokość (przesunięcie Y quada) | `RT:533-536`, `CELL_HEIGHT_DIV` | por. terrain.md §4; Z wierzchołków = `tY-1` (stałe dla kafla) |

## Pytania otwarte
- Czy sprite'y animacji wody w `rxTiles` mają kanał alfa z przezroczystością (wodospady, mosty)? Wynika z danych, nie z kodu.
- Reprezentacja `Corners` w pliku mapy i jak Painter go ustawia/obraca względem `Rotation` (poza zakresem: KM_TerrainPainter).
- Czy test głębokości w 2D (Z=`tY-1`) wpływa na kolejność przy dużych różnicach wysokości; nie sprawdzano.
- Ścieżka immediate vs VBO daje różny wynik animacji na kaflach z warstwą wodną, ale bazą bez animacji; trzeba zdecydować, którą odtwarzamy (zalecenie: VBO, domyślna na PC; unverified, nie sprawdzano `DoUseVBO` w praktyce).
