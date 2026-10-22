# Teksty UI i nazwy jednostek (KaM Remake r16397)

Źródła (skróty): **RT** = `src/res/KM_ResTexts.pas`, **RL** = `src/res/KM_ResLocales.pas`, **RU** = `src/res/KM_ResUnits.pas`, **TID** = `KM_TextIDs.inc` (korzeń repo Remake'a), **G** = `src/gui/pages_game/KM_GUIGameUnit.pas`, **IGP** = `src/gui/KM_InterfaceGamePlay.pas`, **RK** = `src/res/KM_ResKeys.pas`. Instalacja: `D:\Gry\KaM Remake Beta r16397\data\` (skrót **INST**). Kopia referencyjna `c24539f`, wzorzec zachowania r16397.

**Changelog po r16397** (`Changelog.txt:17-21`, sekcja `KaM Remake Beta r_____`): trzy wpisy (teren z dynamic script, replay bez AI, zwierzęta na przekątnych). Żaden nie dotyczy tekstów, libx ani lokalizacji; wszystkie ustalenia dotyczą r16397 bez zastrzeżeń.

Pliki tekstowe czytałem jako tekst (narzędzia Read/Grep), więc zawartość `text.pol.libx` i `text.eng.libx` jest zweryfikowana; bajty (BOM) nie.

## Q1 Format `.libx`

| Aspekt | Ustalenie | Znacznik | Źródło |
|---|---|---|---|
| Linia | `<id>:<tekst>`; `id` = liczba dziesiętna przed **pierwszym** `:` (przed konwersją `TrimLeft`, więc spacje wiodące przed id są dozwolone); tekst = wszystko po pierwszym `:` bez przycinania | Internal | RT:138-141, 165-170 |
| Linia bez `:` lub z nienumerycznym id | pomijana po cichu. **Nie ma składni komentarza** (linia bez `:` jest po prostu ignorowana). Plik instalacji nie zawiera takich linii poza treścią (nie weryfikowano wyczerpująco) | Internal | RT:90, 166-168 |
| Końce linii | CR, LF lub CRLF; puste linie pomijane | Internal | RT:93-116 |
| Kolejność id | dowolna; **późniejsza linia z tym samym id nadpisuje wcześniejszą**. Wpis w pliku instalacji: id rosną bez dziur na początku (`id = numer linii − 1`, np. `pol:73:72:Żołdak`), ale pliki mają różną liczbę wpisów (pol 1526, eng 1551) | Internal | RT:184; INST `text.pol.libx`, `text.eng.libx` (grep `^[0-9]+:`) |
| Rozmiar tablicy | `topId+1` wpisów; `Assert(topId <= 2048)`. Główny plik UI jest ładowany z `aFullScan=False`: `topId` = id **ostatniej** linii liczbowej (skan od końca, `Break` na pierwszej), więc plik musi mieć najwyższe id na końcu; id wyższe niż ostatnie dałoby zapis poza tablicą. `aFullScan=True` (eksport, mapy) bierze `Max` ze wszystkich | Internal | RT:136-159, `KM_Resource.pas:215`; `Changelog.txt:162, 519` |
| Pusty tekst | równoważny brakowi tekstu (fallback do następnej lokalizacji) | **Observable** | RT:243, 269-290 |
| Escape | `\n` (bez rozróżniania wielkości liter) → koniec linii; `\\` → `\`. W pol: 3 wpisy używają `\n` (id 1235, 1387, 1424, menu/dialogi, nie panel jednostki). Kolejność: najpierw `\n`, potem `\\` | Internal | RT:171-182; INST `text.pol.libx:1163,1315,1352` |
| `\|` | loader **nie** przetwarza `\|`; znak zostaje w tekście i jest łamaniem linii w kontrolkach (nazwa panelu, `Select\|group`, hinty `tytuł\|opis`). Tłumaczenie tekstów z `\|` w kontrolkach: wniosek z użycia w TID i `TX_ARMY_JOIN_SELECT` = „Select\|group” (dwie linie, wg gui-unit-panel.md:76), kod kontrolek nieczytany | **Observable** (wniosek) | RT:171-183; TID:180 |
| `%s` / `%d` | formaty Pascala (`Format`), np. `1113:Właściciel: %s`; nie ma osobnej składni | Internal | TID:1272; G:208 |
| Znaczniki `<$id>` / `<%id>` | tylko w tekstach misji (`<$>` z libx misji, `<%>` z `gResTexts`); panel jednostki z tego nie korzysta | Internal | RT:333-366 |
| Kodowanie | **UTF-8 z BOM (wniosek)**. Czytnik: `ReadTextU(plik, FontCodepage)`; Delphi: kodowanie domyślne = codepage lokalizacji, ale BOM w pliku ma pierwszeństwo; FPC: BOM UTF-8 → UTF-8, inaczej konwersja z `cp<N>`. Dowód: `text.chn.libx` ma w `locales.txt` codepage 1252 (nie koduje chińskiego), a zawiera `72:民兵`; `text.rus.libx` (cp1251), `text.cze.libx` (cp1250), `text.pol.libx` (cp1250) wyświetlają się poprawnie jako UTF-8. Obecności BOM nie da się sprawdzić narzędziem (rg usuwa BOM), więc nasz loader: zdjąć BOM jeśli jest, dekodować jako UTF-8 | Internal | `KM_FileIO.pas:102-152`; RT:130-131; INST `locales.txt:6,20` |
| Typ id | `Word`, nie ujemne | Internal | RT:32 |

### Pliki libx

| Plik | Zawartość | Ładowany | Źródło |
|---|---|---|---|
| `data/text/text.<kod>.libx` | **cały tekst UI gry** (nazwy, hinty, zadania, menu, klawisze); jeden plik na lokalizację, wszystkie lokalizacje z `locales.txt` ładowane naraz | start gry | `KM_Resource.pas:212-215`; RT:319-327 |
| `data/locales.txt` | lista lokalizacji (Q2); **nie** w `data/text/` | start gry | `KM_Resource.pas:212` |
| `<mapa>.<kod>.libx` obok `.dat` mapy | opisy i teksty misji (`SmallDescLIBX`, `BigDescLIBX`) | wczytanie mapy | `KM_Maps.pas:1161` |
| `text.<kod>.libx` w katalogu kampanii | teksty kampanii; id 200 = nazwa misji (`MISSION_NAME_LIBX_ID`) | kampania | `KM_Campaigns.pas:546`; RT:19 |

INST `data/text/` zawiera 28 plików `text.<kod>.libx`: bel, bul, chn, cze, dut, eng, est, fin, fre, ger, hun, ita, jpn, kor, lit, nor, pol, ptb, rom, rus, slv, spa, srb, svk, swe, tur, ukr oraz **vie**. `vie` **nie ma wpisu w `locales.txt`** (27 kodów), więc Remake go nie ładuje (**Observable**: wietnamski niedostępny; wniosek z pętli `for I := 0 to gResLocales.Count - 1`, RT:325). Kody lokalizacji są 3-literowe, małe litery.

Kod lokalizacji dla codepage'u jest brany z nazwy pliku: `Copy(FilePath, Length-7, 3)` (RT:130), co zakłada `text.<3 litery>.libx`; kod spoza `locales.txt` rzuca wyjątek (`RL:160`). **Internal.**

## Q2 Lokalizacje

### `locales.txt` (INST `data/locales.txt`, RL:80-116)

Linia CSV, 7 pól rozdzielonych `,`: `Code, Title, Codepage, FullFonts, FlagSpriteID, FallbackLocale, TranslatorCredit` (ostatnie pole bierze resztę linii, więc może zawierać przecinki). Linie krótsze niż 3 znaki i zaczynające się od `//` pomijane; pola obcinane `Trim`; linia z brakującym separatorem pomijana. Kodowanie pliku: `TStringList.LoadFromFile` (Delphi, BOM/ANSI), nie dotyczy nas poza znakami spoza ASCII w polu kredytów. **Internal.**

Wiersz polski (INST `locales.txt:20`): `pol, Polish, 1250, 0, 47, , Przemysław Pietras & Tiank`: kod `pol`, codepage 1250, bez pełnych czcionek, sprite flagi 47, brak lokalizacji zapasowej. Angielski: `eng, English, 1252, 0, 45` (linia 9). **Observable:** lista wyboru języka i flagi (sprite `FlagSpriteID`, pole z ikonami flag w `rxGui`? atlas nie sprawdzany).

| Lokalizacja | Zapasowa (kolumna 6) | `NeedsFullFonts` |
|---|---|---|
| `cze` | `svk` | 0 |
| `svk` | `cze` | 0 |
| `chn`, `jpn`, `kor` | brak | **1** |
| pozostałe 21 | brak | 0 |

### Wybór i kolejność zapasowa

| Krok | Zachowanie | Znacznik | Źródło |
|---|---|---|---|
| Domyślna lokalizacja | stała `DEFAULT_LOCALE = 'eng'` | **Observable** (domyślny język Remake'a = angielski) | `KM_Defaults.pas:10`; RL:63 |
| Wybór użytkownika | `TKMResLocales.Create(plik, kod)`; kod nieznany -> `eng`. Zapisany w ustawieniach gry (`Locale`, domyślnie `eng`) | Internal / **Observable** | RL:68-77; `KM_GameSettings.pas:428` |
| Kolejność przy braku tekstu | **wybrana -> zapasowa wybranej (tylko cze<->svk) -> eng**. Tekst pusty lub id poza tablicą = brak | **Observable** | RT:261-291 |
| Brak wszędzie | tekst `~~~String <id> out of range!~~~` | **Observable** (widoczny błąd) | RT:289-290 |
| `ForceDefaultLocale` | gdy ustawione, angielski nadpisuje wynik nawet jeśli wybrana ma tekst (używane m.in. do ujednolicenia treści w MP; tu nie śledzone) | Internal | RT:281-288 |
| Zmiana języka w grze | `LoadLocaleResources(kod)` wczytuje wszystko od nowa, w tym dźwięki; zapis gry nosi własne kopie tekstów misji | Internal | `KM_Resource.pas:206-218`; RT:375-444 |
| Pokrycie tekstów w pol | pol ma 1526 wpisów, eng 1551: **25 id brakuje w pol i wypada na angielski**. Wszystkie id potrzebne panelowi (Q4) są w pol; weryfikowane grepem każdego id | **Observable** | INST `text.pol.libx`, `text.eng.libx` |
| Sprzężenie z czcionką | **brak w czasie działania**: czcionki to `.fntx` z indeksami UTF-16, codepage użyty tylko do dekodowania pliku ze starym kodowaniem i do doboru zestawu `.fnt` w Collatorze; `NeedsFullFonts` wybiera pełny (`fllFull`) lub minimalny zestaw czcionek dla chn/jpn/kor | Internal | `gui-fonts.md:14`; `KM_Resource.pas:221-233` |

**Implikacja dla nas (wniosek):** wystarczy czytać `text.<kod>.libx` jako UTF-8, zestawić warstwy `wybrana -> zapasowa -> eng` na poziomie id, i trzymać domyślny język jako ustawienie (Remake: eng; brief: pol).

## Q3 Nazwy i opisy jednostek, portret

Wszystkie funkcje w RU. `ID` = `UNIT_TYPE_TO_ID[typ]` (RU:159-165). Przejście enum -> ID: obywatele 0-13, wojownicy 14-27, zwierzęta 30-37 (28-29 pominięte, oblężnicze wykomentowane).

| Wartość | Wzór | Źródło |
|---|---|---|
| Nazwa (`GUIName`) | `gResTexts[58 + ID]` (`TX_UNITS_NAMES__29 = 58`) dla ID 0-27; zwierzęta mają osobne id: wilk 698, ryba 699, wąż wodny 700, rozgwiazda 701, krab 702, kwiat wodny 703, liść wodny 704, kaczka 705; `utAny` -> `TX_UNITS_ALL` = 1060 („Wszystkie”), `utNone` -> stały tekst `N/A` | RU:482-509; TID:61, 91-98, 1250 |
| Opis (`Description`) | `gResTexts[88 + ID]` (`TX_UNITS_DESCRIPTIONS__13 = 88`), tylko jeśli typ ważny i nie zwierzę, inaczej `N/A`. **Opisy istnieją tylko dla obywateli (88-101)**; dla wojownika wzór trafia w id 102+ (`TX_MENU_TAB_HINT_BUILD`...), czyli śmieci. Panel pokazuje opis tylko cywila, więc nie wychodzi to na jaw | RU:512-518; TID:100-115; G:285 |
| Portret („zwój”, `GUIScroll`) | `rxGui` **521 + ID** dla każdego ważnego typu (obywatel, wojownik, zwierzę); dla `utNone/utAny` 0 | RU:399-405 |
| Ikona przycisku (`GUIIcon`) | `rxGui`: obywatel `141+ID`; koszarowy wojownik (Milicja..Rycerz) `47+ID`; pozostali wojownicy `55+ID`; Barbarzyńca stałe 70 | RU:381-396 |

Pola tekstowe (angielski -> polski z INST `text.pol.libx`, wiersz = id+1):

| Typ | `UNIT_TYPE_TO_ID` | Portret rxGui | Id nazwy | Pol | Id opisu | Opis (pol, początek) |
|---|---|---|---|---|---|---|
| utSerf | 0 | 521 | 58 | Pomocnik | 88 | „Pomocnik zaopatruje Twoje budynki…” |
| utWoodcutter | 1 | 522 | 59 | Drwal | 89 | tak |
| utMiner | 2 | 523 | 60 | Górnik | 90 | tak |
| utAnimalBreeder | 3 | 524 | 61 | Hodowca | 91 | tak |
| utFarmer | 4 | 525 | 62 | Chłop | 92 | tak |
| utCarpenter | 5 | 526 | 63 | Cieśla | 93 | tak |
| utBaker | 6 | 527 | 64 | Młynarz/Piekarz | 94 | tak |
| utButcher | 7 | 528 | 65 | Rzeźnik/Garbarz | 95 | tak |
| utFisher | 8 | 529 | 66 | Rybak | 96 | tak |
| utBuilder | 9 | 530 | 67 | Budowniczy | 97 | tak |
| utStonemason | 10 | 531 | 68 | Kamieniarz | 98 | tak |
| utSmith | 11 | 532 | 69 | Kowal | 99 | tak |
| utMetallurgist | 12 | 533 | 70 | Hutnik | 100 | tak |
| utRecruit | 13 | 534 | 71 | Rekrut | 101 | tak |
| utMilitia | 14 | 535 | 72 | Żołdak | (102 = nie opis) | — |
| utAxeFighter | 15 | 536 | 73 | Topornik | — | — |
| utSwordFighter | 16 | 537 | 74 | Piechur z mieczem | — | — |
| utBowman | 17 | 538 | 75 | Łucznik | — | — |
| utCrossbowman | 18 | 539 | 76 | Kusznik | — | — |
| utLanceCarrier | 19 | 540 | 77 | Piechur z lancą | — | — |
| utPikeman | 20 | 541 | 78 | Pikinier | — | — |
| utScout | 21 | 542 | 79 | Lekka jazda | — | — |
| utKnight | 22 | 543 | 80 | Ciężka jazda | — | — |
| utBarbarian | 23 | 544 | 81 | Barbarzyńca | — | — |
| utRebel | 24 | 545 | 82 | Rebeliant | — | — |
| utRogue | 25 | 546 | 83 | Pachołek | — | — |
| utWarrior | 26 | 547 | 84 | Wojownik | — | — |
| utVagabond | 27 | 548 | 85 | Włóczęga | — | — |

- **Observable:** nazwy i opisy wyżej, w pol; „Młynarz/Piekarz” i „Rzeźnik/Garbarz” to jedna nazwa dla typu (wzór: jeden typ, dwa budynki).
- Kolejność enuma `TKMUnitType`: `utNone, utAny, utSerf, utWoodcutter, utMiner, utAnimalBreeder, utFarmer, utCarpenter, utBaker, utButcher, utFisher, utBuilder, utStonemason, utSmith, utMetallurgist, utRecruit, utMilitia, utAxeFighter, utSwordFighter, utBowman, utCrossbowman, utLanceCarrier, utPikeman, utScout, utKnight, utBarbarian, utRebel, utRogue, utWarrior, utVagabond, zwierzęta` (`KM_Defaults.pas:616-628`); `UNIT_TYPE_TO_ID` przyporządkowuje kolejne wartości bez dziur; TPR 24-27, bo oblężnicze (28-29) są wykomentowane.
- **Internal:** ID typu = indeks z oryginalnego `unit.dat` (`UNIT_OLD_ID_TO_TYPE`, `UNIT_ID_TO_TYPE`, RU:128-157 dla skryptów misji); nie plik tekstowy mapuje typ na wiersz, tylko stały offset.
- **Wniosek:** nasze enumy typów mają własną numerację (nie pokrywa się z `UNIT_TYPE_TO_ID`); mapowanie typ -> id nazwy to `58 + UNIT_TYPE_TO_ID`, portret `521 + UNIT_TYPE_TO_ID`.

## Q4 Teksty panelu jednostki i oddziału

Wszystkie z G (`TX_*`), chyba że zaznaczono; numer z TID, tekst pol z INST `text.pol.libx`, tekst eng (przy braku w pol) z `text.eng.libx`.

### Elementy wspólne

| Element | `TX_` | Id | Pol | Eng | Źródło |
|---|---|---|---|---|---|
| Nazwa jednostki (`Label_UnitName`) | `58 + UNIT_TYPE_TO_ID` | 58-85 | Q3 | Q3 | G:214; RU:496 |
| Etykieta paska kondycji | `TX_UNIT_CONDITION` | 157 | Wytrzymałość | Condition | G:112; TID:171 |
| Hint flagi gracza (`%s` = nazwa właściciela) | `TX_PLAYER_FLAG_HINT` | 1113 | Właściciel: %s | Owner: %s | G:208; TID:1272 |
| Hint zwoju (centruj kamerę) | `TX_UNIT_SCROLL_HINT` | 1186 | Idź do zaznaczonej jednostki | Go to selected unit | G:107; TID:1384 |
| Opis cywila | `88 + UNIT_TYPE_TO_ID` (0-13) | 88-101 | Q3 | | G:285; RU:515 |

### Aktywność (`Label_UnitTask`)

Zadanie cywila: tabela `TASK_TEXT` (`KM_Units.pas:2279-2303`), brak zadania -> `TX_UNIT_TASK_IDLE`. Wojownik: `GetWarriorActivityText` (`KM_UnitWarrior.pas:549-574`, kolejność w gui-unit-panel.md:158).

| `TX_UNIT_TASK_*` | Id | Pol | Eng |
|---|---|---|---|
| `DELVERING` | 182 | Dostarcza towary | Delivering |
| `ROAD` | 183 | Buduje drogę | Constructing road |
| `FIELD` | 184 | Orze pole | Digging field |
| `WINEFIELD` | 185 | Konstruuje winnice | Constructing winefield |
| `HOUSE_SITE` | 186 | Wyrównuje teren pod budynek | Flattening house site |
| `HOUSE` | 187 | Buduje budynek | Constructing house |
| `REPAIRING` | 188 | Naprawia budynek | Repairing house |
| `HOME` | 189 | Idzie do domu | Going home |
| `INN` | 190 | Idzie do gospody | Going to the inn |
| `ATTACKING_HOUSE` | 191 | Atakuje budynek | Attacking house |
| `FIRING` | 192 | Strzela | Firing |
| `FIGHTING` | 193 | Walczy | Fighting |
| `STORM_ATTACK` | 194 | Szturmuje | Storm attack |
| `ATTACKING` | 195 | Atakuje | Attacking |
| `MOVING` | 196 | Idzie | Moving |
| `IDLE` | 197 | Odpoczywa | Idle |
| `STONE` | 198 | Wydobywa kamień | Mining stone |
| `SOW_CORN` | 199 | Sieje zboże | Sowing corn |
| `CUTTING_CORN` | 200 | Zbiera zboże | Harvesting corn |
| `GRAPES` | 201 | Zbiera winogrona | Harvesting grapes |
| `FISHING` | 202 | Łowi ryby | Fishing |
| `CUT_TREE` | 203 | Ścina drzewa | Cutting tree |
| `PLANT_TREE` | 204 | Sadzi drzewa | Planting tree |
| `DISMISS` | 1139 | Zwolniony | Retiring |

Dla oddziału potrzebne: 191-197 (`ATTACKING_HOUSE`, `FIRING`, `FIGHTING`, `STORM_ATTACK`, `ATTACKING`, `MOVING`, `IDLE`); dla cywila 182-190, 198-204, 1139. TID:198-220, 620.

### Przyciski armii (hinty; wszystkie id w pol obecne)

| Przycisk | `TX_` | Id | Pol | Eng | Źródło |
|---|---|---|---|---|---|
| Stop | `TX_TROOP_HALT_HINT` | 622 | Zatrzymaj oddział i formuj szyk | Halt troop | G:397; TID:925 |
| Obrót w lewo | `TX_ARMY_ROTATE_CCW_HINT` | 158 | Obróć oddział w lewo | Turn troop left\|Click RMB or press Alt to turn 90 degrees, press Shift to turn 180 degrees | G:401; TID:172 |
| Obrót w prawo | `TX_ARMY_ROTATE_CW_HINT` | 159 | Obróć oddział w prawo | j.w. (right) | G:399; TID:173 |
| Szturm | `TX_ARMY_STORM_HINT` | 163 | Rozpoczęcie szturmu | Start storm attack | G:400; TID:177 |
| Rząd + | `TX_ARMY_LINE_ADD_HINT` | 164 | Dodaj szereg | Add line\|Click RMB or press Shift to add 5 lines | G:402; TID:178 |
| Rząd − | `TX_ARMY_LINE_REM_HINT` | 165 | Usuń szereg | Withdraw line\|Click RMB or press Shift to withdraw 5 lines | G:403; TID:179 |
| Split | `TX_TROOP_SPLIT_HINT` | 624 | Rozdziel oddział | Separate troop (%s). Separate one unit from troop (Ctrl + %s) | G:408-411; TID:927 |
| Join | `TX_TROOP_LINK_HINT` | 623 | Połącz oddziały | Link up troop\|Hold Shift to link several groups | G:413; TID:926 |
| Feed | `TX_ARMY_FEED_HINT` | 162 | Zaopatrz oddział w żywność | Supply troop with food | G:414; TID:176 |
| GoTo (ukryty) | `TX_ARMY_GOTO_HINT` | 161 | Wyślij oddział | Dispatch troop | G:396; TID:175 |
| Attack (ukryty) | `TX_ARMY_ATTACK_HINT` | 160 | Atakuj | Attack | G:398; TID:174 |

**Observable:** polskie hinty (158, 159, 164, 165, 622-624) są **krótsze niż angielskie**: nie ma drugiej linii z opisem modyfikatorów (RPM/Alt/Shift) ani rozbieżności „5 linii” z kodem (25). Hint Split w pol nie zawiera `%s`, więc idzie gałęzią „stary hint” (patrz sufiks poniżej). To rozstrzyga otwarte pytanie 1 z gui-unit-panel.md dla polskich tekstów: w pol hint o „5 liniach” nie występuje.

### Łączenie i zwalnianie

| Element | `TX_` | Id | Pol | Eng | Źródło |
|---|---|---|---|---|---|
| Komunikat wyboru celu | `TX_ARMY_JOIN_SELECT` | 166 | Wybierz\|grupę docelową | Select\|group | G:176; TID:180 |
| Przycisk anuluj łączenie | `TX_ARMY_JOIN_CANCEL` | 167 | Anuluj | Cancel | G:177; TID:181 |
| Anuluj (zwalnianie, nieużywany) | `TX_WORD_CANCEL` | 1101 | Anuluj | Cancel | G:131; TID:1307 |
| Pytanie o zwolnienie (martwy kod) | `TX_UNIT_TASK_DISMISS_CONFIRMATION` | 1141 | Czy naprawdę chcesz zwolnić jednostkę?\|Poddany uda się do szkoły i opuści twoje miasto na zawsze | Do you really want to dismiss this unit?\|He will go to school and leave your town forever | G:128; TID:622 |
| Przycisk „Zwolnij” (martwy kod) | `TX_UNIT_TASK_DISMISS_BTN` | 1140 | Zwolnij | Dismiss | G:130; TID:621 |
| Hint zwolnienia | `TX_UNIT_TASK_DISMISS_HINT` | 1142 | Zwolnij jednostkę | Dismiss unit | G:273; TID:623 |
| Hint anuluj zwolnienie | `TX_UNIT_TASK_DISMISS_CANCEL_HINT` | 1143 | Anuluj zwolnienie jednostki | Cancel unit dismiss | G:253; TID:624 |
| Hint: brak szkół | `TX_UNIT_TASK_DISMISS_NOSCHOOLS_HINT` | 1144 | Nie da się zwolnić jednostki, ponieważ nie posiadasz w mieście szkoły | Dismiss is not available because of lack of schools in your town | G:267; TID:625 |
| Hint: niedostępne w trakcie akcji | `TX_UNIT_TASK_DISMISS_NOT_AVAIL_HINT` | 1193 | Zwolnienie nie jest dostępne podczas wykonywania akcji przez jednostkę | Dismiss is not available during current unit action | G:271; TID:1402 |
| Hint: głodna jednostka | `TX_UNIT_TASK_DISMISS_HUNGRY_HINT` | 1228 | Zwolnienie nie jest dostępne dla głodnych jednostek | Dismiss is not available for hungry units | G:269; TID:1445 |

### Hinty zakładek paska bocznego (IGP:1328-1352)

| Zakładka | `TX_` | Id | Pol |
|---|---|---|---|
| Budowa | `TX_MENU_TAB_HINT_BUILD` | 102 | Wybór budynków |
| Podział towarów | `TX_MENU_TAB_HINT_DISTRIBUTE` | 103 | Podział towarów |
| Statystyka | `TX_MENU_TAB_HINT_STATISTICS` | 104 | Statystyka |
| Opcje | `TX_MENU_TAB_HINT_OPTIONS` | 105 | Opcje |
| Wstecz (`Button_Back`) | `TX_MENU_TAB_HINT_GO_BACK` | 106 | Powrót |
| Tytuły stron (nad stroną, nie hint) | `TX_MENU_TAB_BUILD` 107, `TX_MENU_TAB_DISTRIBUTE` 108 | | pol nie weryfikowany |

Kolejność hintów zakładek: Budowa, Podział, Statystyka, Opcje (IGP:1328-1331); przycisk Wstecz używa 106 (IGP:1352). Poza ustalonymi id panel jednostki nie ma własnych hintów zakładek.

### Sufiks skrótu klawiszowego (hinty armii)

- Format: `<tekst hintu> ('<nazwa klawisza>')`, czyli spacja, nawias, **apostrofy ASCII wokół nazwy**: `Result + Format(' (''%s'')', [hotKeyStr])`. Przykład: `Halt troop ('H')`; w pol: `Zatrzymaj oddział i formuj szyk ('H')`. Gdy klawisz nieprzypisany (nazwa pusta), sufiksu **nie ma**. **Observable.** `KM_Utils.pas:255-280`.
- Dotyczy: Stop, Obrót CW/CCW, Szturm, Rząd +/−, Join, Feed, Split. Nie dotyczy: GoTo, Attack (ukryte), hintów flagi i zwoju (G:396-414).
- Split (G:405-411): jeśli tekst ma **dwa** `%s`, `Format(tekst, [klawisz, klawisz])` (angielski: `Separate troop (S). Separate one unit from troop (Ctrl + S)`); w przeciwnym razie (**polski, bo 624 ma zero `%s`**) zwykły sufiks: `Rozdziel oddział ('S')`. Ctrl+S dla pojedynczego oddzielenia nie jest opisany w polskim hincie. **Observable.**
- Nazwa klawisza (`GetKeyName`, RK:184-309): kody specjalne -> `gResTexts[TX_KEY_*]` (zlokalizowane), F1-F24 -> literały, `;=,-./` i nawiasy -> literały ASCII (187 `=`, 188 `,`, 189 `-`, 190 `.`), reszta -> `Char(kod)` (litera wielka, np. `H`). Domyślne klawisze: patrz gui-unit-panel.md Q2 (H, S, L, F, X, `=`, `-`, `.`, `,`). **Observable.**

## Otwarte pytania

1. **BOM w `*.libx`** nieweryfikowalny moim narzędziem (wniosek UTF-8 z BOM z `chn` w cp1252 i z poprawnego wyświetlania pol/rus/cze). Test na pierwszych 3 bajtach pliku przy imporcie (zdjąć `EF BB BF` jeśli są) zamyka sprawę; jeśli któryś plik nie ma BOM i nie jest UTF-8, trzeba dekodować wg `FontCodepage`.
2. **Hint Split ma dwie wersje** (z `%s` w eng/innych, bez w pol): ustalić, co pokazujemy w pol: sufiks `('S')` (zachowanie Remake'a) czy rozbudowany tekst z Ctrl+S. Rekomendacja: zachowanie Remake'a (sufiks), bo tekst pol jest źródłem prawdy.
3. **Hint „5 linii” vs kod 25** (gui-unit-panel.md otwarte pytanie 1): w pol hinty nie mówią o modyfikatorach; w angielskim tak. Nasze zachowanie sterowania nie zależy od tekstu.
4. **Brakujące w pol 25 id** (Pol 1526 vs eng 1551): wypisałem tylko id panelu (wszystkie obecne). Pełna lista braków nie zbadana; fallback na eng obsługuje je.
5. **Pole `FlagSpriteID`** (flagi języków w menu wyboru): numer sprite'a w której paczce `rx` i czy wybór języka w menu jest w zakresie najbliższego wycinka: nie badane (patrz `gui-widgets.md`/menu).
6. **Zakres glifów polskich** w `.fntx`: gui-fonts.md opisuje atlas Unicode; czy wszystkie znaki pol (ąćęłńóśźż i duże) są w atlasach czcionek `game/grey/outline/mini` na instalacji, nie sprawdzono tutaj (zależy od czytnika `.fntx`).
7. **`vie`**: plik jest w instalacji, ale `locales.txt` go nie zna (nie ładowany w Remake). Czy go udostępniamy: decyzja produktowa, nie badana.
8. **Loader główny skanuje tylko ostatnią linię** (`aFullScan=False`, RT:143-147): nasz loader powinien zawsze brać maksimum; zgodne z plikami instalacji, gdzie najwyższe id jest ostatnie (nie zweryfikowano dla wszystkich 28 plików).
9. **Białe znaki w `locales.txt` i id** (`TrimLeft`): w pliku instalacji nie zauważono id ze spacją wiodącą (nie weryfikowano wyczerpująco).
