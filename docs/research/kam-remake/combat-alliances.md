# Sojusze rąk: komenda misji, domyślne relacje, symetria

Zakres: jak misja `.dat` ustala relacje między rękami (przed wycinkiem C0b: macierz sojuszy w `World`, import z misji).
Źródło: kopia Remake'a `D:\Projekty\kam_remake_ref` (`c24539f`); wzorzec zachowania to r16397. Sekcja `r_____`
w `Changelog.txt:17-22` (3 wpisy: teren, powtórki bez AI, zwierzęta blokujące jednostki) nie dotyka sojuszy, więc
poniższe ustalenia opisują też r16397. Przykłady liczbowe: pliki `.dat` kampanii z instalacji r16397 (czysty tekst,
niezaszyfrowane).

## 1. Składnia komendy

| Ustalenie | Wartość | Źródło | Znacznik |
|---|---|---|---|
| Nazwa | `!SET_ALLIANCE` | `mission/KM_MissionScript.pas:117` (tablica `COMMANDVALUES`, przedrostek `!` dodaje `TextToCommandType`, `:190`) | Observable |
| Parametr 1 (`P[0]`) | indeks ręki docelowej, od 0 | `mission/KM_MissionScript_Standard.pas:700-704` | Observable |
| Parametr 2 (`P[1]`) | `1` = sojusznik; każda inna wartość (0, brak parametru) = wróg | `KM_MissionScript_Standard.pas:701-704` | Observable |
| Kto jest „źródłem” | bieżąca ręka z ostatniego `!SET_CURR_PLAYER n` (`fLastHand`) | `KM_MissionScript_Standard.pas:236-241, 700` | Observable |
| Semantyka | „bieżąca ręka uważa rękę `P[0]` za sojusznika (1) lub wroga (0)”: `Alliances[fLastHand][P[0]]` | `KM_MissionScript_Standard.pas:702,704` | Observable |
| Brak parametru | tokenizer wypełnia parametry wartością `-1`, więc brakujące `P[1]` daje wroga | `mission/KM_MissionScript.pas:283-286` | Internal |
| Składnia tekstu | `!SET_ALLIANCE <hand> <0|1>`, parametry oddzielone spacją, liczby dziesiętne | `KM_MissionScript.pas:292-310` | Observable |

Warunki ignorowania komendy (`KM_MissionScript_Standard.pas:700`): brak bieżącej ręki (`fLastHand == HAND_NONE`,
czyli ręka wyłączona, `:238-241`), cel wyłączony (`fPlayerEnabled[P[0]]`, w grze jednoosobowej wszystkie `True`,
`:88-89`), cel równy bieżącej ręce (`P[0] <> fLastHand`). Parser podglądu mapy (`KM_MissionScript_Info.pas:111-115`)
ma te same reguły bez testu „wyłączona”. Internal: brak sprawdzenia zakresu `P[0]` względem `fPlayerEnabled`
(`P[0] = -1` wyszłoby poza tablicę); mapy kampanii zawsze podają poprawny indeks.

Kolejność w pliku: `!SET_MAX_PLAYER n` tworzy ręce (`KM_MissionScript_Standard.pas:216-217`, `AddPlayers`), więc
`!SET_ALLIANCE` ma sens po nim; eksporter MapEd zapisuje go w bloku ręki po `!SET_CURR_PLAYER` (`:1049-1053`).
Wyłączona ręka: `!SET_CURR_PLAYER` ustawia `fLastHand = HAND_NONE`, a komendy aż do następnej zmiany ręki są pomijane.

## 2. Domyślna relacja bez komendy

| Para | Domyślnie | Źródło | Znacznik |
|---|---|---|---|
| różne ręce `A`, `B` (obie kierunki) | wróg (`atEnemy`, wartość 0 wyliczenia `(atEnemy, atAlly)`) | `hands/KM_HandsCollection.pas:188-197`; `common/KM_Defaults.pas:528` | Observable |
| ręka sama ze sobą | sojusznik | `hands/KM_Hand.pas:424`; `KM_HandsCollection.pas:197` | Observable |

Pełny kontekst `AddPlayers`: istniejące ręce traktują nowe jako wrogów (`:188-190`); nowa ręka traktuje wszystkie
indeksy `0..MAX_HANDS-1` jako wrogów, poza sobą (`:193-198`). Podgląd mapy ma ten sam stan wyjściowy
(`mission/KM_Maps.pas:692-696`). Mapa bez żadnego `!SET_ALLIANCE` ma więc wszystkie różne ręce wrogami.

## 3. Symetria

| Ustalenie | Źródło | Znacznik |
|---|---|---|
| Komenda ustawia **jedną stronę**: tylko `Alliances[fLastHand][P[0]]`, drugiej strony nie rusza | `KM_MissionScript_Standard.pas:700-704` | Observable |
| `CheckAlliance(A, B)` czyta wiersz `A`; komentarz: „jak A czuje się wobec B, zależnie od pozycji; A może być sojusznikiem B, a B wrogiem A” | `KM_HandsCollection.pas:865-872` | Observable |
| Wyszukiwanie wroga bierze relację wyszukującego do celu: „jak MY czujemy się wobec wroga, nie jak on wobec nas” | `terrain/KM_Terrain.pas:2037` | Observable |
| Pociski: `CheckAlliance(właściciel pocisku, właściciel celu)` | `KM_Projectiles.pas:320,328,334` | Observable |
| Eksporter MapEd zapisuje pełny wiersz: `!SET_ALLIANCE K v` dla każdego `K <> I`, `0=wróg, 1=sojusznik` | `KM_MissionScript_Standard.pas:1050-1052` | Internal |
| Edytor MapEd wymusza symetrię przy klikaniu pól („nie dopuszczamy jeszcze niesymetrycznych”) | `gui/pages_maped/mission/KM_GUIMapEdMissionAlliances.pas:113-115` | Internal |
| Zmiana relacji w trakcie gry (skrypt, MapEd) tylko oznacza zespoły do przeliczenia (`fTeamsDirty`) | `KM_Hand.pas:1772-1781`, `KM_HandsCollection.pas:1045-1048` | Internal |

Wniosek: macierz może być asymetryczna, a silnik sam symetrii nie wymusza przy imporcie. Test sojuszniczości zawsze
pyta o wiersz ręki działającej (atakującej, wyszukującej, strzelającej). Kierunek odczytu w innych miejscach (np.
`KM_UnitActionGoInOut.pas:269`, `KM_UnitActionWalkTo.pas:730,770` z odwróconą kolejnością argumentów) nie był
przedmiotem tego raportu.

## 4. Ręka natury i zwierzęta

| Ustalenie | Źródło | Znacznik |
|---|---|---|
| Zwierzęta nie mają wpisu w macierzy: właściciel to stała `HAND_ANIMAL = -2` (`HAND_NONE = -1`) | `hands/KM_HandTypes.pas:29-30` | Internal |
| `CheckAlliance` zwraca sojusznika, gdy **którakolwiek** strona to `HAND_ANIMAL`, przed indeksowaniem macierzy; komentarz: „w KaM zwierzęta są zawsze przyjazne” | `KM_HandsCollection.pas:867-870` | Observable |
| Skutek: żadna ręka nie wyszuka zwierzęcia jako wroga, pociski i atak go nie trafiają jako wroga (filtr `<> aAlliance`) | `KM_Terrain.pas:2037` | Observable |
| Komenda misji nie dotyczy zwierząt (`P[0]` indeksuje ręce `0..MAX_HANDS-1`; zwierzę nie ma indeksu) | `KM_MissionScript_Standard.pas:700` | Observable |

## 5. Ręka sama ze sobą

| Ustalenie | Źródło | Znacznik |
|---|---|---|
| Zawsze sojusznik: ustawiane w konstruktorze ręki i w `AddPlayers` | `KM_Hand.pas:424`; `KM_HandsCollection.pas:197` | Observable |
| Komenda nie może tego zmienić (`P[0] <> fLastHand`), podgląd mapy ma ten sam warunek: „nie można być wrogiem samemu sobie” | `KM_MissionScript_Standard.pas:700`; `KM_MissionScript_Info.pas:111` | Observable |
| MapEd: pole przekątnej wymuszone `or (I = K)` | `KM_GUIMapEdMissionAlliances.pas:111` | Internal |
| Wpis changelogu sprzed r16397: „relacja ręki wobec siebie była niespójna (MP, skrypt), ma być zawsze Ally” | `Changelog.txt:1882` | Internal |

## 6. Dane z kampanii (r16397, `Campaigns\*\*.dat`)

Pliki są tekstem (nie zaszyfrowane; dekodowanie XOR 239 działa tylko przy mniej niż 20% typowych znaków,
`KM_MissionScript.pas:212-222`).

| Pomiar | Wynik |
|---|---|
| Pliki `.dat` z `!SET_ALLIANCE` | 147 z 148 znalezionych `.dat` (ostatnia kontrola przez Grep, łącznie 6253 wystąpień) |
| Pliki z choć jednym `... 1` (sojusznik) | 140 |
| Pliki tylko z wrogami (komendy są, brak `1`) | 7 |
| Format eksportera: pełny wiersz na rękę (`n·(n-1)` komend) | np. `TSK05.dat` (6 rąk): 30 komend, 14 z `1`; `TSK02.dat`: 2 komendy |
| Format ręczny: tylko pary sojusznicze, reszta domyślnie wrogowie | `VAS03.dat` (7 rąk): wyłącznie `... 1` |

Nieparzysta liczba komend `1` w pliku dowodzi braku symetrii (macierz symetryczna daje parzystą). Takich map jest 7:
`TCK20`, `OFL05`, `VAS03`, `TCK08`, `TCK09`, `TCK13`, `VAS06` (pozostałe pliki nie sprawdzane parami).

| Przykład asymetrii | Treść |
|---|---|
| `TCK20.dat` (2 ręce) | ręka 0: `!SET_ALLIANCE 1 0` (wróg 1); ręka 1: `!SET_ALLIANCE 0 1` (sojusznik 0). Relacja 0→1 wróg, 1→0 sojusznik |
| `VAS03.dat` (7 rąk) | ręka 2 i ręka 6 wymieniają 3 i 4; ręka 6: `3 1`, ale ręka 3 nie ma wpisu dla 6, więc 3→6 wróg, 6→3 sojusznik |
| `TSK05.dat` (6 rąk) | symetryczna: grupy {0,3} i {1,2,4,5}, reszta wrogowie |

## Kontrakt dla C0b (wnioski obserwowalne)

1. Parser: `SET_ALLIANCE <hand> <v>` zapisuje wiersz bieżącej ręki; `v == 1` sojusznik, inaczej wróg; pomija cel równy
   bieżącej ręce i nieistniejące ręce.
2. Stan wyjściowy: wszystkie pary różnych rąk = wróg, przekątna = sojusznik, niezależnie od liczby rąk w pliku.
3. Macierz dopuszcza asymetrię (7 map kampanii jej używa); relacja jest odczytywana z punktu widzenia ręki działającej.
4. Zwierzęta/natura: wyłączone spoza macierzy, zawsze sojusznik w obu kierunkach (`kNatureOwner` jak w ADR-0011 pkt 3 jest zgodne).

Niezweryfikowane: odczyt kierunku w `KM_UnitActionGoInOut.pas:269` i `KM_UnitActionWalkTo.pas:730,770`; asymetria
w 5 mapach z nieparzystą liczbą (OFL05, TCK08, TCK09, TCK13, VAS06 wnioskowane z parzystości, nie oglądane); zachowanie sojuszy w MP (lobby).
