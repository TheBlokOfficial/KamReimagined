# Pasek HP jednostki i podpowiedź „Owner” (UI walki, C11b)

Kopia `D:\Projekty\kam_remake_ref` (`c24539f`). Skróty: `GU` = `src/gui/pages_game/KM_GUIGameUnit.pas`, `GH` = `.../KM_GUIGameHouse.pas`, `HAND` = `src/hands/KM_Hand.pas`, `SP` = `src/hands/KM_HandSpectator.pas`, `PB` = `src/controls/KM_ControlsProgressBar.pas`, `RUI` = `src/render/KM_RenderUI.pas`, `TID` = `KM_TextIDs.inc`. Żaden wpis `Changelog.txt` po r16397 nie dotyka tych ustaleń (grep „health/hit points/HP”: tylko wpisy historyczne, linie 406, 2233, 2332).

## Wniosek główny

**Remake nie ma paska HP jednostki** (ani w świecie, ani w panelu). Pasek w panelu jednostki/oddziału to **Condition** (głód/wytrzymałość), nie HP. Pasek HP istnieje tylko dla **domu**. Podpowiedź „Owner: %s” nie jest podpowiedzią przy kursorze w świecie: to hint **ikony flagi w panelu** zaznaczonego obiektu, a wrogich obiektów w grze zwykłej nie da się zaznaczyć.

## (1) Pasek HP jednostki w świecie

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Rysowanie paska HP/zdrowia nad jednostką | **brak**. `KM_RenderPool.pas` i cały `src/render/` nie zawierają `Health`/`HitPoints`/`Condition`/`Hunger`; jedyne użycia `WritePercentBar` to `TKMPercentBar` (`PB:191`) | Observable | grep `src/render/`; `RUI:52,366`; `PB:191` |
| Odczyty HP jednostki poza symulacją | tylko skrypty (`CurrentHitPoints`, `KM_ScriptingStates.pas:5368`) i AI; **żaden kod GUI** nie czyta `CurrentHitPoints` | Observable | grep `HitPoints` w `src/`; `KM_Units.pas:176` |
| Podświetlenie w świecie | `gMySpectator.HighlightEntity` / `HighlightDebug*` koloruje sprite jednostki; ustawiane tylko z formularzy debug i `SelectNHighlightEntityByUID` (cyjan), nie z HP ani najechania | Internal | `KM_RenderPool.pas:370-406`; `KM_InterfaceGamePlay.pas:1873-1882` |
| Skutek dla gracza | stan HP oddziału widać tylko pośrednio (liczba członków, `Label_Army_MembersCount`); regeneracja HP (`HITPOINT_RESTORE_PACE`) niewidoczna | Observable | `KM_Units.pas:2306-2312`; `GU:145` |

Odpowiedź na „kiedy / wymiary / kolory / przesunięcie / zaokrąglenie” dla paska nad jednostką: **nie dotyczy, brak funkcji**. Ewentualny pasek w C11b byłby **odstępstwem widocznym dla gracza** (propozycja do `deviations.md`, decyzja użytkownika).

## (2) Pasek w panelu jednostki/oddziału i pasek domu

Układ panelu jednostki jest już w [gui-unit-panel.md](gui-unit-panel.md); tu tylko to, co dotyczy pasków.

| Pasek | Pozycja i rozmiar (względem panelu) | Wartość | Podpis | Źródło |
|---|---|---|---|---|
| `ConditionBar_Unit` (jednostka i oddział, **Condition, nie HP**) | `(65,55)`, 116×15; z przyciskiem zwolnienia `Left=97`, szer. 84 | `Condition / UNIT_MAX_CONDITION` (2700), przycięte do 0..1 | brak (`Caption` pusty); etykieta nad nim `TX_UNIT_CONDITION` = „Condition” / „Wytrzymałość” (id 157), `Label_UnitCondition` `(65,40)` 116×30, `fntGrey`, wyśrodkowana | `GU:112-113,189-198,218`; `TID:171`; libx eng:156, pol:156 |
| `HealthBar_House` (**dom, HP**) | `(120,50)`, 55×15 w `Panel_House` | `GetHealth / MaxHealth` | `Caption` = `round(GetHealth) + '/' + MaxHealth`, np. „250/550”; pokazany także przy pytaniu o rozbiórkę i w budowie | `GH:209,615-616,630,651` |
| `ConditionBar_Unit` w oddziale | ten sam panel: `Show_Common(W)` dla `W = Sender.SelectedUnit`, więc pasek pokazuje Condition **zaznaczonego członka**, nie średnią oddziału | Observable | `GU:297-300` |

Wygląd `TKMPercentBar` (wspólny dla obu): domyślny `fMainColor = icBarColorGreen = $FF00AA26`, `fAddColor = icBarColorBlue = $FFBBAA00` (`PB:172-173`, `KM_Defaults.pas:1019-1020`); rama `WriteBevel`, wypełnienie `barW = Round((w-2)*pos)+2` (min. 2 px), cień półprzezroczysty 0.5 u góry i z lewej (`RUI:366-413`). **Kolor stały zielony, bez progów** (czerwień przy niskim HP nie istnieje). Tekst paska: czcionka domyślna `fntMini`, kolor `$FFFFFFFF`, wyśrodkowany, z czarnym cieniem przesuniętym o (+1,+1): cień `(AbsLeft+2, AbsTop+Height div 2+TextYOffset-4)`, tekst `(AbsLeft+1, ... -5)`, szerokość `Width-4` (`PB:106-112,123-140`). Szczegóły rysowania: [gui-widgets.md](gui-widgets.md) §1.5. Wszystko **Observable**.

## (3) Podpowiedź „Owner”

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Co to jest | `Image_PlayerFlag.Hint` (animowana flaga 20×13 w `(0,19)` panelu jednostki; w panelu domu `(0,17)`), ustawiany w `Show_Common` / odświeżeniu domu | Observable | `GU:103,207-208`; `GH:185,604-605` |
| Kiedy się pokazuje | zwykły hint kontrolki GUI (`hkStatic`, pasek przy dolnej krawędzi okna, bez opóźnienia, biały `fntOutline` na tle alfa 0.5) po najechaniu **na ikonę flagi w panelu**; **nie** po najechaniu na jednostkę/dom w świecie. Wygląd i pozycję hintu opisuje [gui-widgets.md](gui-widgets.md) §1.7 | Observable | `GU:208`; gui-widgets.md §1.7 |
| Wymóg zaznaczenia | panel istnieje tylko dla zaznaczonego obiektu. W grze zwykłej zaznaczyć można własne i **sojusznicze** obiekty z `AllowAllyToSelect`; wróg → `aNewSelected := nil` (zaznaczenie bez zmiany). Wyjątek: tryby `gmMultiSpectate`, `gmMapEd`, `gmReplaySingle`, `gmReplayMulti` (wyjście z funkcji, zaznaczyć można wszystko) oraz flaga debug `DBG_ALLOW_SELECT_ALL`. Szczegóły: [gui-selection-orders.md](gui-selection-orders.md) | Observable | `SP:247-264` |
| Tekst | `TX_PLAYER_FLAG_HINT` = **1113**: eng „Owner: %s”, pol „Właściciel: %s” (`Format` z jednym `%s`) | Observable | `TID:1272`; libx eng:1063, pol:1044; gui-texts.md |
| Kolor tekstu | brak kolorowania: zwykły `Format`, bez `WrapColor` (kolor flagi użyty tylko dla ikony przez `FlagColor`). `GetOwnerNameColored` istnieje, ale ten hint go nie używa | Observable | `GU:208,216`; `HAND:1746-1755` |
| Źródło nazwy | `gHands[owner].OwnerName` **bez argumentów**, czyli `aNumberedAIs = True`, `aLocalized = True` (nie `GetOwnerName`, które numeruje AI tylko w grze wieloosobowej) | Observable | `GU:208`; `HAND:147,1686-1689` |

Kolejność wyboru nazwy w `GetHandOwnerName` (`HAND:1692-1737`), pierwszy pasujący warunek wygrywa:

| # | Warunek | Wynik | Źródło |
|---|---|---|---|
| 1 | `fOwnerNickname <> ''` i ręka ludzka (MP) | nick gracza | `HAND:1704-1706` |
| 2 | tryb `gmSingle`, `gmCampaign`, `gmMapEd`, `gmReplaySingle` i misja ma tekst o indeksie `100 + id_ręki` w `<misja>.<loc>.libx` (`HANDS_NAMES_OFFSET = 100`) | AI: sam ten tekst; człowiek: „You (tekst)” (`TX_PLAYER_YOU` = 272, eng „You”, pol „Ty”) | `HAND:1710-1719`; `KM_ResTexts.pas:42,249-258`; libx 272 |
| 3 | człowiek | „You” / „Ty” | `HAND:1722-1724` |
| 4 | AI zaawansowana (`NewAI`), numerowana | `TX_ADVANCED_AI_PLAYER_SHORT_X` = 1218: „Advanced AI %d” / „Lepsza SI %d”, `%d = id_ręki + 1` | `HAND:1725-1728`; `TID:1432`; libx eng:1165, pol:1146 |
| 5 | AI klasyczna, numerowana | `TX_CLASSIC_AI_PLAYER_SHORT_X` = 1217: „Classic AI %d” / „Klasyczna SI %d” | `HAND:1731-1733`; `TID:1431`; libx eng:1164, pol:1145 |
| 6 | (tylko `aNumberedAIs = False`, nieużywane przez ten hint) | „Advanced AI”(1180) / „Classic AI”(1181) | `HAND:1730,1735`; `TID:1426-1427` |

Fallback języka tekstu misji: locale > zastępczy > angielski (`KM_ResTexts.pas:261`). Brak ręki o danym indeksie w tekstach misji → wpada do kroków 3-5. Lokalizacja wpisu `TX_*` w libx jest opisana w [gui-texts.md](gui-texts.md) (wiersz 128).

## Dla C11b (inferencje)

- **Inference:** wierność oryginałowi = nie rysować paska HP nad jednostką i nie dodawać hintu „Owner” przy kursorze w świecie; hint już istnieje w panelu (flaga), wystarczy `TX_PLAYER_FLAG_HINT` z nazwą wg tabeli (3).
- **Inference:** w grze zwykłej panel wroga się nie pojawia, więc „Owner” dla obcej jednostki dotyczy tylko sojuszników i replay/obserwatora; AI w kampanii/SP ma nazwę z `<misja>.<loc>.libx` (indeks 100+) albo „Classic AI N” / „Advanced AI N” z N = id_ręki + 1.
- Pasek HP nad jednostką lub podpowiedź przy kursorze to nowa treść UI poza oryginałem; wymaga wpisu w `docs/design/deviations.md` i decyzji użytkownika.

## Niezweryfikowane

- `TextYOffset` paska (stała w klasie bazowej, nie czytana) - wpływa tylko na pionowe położenie podpisu o kilka px.
- Czy `TKMImage` jest domyślnie `Hitable` (hint flagi musi działać, więc zakładamy tak; nie czytano `KM_ControlsBase.pas`).
- Zawartość `<misja>.libx` oryginalnych kampanii (czy w ogóle zawierają wpisy 100+).
