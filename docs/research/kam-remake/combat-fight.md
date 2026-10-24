# Pojedyncze starcie w KaM Remake (akcja walki, obrażenia, HP, śmierć)

Repo referencyjne: `D:\Projekty\kam_remake_ref\src` (ścieżki względem `src`). Wzorzec: wydanie **r16397**; wpisy changelogu po r16397 w sek. 11.

Skróty: `F` = `units/actions/KM_UnitActionFight.pas`, `W` = `units/KM_UnitWarrior.pas`, `U` = `units/KM_Units.pas`, `D` = `units/tasks/KM_UnitTaskDie.pas`, `S` = `units/actions/KM_UnitActionStay.pas`, `G` = `units/KM_UnitGroup.pas`, `H` = `hands/KM_Hand.pas`, `P` = `common/KM_Points.pas`, `DF` = `common/KM_Defaults.pas`, `RU` = `res/KM_ResUnits.pas`, `T` = `terrain/KM_Terrain.pas`, `CU` = `utils/KM_CommonUtils.pas`.

Zakres: tylko to, co dzieje się w akcji walki z danym przeciwnikiem, w trafieniu, HP i śmierci. Wybór celu i wykrywanie wrogów (`FindEnemy`, `CheckForEnemy`) to osobny wycinek (`W`); lot pocisku i obrażenia pocisku to wycinek `KM_Projectiles.pas`; tu tylko moment wystrzału. Czas liczony w tickach symulacji (10 Hz, `simulation.md` pkt 1).

## 1. Statystyki użyte w walce

Pola z `unit.dat` (`RU:16-29`), nasze nazwy w `kr::data::UnitStats` (`unit_dat.hpp:60-75`). Długości animacji `Count` = `AnimLoop::count` (`UnitDatRecord::anim(UnitAction::Work/Die, dir)`).

| Remake | Nasze pole | Użycie w walce | Tag | Źródło |
|---|---|---|---|---|
| `HitPoints` | `hitPoints` | maks. HP; każde trafienie zabiera 1 | Observable | `U:1269`, `U:1657-1660`, `F:302` |
| `Attack` | `attack` | podstawa obrażeń wręcz (% szansy) | Observable | `F:292` |
| `AttackHorse` | `attackHorse` | **dodawane** do `Attack`, gdy cel to jednostka konna | Observable | `F:293-294` |
| `Defence` | `defence` | dzielnik obrażeń (min. 1) | Observable | `F:298` |
| `UnitAnim[uaWork,dir].Count` | `anim(Work,dir).count` | długość cyklu ciosu/strzału (`cycle = Max(Count,1)`) | Observable | `F:331` |
| `UnitAnim[uaDie,dir].Count` | `anim(Die,dir).count` | czas animacji śmierci w tickach | Observable | `D:85-86` |
| `FightType` | (nie z `unit.dat`; tabela w kodzie) | wręcz (`ftMelee`) albo dystansowy (`ftRanged`): **Bowman, Crossbowman, Rogue** dystansowi, reszta wojska wręcz | Observable | `RU:362-378` |

Konni (`gtMounted`): **Scout, Knight, Vagabond** (`DF:685-698`). Test jest po `UNIT_TO_GROUP_TYPE[typ celu]`, nie po `AttackHorse` celu (`F:293`).

Wartości po łatkach Remake (eksport instalacji r16397, `D:\Gry\KaM Remake Beta r16397\Export\units.dat.csv:2-37`; kolumny HP, Attack, AttackHorse, Defence):

| Typ | HP | Attack | AttackHorse | Defence | Fight |
|---|---|---|---|---|---|
| Militia | 3 | 35 | 0 | 1 | wręcz |
| AxeFighter | 3 | 35 | 0 | 2 | wręcz |
| SwordFighter | 3 | 55 | 0 | 3 | wręcz |
| Bowman | 1 | 60 | 0 | 2 | dystans |
| Crossbowman | 1 | 120 | 0 | 3 | dystans |
| LanceCarrier | 3 | 25 | 60 | 2 | wręcz |
| Pikeman | 3 | 35 | 80 | 3 | wręcz |
| Scout | 4 | 35 | 0 | 2 | wręcz |
| Knight | 4 | 55 | 0 | 3 | wręcz |
| Barbarian | 4 | 75 | 0 | 2 | wręcz |
| Rebel | 3 | 25 | 50 | 1 | wręcz |
| Rogue | 1 | 60 | 0 | 1 | dystans |
| Warrior | 4 | 75 | 0 | 2 | wręcz |
| Vagabond | 4 | 35 | 0 | 1 | wręcz |
| cywile (Serf..Metallurgist, Builder) | 2 | 0 | 0 | 1 | nie walczą |
| Wolf | 4 | 40 | 9 | 3 | zwierzę |
| zwierzęta wodne, Crab, Duck | 1-2 | 0 | 0 (Duck 6) | 0 (Duck 1) | zwierzę |

- **Observable** Remake nadpisuje trzy wartości z oryginalnego `unit.dat`, o ile mają wartość domyślną: Vagabond `Attack` 40 -> 35, Rebel `AttackHorse` 60 -> 50, LanceCarrier `AttackHorse` 55 -> 60 (`RU:568-572`, `RU:581-588`). Eksport z instalacji r16397 ma już wartości po łatce (35/50/60), więc łatki są częścią r16397. Importer czytający surowy `unit.dat` dostanie wartości sprzed łatek.
- **Observable** `Attack` bowmana/crossbowmana/rogue (60/120/60) nie jest używany w tej akcji; ich obrażenia liczy pocisk (wycinek projektów).
- **Internal** `Defence = 0` (zwierzęta) jest zabezpieczone: `Max(Defence,1)` (`F:298`).

## 2. Automat stanów akcji walki

Akcja jest zablokowana (`Locked = True`) od utworzenia (`F:66`). Jeden obiekt akcji obsługuje kolejnych przeciwników (ponowne użycie po zabiciu, `F:203-223`).

| Stan | Wejście | Co się dzieje w ticku | Wyjście |
|---|---|---|---|
| Utworzenie | `SetActionFight(uaWork, wróg)` z `FightEnemy`; dla dystansowego, który strzelał niedawno, `AnimStep` startuje później (sek. 3.2) | `Direction` = kierunek na przeciwnika (z `PositionF`), natychmiast; `fFightDelay = -1`; dla wręcz i kroku po przekątnej zajmuje wierzchołek | -> Walidacja w pierwszym `Execute` |
| Walidacja przeciwnika | początek każdego `Execute` | sprawdza warunki z sek. 5; przy niespełnieniu `FindEnemy` (inny cel) albo koniec | cel ważny -> Obrót/Faza; nowy cel -> reset (sek. 5); brak celu -> **Koniec** |
| Obrót | `AnimStep mod cycle = 0` | `Direction` = kierunek na przeciwnika z `PositionF` | -> Wierzchołek |
| Wierzchołek (tylko wręcz) | po obrocie | `UpdateVertexUsage`; jeśli nie można zająć wierzchołka -> koniec | -> Faza ciosu |
| Faza ciosu / strzału | co tick | tabela sek. 3 | `AnimStep++` (chyba że pauza) |
| Koniec | `arActDone` | dystansowy wraca do `FaceDir`; destruktor zwalnia wierzchołek i wskaźnik na cel | warstwa wyżej (zadanie, grupa) |

- **Internal** `CanBeInterrupted`: dystansowy zawsze może zostać przerwany (rozkaz), wręcz tylko gdy `not Locked` (`F:388-391`). Wręcz jest odblokowany tylko na moment `FindEnemy` w walidacji (`F:205`, `F:213`); jeśli `FindEnemy` zwróci `nil`, `Locked` zostaje `False`, a akcja kończy się (`F:224-228`).
- **Internal** `StepDone := (AnimStep mod cycle = 0) or Ranged`, ustawiane tuż przed `Inc(AnimStep)` (`F:369`): wręcz zgłasza gotowość do nowej decyzji warstwy wyżej tylko w ticku kroku 0; dystansowy "w każdym ticku, bo musi móc natychmiast odejść".
- **Observable** Tryb wejścia: akcja walki nie może zastąpić marszu, którego nie wolno porzucić (`ELocError 'Unit fight overrides walk'`, `W:732-733`).

## 3. Fazy i czasy w tickach

`cycle = Max(Count(uaWork, dir), 1)`, `step = AnimStep mod cycle` (`F:331-332`); `AnimStep` rośnie o 1 po każdym wykonanym ticku (`F:370`), poza tickami pauzy. Długość pętli `uaWork` to dane `unit.dat` (nieodczytane w tym researchu; patrz sek. 13). Kolejność w `Execute`: walidacja -> `step` przeliczony -> obrót (krok 0) -> wierzchołek (wręcz) -> faza wręcz/dystans -> `StepDone`, `Inc(AnimStep)` (`F:325-371`).

### 3.1 Wręcz

| Krok animacji | Zdarzenie | Tag | Źródło |
|---|---|---|---|
| 0, 3, 6 | **pauza losowa**: przy pierwszym wejściu na krok losowane `fFightDelay = KaMRandom(2)` (0 albo 1); jeśli 1, tick kończy się bez `Inc(AnimStep)` (klatka stoi), w następnym ticku pauza zerowana i krok idzie dalej. Czyli krok 0, 3, 6 trwa 1 albo 2 ticki | Observable (komentarz: "In KaM melee units pause for 1 tick on Steps [0,3,6]", losowość dodana w Remake, żeby wojska nie biły w rytmie) | `F:307-321` |
| 1 | powiadomienia AI (cel: "jestem atakowany"; własne AI: "walczę wręcz z wojskiem, może potrzebuję pomocy") | Internal | `F:278-286` |
| **5** | **cios**: obliczenie obrażeń, losowanie, ewentualne `HitPointsDecrease(1, napastnik)`, dźwięk (`MELEE_STRIKE_STEP = 5`) | Observable | `F:50`, `F:289-305` |

Obliczone dla cyklu `N = cycle` (zakładając `N >= 7`, tak że kroki 0, 3, 6 istnieją; pauza obowiązuje tylko dla kroków `< N`):

| Wielkość | Wartość |
|---|---|
| Ticków od pierwszego ticka cyklu do ciosu | `5 + p0 + p3` = 5, 6 albo 7 (p0, p3 po 0/1; prawdopodobieństwa 1/4, 1/2, 1/4) |
| Długość cyklu (cios do ciosu) | `N + p0 + p3 + p6` = `N` do `N+3` ticków |
| Liczba ciosów | jeden na cykl animacji (krok 5 jest odwiedzany raz, bez pauzy) |
| Pierwszy cios nowej walki | `AnimStep` startuje od 0 (`SetAction(..., 0)`, `W:735`): 5-7 ticków po pierwszym `Execute` akcji |
| Zabicie celu ciosem | zabójca stoi na kroku 5; kolejny tick: walidacja widzi martwego celu (sek. 5) |

- **Observable** Cios wykonuje się zawsze, także w pudło (losowanie nie zależy od tego, czy cel się rusza): jednostka wykonuje animację ciosu, trafienie decyduje losowanie (sek. 6).
- **Internal** Jeśli `N <= 5`, `step` nigdy nie osiąga 5 i jednostka by nie biła; w danych gry nie ma takiego przypadku (do potwierdzenia na `unit.dat`).

### 3.2 Dystansowi (Bowman, Crossbowman, Rogue)

| Wielkość | Bowman | Crossbowman | Rogue | Tag | Źródło |
|---|---|---|---|---|---|
| Czas celowania `AimingDelay` (ticki, losowane `min + KaMRandom(add)`) | 6..11 (`6 + R(6)`) | 8..15 (`8 + R(8)`) | 0..3 (`0 + R(4)`) | Observable | `W:788-806` |
| Krok animacji, na którym wypada strzał `FiringDelay` | 0 | 0 | **15** | Observable | `W:771-785` |
| Krok dźwięku celowania `AimSoundDelay` | 0 | 0 | 2 | Internal (dźwięk) | `W:809-816`, `F:255-256` |
| Zasięg min / maks (kafle, odległość euklidesowa) | 4 / 10.99 | 4 / 10.99 | 4 / 10.99 | Observable | `W:835-868` |
| Pocisk | strzała | bełt | kamień z procy | Observable | `W:871-881` |

Przebieg (`F:234-267`):

| Krok | Zdarzenie |
|---|---|
| `step = 0` | jeśli `fFightDelay = -1` (nowy cykl), losuje `AimingDelay` -> `fFightDelay`. Dopóki `fFightDelay > 0`: dekrementacja i **wyjście bez `Inc(AnimStep)`** (klatka 0 stoi). Po wyzerowaniu przechodzi dalej w tym samym ticku, w którym `fFightDelay` już jest 0 |
| `step = AimSoundDelay` | dźwięk celowania (`MakeSound`, w tym `KaMRandom(20)`) |
| `step = FiringDelay` | `SetLastShootTime` (zapis ticka strzału), `gProjectiles.AimTargetUnit(PositionF napastnika, cel, typ pocisku, napastnik, RangeMax, RangeMin)`, `fFightDelay := -1` |
| inne | tylko `Inc(AnimStep)` |

Z tego wynika (dla Bowman/Crossbowman, `FiringDelay = 0`):

| Wielkość | Wartość |
|---|---|
| Strzał względem pierwszego ticka na kroku 0 | tick numer `d + 1` (po `d` tickach celowania), `d` = `AimingDelay` |
| Odstęp strzał do strzału | `N + d'` ticków, gdzie `N = cycle`, `d'` = nowo wylosowany czas celowania (nie ma pauzy poza krokiem 0) |
| Rogue | strzał w ticku kroku 15; odstęp też `N + d'`; `d'` może wynosić 0 |

- **Internal (pułapka)** Gdy `AimingDelay = 0` (Rogue), `fFightDelay` zostaje 0, a nie -1, do chwili strzału (`F:244-247`, `F:265`), więc w tym samym cyklu nie jest ponownie losowany. Dla innych nie ma znaczenia. Przy odtwarzaniu należy zachować: losowanie `AimingDelay` raz na cykl, zerowanie flagi dopiero przy strzale.
- **Observable (ochrona przed nadużyciem szybkostrzelności)** Przy wejściu w walkę dystansowy, który strzelił mniej niż `cycle` ticków temu (`LastShootTime <> 0` i `Tick - LastShootTime < cycle`), startuje z `AnimStep = (FiringDelay + (Tick - LastShootTime)) mod cycle`, czyli animacja "przeskakuje" o czas, który już minął (`W:458-461`, `W:725-730`). Przerwanie walki i jej wznowienie nie skraca odstępu między strzałami. `LastShootTime = 0` oznacza "nie strzelał".
- **Internal** Strzał nie sprawdza, czy cel nadal jest w zasięgu poza walidacją z początku ticka (sek. 5), nie ma limitu amunicji ani trafienia w tej akcji: o trafieniu rozstrzyga pocisk.

### 3.3 Pauzy i klatki

- **Observable** Pauza (`Exit(True)` z `ExecuteProcessMelee` i `ExecuteProcessRanged`) nie wywołuje `Inc(AnimStep)`: rysowana klatka stoi (wręcz: na klatce 0, 3 albo 6; dystans: na klatce 0).
- **Internal** `Execute` zwraca `arActContinues` także w tickach pauzy.

## 4. Obrót do celu

| Kiedy | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Utworzenie akcji | natychmiastowy obrót na przeciwnika (z `PositionF` obu stron) | Observable | `F:72` |
| Każdy cykl (`step = 0`) | ponowne wyliczenie kierunku z `PositionF`; "Only change direction between strikes, otherwise it looks odd" | Observable | `F:345-347` |
| Wręcz, zmiana celu przed ciosem (`step <= 5`) | `AnimStep := 0` i natychmiastowy obrót w tym samym ticku (bo `step = 0`) | Observable | `F:219-222`, `F:343-347` |
| Wręcz, zmiana celu po ciosie (`step > 5`) | dokończenie bieżącego cyklu na starym kierunku, obrót na początku następnego | Observable | `F:219-222` |
| Dystansowy, zmiana celu | natychmiastowy obrót; `AnimStep` bez resetu; `fFightDelay := -1` (nowe celowanie od następnego kroku 0) | Observable | `F:215-217`, `F:214` |
| Koniec walki dystansowego | powrót do `FaceDir` (kierunek rozkazu grupy), jeśli `FaceDir <> dirNA`; wręcz zostaje w ostatnim kierunku | Observable | `F:337-340` |
| Mapowanie wektora na kierunek | 8 kierunków, N=1..NW=8 (0 = dirNA); `Round(kąt° + 22.5) mod 360 div 45 + 1`, północ = (0,-1), wschód = (1,0), południe (y rośnie w dół) = S | Observable | `P:826-849`, `P:8` |

- **Internal (pułapka)** Kierunek zmienia `cycle` (długość pętli zależy od kierunku, `F:331`), a `AnimStep` rośnie bez przerwy i nie jest zerowany przy obrocie. Jeśli `Count` różni się między kierunkami, po obrocie `AnimStep mod nowy_cycle` nie musi być 0, więc faza cyklu "skacze". Nie ustalono, czy `Count(uaWork)` różni się między kierunkami w danych (sek. 13).

## 5. Warunki przerwania (walidacja przeciwnika)

Co tick, przed jakąkolwiek fazą (`F:190-230`). Jeśli którykolwiek warunek jest prawdziwy, akcja próbuje znaleźć nowego przeciwnika (`FindEnemy`, wycinek `W:682-718`), inaczej kończy się `arActDone`:

| # | Warunek | Tag | Źródło |
|---|---|---|---|
| 1 | cel martwy albo umierający (`IsDeadOrDying`: `fIsDead` lub `fKillASAP` lub zadanie `Die`) | Observable | `F:195`, `U:2063-2066` |
| 2 | cel niewidoczny, np. wszedł do budynku (`not Visible`) | Observable | `F:196` |
| 3 | cel stał się sojusznikiem (skrypt zmienił sojusze) | Observable | `F:197` |
| 4 | cel poza zasięgiem: odległość euklidesowa `KMLength(PositionNext napastnika, Position celu)` poza `[min, maks]`: wręcz **[0.5, 1.42]** (czyli sąsiad ortogonalny lub po przekątnej, ta sama komórka nie), dystans **[4, 10.99]** | Observable | `F:198`, `W:413-445`, `P:1129-1131` |
| 5 | tylko dystansowy: kafel celu nie jest w pełni odsłonięty (`FogOfWar.CheckTileRevelation <> 255` dla gracza napastnika) | Observable | `F:199-200` |
| 6 | `not CanWalkDiagonally(Position, Position celu)`: między sąsiadami po przekątnej stoi obiekt blokujący przekątną (np. drzewo); dla kafli nieprzekątnych i niesąsiednich zawsze dozwolone | Observable | `F:201`, `T:2150-2169` |
| 7 | (tylko wręcz) po przekątnej wierzchołek zajęty przez niezgodne użycie -> koniec **bez** `FindEnemy` | Observable | `F:350-356`, `F:121-139`, `T:4319-4328` |

Zasięg: 1.42 to "trochę więcej niż sqrt(2)" (komentarz `W:424`); 10.99 to "jednostka 10 kafli dalej dostanie strzał, 11 nie" (`W:855`), minimalny 4 to "stojącą 4 kafle dalej tak, 3 nie" (`W:837`). W kafelkach całkowitych dla dystansu: `16 <= dx²+dy² <= 120` (np. (10,4) tak, (11,0) i (10,5) nie).

Reakcja na przerwanie:

| Wynik `FindEnemy` | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Znaleziony nowy cel | `OnPickedFight`, `Locked := True`, `fFightDelay := -1`; dystansowy: natychmiastowy obrót; wręcz: `step <= 5` -> `AnimStep := 0` (cios do powtórzenia od początku cyklu), `step > 5` -> dokończenie cyklu | Observable | `F:203-223` |
| Brak celu | `arActDone`; dystansowy wraca do `FaceDir`; kolejne decyzje należą do zadania / grupy | Observable | `F:224-228`, `F:335-341` |
| Zmiana celu w trakcie cyklu bez resetu | cios przygotowany na zabitego celu przepada: gdy cel zginął przed krokiem 5, nowy cykl zaczyna się od zera (do 5-7 ticków opóźnienia ciosu w nowego wroga) | Observable | `F:221-222` |

- **Internal** `ExecuteValidateOpponent` jest wywoływany także, gdy przeciwnik jest tylko "za blisko" (dystans < 4 dla łucznika): łucznik nie strzela do wroga bliżej niż 4 kafle, kończy walkę (jeśli nie ma innego) i idzie dalej.

## 6. Trafienie i obrażenia (wręcz)

Obliczane w ticku, w którym `step = 5` (`F:289-305`), po zmianie kierunku i walidacji z tego ticka.

| Krok | Formuła | Źródło |
|---|---|---|
| 1. Baza | `D = Attack(napastnik)`; jeśli typ celu jest `gtMounted` (Scout, Knight, Vagabond): `D += AttackHorse(napastnik)` | `F:292-294` |
| 2. Kierunek | `D = D * (GetDirModifier(Direction napastnika, Direction celu) + 1)`, modyfikator 0..4, czyli mnożnik x1..x5 | `F:296`, `P:874-880` |
| 3. Obrona | `D = D div Max(Defence(cel), 1)` (dzielenie całkowite) | `F:298` |
| 4. Los | `trafienie = (D >= KaMRandom(101))`, `KaMRandom(101)` = liczba całkowita **0..100** (równomiernie) | `F:300`, `CU:1486-1491` |
| 5. Efekt | trafienie -> `cel.HitPointsDecrease(1, napastnik)`: stałe **1 HP** niezależnie od `D` | `F:301-302` |

Prawdopodobieństwo trafienia: `P = (Min(D,100) + 1) / 101`. `D >= 100` daje pewne trafienie (101/101). `D = 0` nadal daje 1/101 (los 0). Typ `damage` to `Word`; największa wartość to 161*5 = 805, bez przepełnienia.

- **Observable** Dodatek przeciw konnym jest **sumą** (`Attack + AttackHorse`), nie zamianą; liczy się raz, przed mnożnikiem kierunku i dzieleniem przez obronę celu.
- **Observable** Nie ma osobnego rzutu "uniku" ani zmiennych obrażeń: "Damage is a % chance to hit" (`F:300`). Śmierć = trafień w liczbie `HitPoints` celu (3 albo 4 dla wojska wręcz).
- **Internal** Obrażenia są liczone z aktualnego `Direction` celu w ticku ciosu (cel w marszu ma kierunek marszu, cel walczący ma kierunek na swojego przeciwnika).

### Modyfikator kierunku

`GetDirModifier(a, t) = |a - ((t + 4) mod 8)|`, odbite do `0..4` (`P:870-880`; wartości `Ord`: N=1 ... NW=8). Znaczenie obserwowalne: porównywane są **kierunki, w które patrzą obie jednostki**, nie ich położenie.

| Modyfikator | Mnożnik | Układ kierunków | Przykład |
|---|---|---|---|
| 0 | x1 | napastnik patrzy dokładnie przeciwnie niż cel (twarzą w twarz) | typowa walka dwóch wojsk naprzeciw siebie |
| 1 | x2 | różnica 45° od układu twarzą w twarz | |
| 2 | x3 | różnica 90° (bok) | |
| 3 | x4 | różnica 135° | |
| 4 | **x5** | napastnik i cel patrzą w **ten sam** kierunek (cios w plecy) | napastnik za plecami uciekającego; komentarz: "in fights hit from behind is 5 times stronger" (`P:870`) |

- **Internal (pułapka)** Wzór używa `Ord(TKMDirection)` łącznie z `dirNA = 0`: dla `dirNA` któregokolwiek z napastnika lub celu wynik jest niezdefiniowany sensownie. W walce kierunki nie są `dirNA` (kierunek jest ustawiany na przeciwnika w `F:72`); nie badano stanu celu bez kierunku.
- **Observable** Dwie jednostki walczące twarzą w twarz dostają x1; jednostka zaatakowana od tyłu (obie patrzą w tę samą stronę) x5. `Direction` walczącego aktualizuje się tylko na początku cyklu (sek. 4), idącego z każdym krokiem.

### Różnice typów (wręcz)

| Różnica | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Lancer/Pikeman/Rebel vs konni | `AttackHorse` dodawane (np. Pikeman 35+80 = 115 przeciw Knight) | Observable | `F:293-294`, sek. 1 |
| Konni jako napastnicy | `AttackHorse = 0`, brak premii przeciw konnym | Observable | sek. 1 |
| Cywil jako cel | `Defence = 1`, `HP = 2`, bez warunku wyjątkowego | Observable | sek. 1 |
| Zwierzę jako cel | `Defence = 0` traktowane jako 1 | Observable | `F:298` |
| Wręcz vs dystansowi | ten sam wzór; jedyna różnica: powiadomienie AI o pomocy wzajemnej wręcz-wręcz (`F:284-285`, `IsRanged` napastnika) | Internal (AI) | `F:278-286` |
| Dystansowi | brak obliczeń obrażeń w akcji; tylko moment strzału (sek. 3.2) | Observable | `F:258-266` |

## 7. HP i regeneracja

| Co | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Start | `HP = HitPointsMax = HitPoints` z `unit.dat`; `fHitPointCounter = 1` | Observable | `U:1269-1270` |
| Utrata | `HitPointsDecrease(amount>=1)`; `HP = Max(HP - amount, 0)` | Observable | `U:1627-1635` |
| Reset licznika | tylko gdy trafienie nastąpiło przy **pełnym** HP: `fHitPointCounter := 1` | Observable | `U:1631-1633` |
| Regeneracja | co tick jednostki (`UpdateState`, także w walce, w domu itd.): jeśli `fHitPointCounter mod HITPOINT_RESTORE_PACE = 0` i `HP < Max` -> `HP += 1`; potem `fHitPointCounter += 1` | Observable | `U:2306-2315`, `U:2615` |
| Tempo | `HITPOINT_RESTORE_PACE = 100`: **1 HP na 100 ticków** (10 s), domyślnie; wartość ustawialna tylko w ustawieniach debugowych (`HitPointRestorePace`) | Observable | `DF:360`, `DF:389`, `KM_GameSettings.pas:562-564` |
| Pierwsza regeneracja po trafieniu | licznik = 1 w chwili trafienia, regeneracja przy odczycie 100: po ok. **99-100 ticków** od pierwszego trafienia (zależnie od kolejności aktualizacji w ticku trafienia), potem co 100. Trafienia przy HP < max licznika nie ruszają, więc faza regeneracji się nie zmienia | Observable | `U:1631-1633`, `U:2311-2314` |
| Przy pełnym HP | licznik rośnie, ale `HP < Max` jest fałszem: nic się nie dzieje | Internal | `U:2311` |
| `PACE = 0` | wyłącza regenerację | Internal | `U:2309` |
| Skrypt | `HitPointsChangeFromScript(amount)`: `HP = EnsureRange(HP+amount, 0, Max)`; `HP = 0` -> `Kill(HAND_NONE, True, False)` | Observable (skrypty) | `U:1648-1654` |
| Nieśmiertelność | `HitPointsInvulnerable` (skrypt): `Kill` kończy się bez efektu; HP może spaść do 0, jednostka żyje | Observable (skrypty) | `U:1539-1540`, `G:800-801` |

- **Observable** Regeneracja dotyczy wszystkich jednostek, także cywilów (HP 2).
- **Internal** Licznik jest `Cardinal` i nie jest zawijany; komentarz: "13,6 lat do przepełnienia" (`U:2314`).

## 8. Śmierć jednostki

Kolejność zdarzeń od trafienia, które zabiło cel (tick T, w `Execute` zabójcy, krok 5):

| # | Zdarzenie | Tag | Źródło |
|---|---|---|---|
| 1 | `HP = 0`; `AI.UnitHPDecreaseNotification`; jeśli nie `IsDeadOrDying` -> `Kill(wlasciciel_napastnika, True, False)` | Observable | `U:1635-1644` |
| 2 | `Kill` wychodzi, jeśli już umiera lub `HitPointsInvulnerable`; zapisuje `fKilledBy` | Observable | `U:1535-1550` |
| 3 | `OnUnitDied` -> `Hand.UnitDied`: statystyki (`UnitLost` ofiary, `UnitKilled` zabójcy, o ile `KilledBy <> HAND_NONE`), usunięcie zapotrzebowań (żywność), powiadomienie `AI.General.WarriorDied`, **zdarzenie skryptowe `ProcUnitDied`**, `EntityDestroyed` | Observable | `U:1552-1553`, `H:2074-2090` |
| 4 | Jeśli ofiara jest w trakcie wymiany miejsc (`DoingExchange`): `fKillASAP := True`, właściwa śmierć opóźniona do końca wymiany ("1 tick"); `IsDeadOrDying` zwraca prawdę od razu | Observable | `U:1555-1562`, `U:2063-2066`, `U:2573-2581` |
| 5 | W przeciwnym razie `DoKill`: myśl wyzerowana, **bieżąca akcja zniszczona** (`SetAction(nil)`, w tym akcja walki ofiary: zwolnienie wierzchołka i wskaźnika), zadanie zniszczone, utworzone `TKMTaskDie(pokaż animację)` | Observable | `U:1569-1575` |
| 6 | `TaskDie.Create`: jeśli ofiara jest widoczna, **faza 0 pomijana** ("Shortcut to remove the pause before the dying animation which makes fights look odd"), faza 1 wykonywana od razu | Observable | `D:35-39` |
| 7 | Faza 1 (bez pokazu animacji lub zwierzę: `SetActionLockedStay(0, uaWalk, False)`): `SetActionLockedStay(Count(uaDie, dir), uaDie, False)`, czyli stała, **zablokowana** akcja na `Count` ticków, animacja `uaDie` odtwarzana klatka po klatce od `AnimStep = 0`; dźwięk śmierci (tylko gdy kafel w pełni odsłonięty dla lokalnego gracza; bez `KaMRandom`) | Observable | `D:80-97`, `U:1831-1841` |
| 8 | Dla wojska: po `inherited Kill`, `ClearOrderTarget` i `OnWarriorDied` -> **`Group.Member_Died` w tym samym ticku T** | Observable | `W:270-286`, `G:792-834` |
| 9 | Animacja: akcja `Stay` (`fStayStill = False`) w każdym ticku ofiary: `AnimStep++`, `fTimeToStay--`; po `Count` wykonaniach `arActDone` | Observable | `S:97-122` |
| 10 | Po `arActDone` zadanie `Die` wykonuje fazę 2: `CloseUnit` (zwolnienie kafla, ukrycie, `Owner := HAND_NONE`, usunięcie akcji i zadania), potem zdarzenie skryptowe `EventUnitAfterDied(typ, wlasciciel, x, y)` | Observable | `D:98-113`, `U:1416-1443` |

Czasy i skutki:

| Wielkość | Wartość | Tag | Źródło |
|---|---|---|---|
| Czas animacji śmierci | `Count(uaDie, kierunek ofiary)` ticków, bez dodatkowego "leżenia" po animacji | Observable | `D:85-86`, `S:97-122` |
| Pierwszy tick animacji | ten sam tick T, jeśli ofiara jest aktualizowana po zabójcy; w przeciwnym razie T+1 | Internal (zależy od kolejności aktualizacji jednostek) | `U:2560-2652` |
| Kafel ofiary | **zajęty przez zwłoki** do `CloseUnit` (kafel `PositionNext`; zwalniany, o ile blokada jest ofiary: `gTerrain.UnitRem`); inne jednostki nie wchodzą na niego w trakcie animacji | Observable | `U:1421-1423` |
| Pozycja zwłok | ofiara stoi w miejscu `PositionF`, w którym zginęła (animacja bez ruchu); zdarzenie skryptowe dostaje `Position` z chwili `CloseUnit` | Observable | `D:100-109` |
| Usunięcie z grupy | natychmiast w ticku T (przed końcem animacji): zaznaczenie przechodzi na najbliższego członka, na miejsce zastępcze (indeks 0) trafia najbliższy członek, ułożenie w szeregu przeliczone, dopasowanie (`HungarianReorder`) wykonywane; jeśli grupa pusta -> `OnGroupDied`; gdy grupa żyje, może nie być w walce i przyjmuje rozkazy -> powtórzenie rozkazu | Observable | `G:792-834` |
| Walka przeciwnika | w następnym ticku zabójcy `IsDeadOrDying` zwraca prawdę -> walidacja (sek. 5) | Observable | `F:195` |
| Obustronne zabicie | jeśli obie strony trafiają w tym samym ticku, wynik zależy od kolejności aktualizacji jednostek: pierwsza zabijająca niszczy akcję drugiej przed jej `Execute` | Internal (kolejność aktualizacji: do ustalenia w wycinku jednostek) | `U:1572`, `U:2652` |
| Statystyki | `UnitKilled` dla gracza zabójcy tylko przy `KilledBy <> HAND_NONE` | Observable | `H:2077-2078` |

- **Observable** Śmierć z głodu lub skryptu (`HAND_NONE`) idzie tą samą ścieżką `Kill`, z różnicą `KilledBy`.
- **Internal** `UpdateState` zwłok: `UpdateHitPoints` nadal działa (HP 0 < max, ale `Count <= 30 < 100`, więc nie zdąży się zregenerować).

## 9. Wierzchołek przekątnej (tylko wręcz)

| Co | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Zajęcie | przy utworzeniu akcji i co tick, gdy cel jest po przekątnej (`KMStepIsDiag(Position, Position celu)`): zajmuje wierzchołek `KMGetDiagVertex`; ten sam wierzchołek -> bez zmian | Observable | `F:73-75`, `F:121-149` |
| Zwolnienie | cel nie po przekątnej -> zwolnienie; destruktor akcji -> zwolnienie | Observable | `F:136-139`, `F:79-87` |
| Niezgodność | wierzchołek używany w odwrotnej przekątnej (`vuNWSE` vs `vuNESW`) -> walka kończy się (`arActDone`), bez szukania innego celu | Observable | `F:131-135`, `F:350-356`, `T:4319-4340` |
| Skutek | po przekątnej dwóch walczących nikt nie przechodzi przez ten wierzchołek | Observable | `unit-walk.md` Q1 (wierzchołek) |
| Dystansowi | nie zajmują wierzchołków | Observable | `F:350` |

## 10. Dźwięk i RNG w akcji walki

Wszystkie `KaMRandom` w symulacji (kolejność i liczba na zdarzenie, do testu determinizmu):

| Zdarzenie | Wywołanie | Zakres | Kiedy | Źródło |
|---|---|---|---|---|
| Wejście na krok 0, 3, 6 wręcz | `KaMRandom(2)` | 0..1 | raz na wizytę kroku (`fFightDelay = -1`) | `F:311-312` |
| Cios wręcz (krok 5): **kolejność** | najpierw `KaMRandom(101)`, potem w `MakeSound` `KaMRandom(20)` | 0..100, 0..19 | raz na cios, zawsze (`KaMRandom(20)` niezależnie od widoczności kafla) | `F:300`, `F:168` |
| Krok 0 dystansowego, początek cyklu | `KaMRandom(6)` Bowman / `(8)` Crossbowman / `(4)` Rogue | j.w. | raz na cykl | `W:800-802` |
| Dźwięk celowania dystansowego | `KaMRandom(20)` (w `MakeSound`) | 0..19 | raz na cykl, na kroku `AimSoundDelay` | `F:255-256`, `F:168` |
| `FindEnemy` (wywoływany w walidacji) | losowanie w wycinku wykrywania celów | | | `W:713` |
| Pocisk | w wycinku pocisków | | | `F:263` |

- **Internal** `KaMRandom(n) = Trunc(KaMRandom() * n)` (własny RNG, `CU:1486-1491`); algorytm generatora poza zakresem.
- **Internal** Wybór dźwięku trafienia/pudła i dźwięku wojownika używa nie-deterministycznego `Random()` (`F:183`, `F:185`), poza symulacją.
- **Observable (dźwięk, nie wiąże)** Okrzyk bojowy przy `KaMRandom(20) = 0` (szansa 1/20 przy każdym `MakeSound`); dźwięki cios/pudło wybierane z puli 15 trafień i 9 pudeł (`F:52-60`); łucznik: dźwięk naciągu (`sfxBowDraw` / `sfxCrossbowDraw`), Rogue: `sfxSlingerShoot`.

## 11. Zmiany po r16397 (changelog)

Sekcja `KaM Remake Beta r_____` (po r16397) to **tylko linie 17-22 `Changelog.txt`**; linie 24+ opisują r16397 (nagłówek `r16397 [2026.09.19]` w linii 24).

| Linia | Wpis | Dotyczy ustaleń | Status wobec r16397 |
|---|---|---|---|
| 19 | terrain connectivity po pędzlach z dynamicznego skryptu | żadne w tym raporcie | po r16397, nie dotyka walki |
| 20 | błąd w odtwarzaniu replayów bez AI | żadne | po r16397, nie dotyka walki |
| 21 | zwierzęta blokujące jednostki chodzące w tę i z powrotem po przekątnej | tylko pośrednio sek. 9 (wierzchołki, chód), nie akcja walki | po r16397; zachowanie walki nie zmienia się wg treści wpisu |
| 27 | "melee units fighting ranged and melee enemies would not assist each other against nearby ranged units" | `F:278-286` (powiadomienia AI w kroku 1), sek. 6 tabela różnic | **jest w r16397** (linia 27 leży w sekcji r16397, nie po niej). Dotyczy tylko AI pomocy wzajemnej, nie obrażeń ani czasów |
| 45 | "melee units will chase passing by units while their group is in a fight" | wybór celu (inny wycinek), nie akcja | w r16397 |
| 46 | "melee units would not join fight because of trees inbetween them and the enemy" | warunek 6 w sek. 5 (`CanWalkDiagonally`, `F:201`) | **w r16397**; tym samym warunek 6 jest zachowaniem r16397 |

- **Verified** Żaden wpis po r16397 (linie 19-21) nie zmienia zachowania akcji walki, trafienia, HP ani śmierci. Brief wskazał linię 27 jako post-r16397; jest ona w sekcji r16397.
- **Nie zweryfikowano** Czy checkout `c24539f` zawiera zmiany kodu walki, których changelog nie wymienia. Kod r16397 nie jest dostępny do porównania; nie badano historii git kopii.

## 12. Tabela liczb do testów

Dane z `unit.dat` (HP, Attack, AttackHorse, Defence) czytać z pliku, nie przepisywać do kodu; liczby poniżej to oczekiwania testu.

### Stałe

| Wielkość | Wartość | Źródło |
|---|---|---|
| `MELEE_STRIKE_STEP` | 5 | `F:50` |
| Pauza wręcz | kroki 0, 3, 6; `KaMRandom(2)` ticków (0/1) | `F:309-321` |
| Los trafienia | `D >= KaMRandom(101)`, zakres 0..100 | `F:300` |
| Obrażenia na trafienie | 1 HP | `F:302` |
| Mnożnik kierunku | `(m+1)`, `m` w 0..4, czyli x1..x5 | `F:296`, `P:874-880` |
| Zasięg wręcz | `0.5 <= odległość <= 1.42` | `W:413-445` |
| Zasięg dystansowych | `4 <= odległość <= 10.99` | `W:835-868` |
| Czas celowania | Bowman 6..11, Crossbowman 8..15, Rogue 0..3 | `W:788-806` |
| Krok strzału | Bowman 0, Crossbowman 0, Rogue 15 | `W:771-785` |
| Regeneracja | +1 HP co 100 ticków, licznik zerowany tylko przy trafieniu pełnego HP | `DF:360`, `U:1631-1633`, `U:2311` |
| Czas śmierci | `Count(uaDie, dir)` ticków; kafel zwolniony w ostatnim ticku | `D:85-86`, `S:97-122`, `U:1421-1423` |

### Prawdopodobieństwo trafienia wręcz (cel nie konny; D = Attack div Defence, P = (Min(D,100)+1)/101)

| Napastnik (Attack) | Cel Defence 1 | Cel Defence 2 | Cel Defence 3 |
|---|---|---|---|
| Militia / AxeFighter / Pikeman / Scout / Vagabond (35) | D=35, P=36/101 (35,6%) | D=17, P=18/101 (17,8%) | D=11, P=12/101 (11,9%) |
| SwordFighter / Knight (55) | D=55, P=56/101 (55,4%) | D=27, P=28/101 (27,7%) | D=18, P=19/101 (18,8%) |
| Barbarian / Warrior (75) | D=75, P=76/101 (75,2%) | D=37, P=38/101 (37,6%) | D=25, P=26/101 (25,7%) |
| LanceCarrier / Rebel (25) | D=25, P=26/101 (25,7%) | D=12, P=13/101 (12,9%) | D=8, P=9/101 (8,9%) |

### Premia przeciw konnym (cel Scout Def 2 / Knight Def 3 / Vagabond Def 1, kierunek x1)

| Napastnik | Attack+AttackHorse | vs Vagabond (Def 1) | vs Scout (Def 2) | vs Knight (Def 3) |
|---|---|---|---|---|
| LanceCarrier | 25+60 = 85 | D=85, P=86/101 (85,1%) | D=42, P=43/101 (42,6%) | D=28, P=29/101 (28,7%) |
| Pikeman | 35+80 = 115 | D=115, P=101/101 (100%) | D=57, P=58/101 (57,4%) | D=38, P=39/101 (38,6%) |
| Rebel | 25+50 = 75 | D=75, P=76/101 (75,2%) | D=37, P=38/101 (37,6%) | D=25, P=26/101 (25,7%) |

### Mnożniki kierunku (Militia 35)

| Modyfikator | Mnożnik | Militia vs Def 1 | vs Def 2 | vs Def 3 |
|---|---|---|---|---|
| 0 | x1 | D=35 (36/101) | D=17 (18/101) | D=11 (12/101) |
| 2 | x3 | D=105 (101/101) | D=52 (53/101) | D=35 (36/101) |
| 4 | x5 | D=175 (101/101) | D=87 (88/101) | D=58 (59/101) |

### Przebieg czasowy (liczone z kodu, `N = cycle >= 7`, p = pauza 0/1 z `KaMRandom(2)`)

| Zdarzenie | Tick względem pierwszego ticka cyklu wręcz |
|---|---|
| Cios (trafienie / pudło) | `5 + p0 + p3` |
| Koniec cyklu / start następnego | `N + p0 + p3 + p6` |
| Zabójca widzi martwego celu | następny tick po ciosie |
| Strzał Bowman/Crossbowman | tick `d + 1` na kroku 0, `d` = czas celowania |
| Odstęp strzałów dystansowego | `N + d'` |
| Pierwsza regeneracja HP po pierwszym trafieniu | ~99-100 ticków |

## 13. Niepewności i pytania dla design review

| # | Pytanie | Dlaczego |
|---|---|---|
| 1 | Wartości `Count(uaWork, dir)` i `Count(uaDie, dir)` per typ i kierunek nie zostały odczytane (plik binarny, `unit.dat`). Czy `Count(uaWork)` różni się między kierunkami (patrz sek. 4, pułapka fazy)? | cykl i czas śmierci zależą od nich; test powinien czytać je przez `parseUnitDat` (`KR_KAM_REMAKE_DIR`) |
| 2 | Kolejność aktualizacji jednostek w ticku (decyduje o obustronnych zabójstwach, pierwszym ticku animacji śmierci, 99 vs 100 ticków do regeneracji) | to wycinek jednostek/simulation, nie akcji walki; ADR musi ją ustalić deterministycznie |
| 3 | Czy wymiana miejsc (`DoingExchange`) opóźnia śmierć realnie o 1 tick (komentarz `U:1555`) | nie badano `UnitActionWalkTo` w tym wycinku |
| 4 | `GetDirModifier` dla `dirNA` | w walce nie występuje, nie testowano |
| 5 | Pułapka `AimingDelay = 0` (Rogue): zachować dokładnie semantykę flagi | wpływa na liczbę wywołań RNG |
| 6 | Wpływ `AttackHorse` Ducka (6) i Wolfa (9) | to zwierzęta, które nie wchodzą w `Fight` jako napastnik (walczy tylko `TKMUnitWarrior`, `F:68`) |
| 7 | Zachowanie post-r16397 spoza changelogu (patrz sek. 11) | nie można było tego sprawdzić |
