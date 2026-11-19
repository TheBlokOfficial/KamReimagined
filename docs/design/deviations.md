# Rejestr odstępstw i kierunków produktu

Rejestr zmian widocznych dla gracza względem KaM Remake r16397 oraz kierunków produktu. Decyduje właściciel projektu; numery są stałe (kod i ADR-y się na nie powołują), numerów 29 i 30 nie ma. Zasady: [CLAUDE.md](../../CLAUDE.md) (Project, Always / never) i [kontrakt](../../.claude/heliotrop/contract.md) (User decisions).

## Indeks

| # | Tytuł | Kategoria | Status |
|---|---|---|---|
| [1](#d1) | Kafle przejść i maski | Teren i kamera | Przyjęte |
| [4](#d4) | Model siatki | Teren i kamera | Przyjęte |
| [5](#d5) | Przekątne układy rogów | Teren i kamera | Przyjęte |
| [6](#d6) | Szum na krawędziach masek | Teren i kamera | Warunkowe |
| [7](#d7) | Skalowanie tekstur i zoom | Teren i kamera | Przyjęte |
| [8](#d8) | Cieniowanie per teksel | Teren i kamera | Przyjęte |
| [15](#d15) | Skala UI | Interfejs | Wycofane |
| [16](#d16) | Skala UI w opcjach | Interfejs | Proponowane |
| [27](#d27) | Szturm: przycisk w trakcie biegu | Interfejs | Przyjęte |
| [41](#d41) | Przycisk szczegółowych statystyk | Interfejs | Przyjęte |
| [13](#d13) | Rozkaz oddziału w walce (MP) | Ruch i walka | Przyjęte |
| [14](#d14) | Zwierzę na przekątnej | Ruch i walka | Przyjęte |
| [17](#d17) | Łucznicy bez trasy do celu | Ruch i walka | Przyjęte |
| [18](#d18) | Atak domu | Ruch i walka | Przyjęte |
| [19](#d19) | Strzelec za blisko domu | Ruch i walka | Przyjęte |
| [20](#d20) | Melee walczący z cywilem | Ruch i walka | Przyjęte |
| [21](#d21) | Wyprzedzenie celu idącego ukośnie | Ruch i walka | Przyjęte |
| [22](#d22) | Pomoc w oddziale melee | Ruch i walka | Przyjęte |
| [23](#d23) | Lądowanie pocisku | Ruch i walka | Przyjęte |
| [24](#d24) | Przeładowanie procarza przy domu | Ruch i walka | Warunkowe |
| [28](#d28) | Zamiana slotów w oddziale | Ruch i walka | Przyjęte |
| [31](#d31) | Takt logistyki tragarzy | Gospodarka | Przyjęte |
| [33](#d33) | Typ drzewa pod sadzonkę | Gospodarka | Przyjęte |
| [34](#d34) | Kolejność prac robotników | Gospodarka | Przyjęte |
| [35](#d35) | Takt przydziału robotników | Gospodarka | Przyjęte |
| [36](#d36) | Dojrzałe pole z misji | Gospodarka | Przyjęte |
| [37](#d37) | Pełna karczma | Gospodarka | Przyjęte |
| [38](#d38) | Kroki zadań bez pustych ticków | Gospodarka | Przyjęte |
| [40](#d40) | Pasek postępu szkoły od zakolejkowania | Gospodarka | Przyjęte |
| [2](#d2) | Fixed-point i hash stanu | Technika symulacji | Przyjęte |
| [3](#d3) | Skala mapy do 1024×1024 | Technika symulacji | Proponowane |
| [32](#d32) | Nadrabianie po przycięciu | Technika symulacji | Przyjęte |
| [10](#d10) | AI przeciwnika | Kierunki produktu | Przyjęte |
| [11](#d11) | Edytor map | Kierunki produktu | Kierunek |
| [12](#d12) | Mgła wojny | Kierunki produktu | Przyjęte |
| [42](#d42) | Grunt pod kamieniem | Kierunki produktu | Kierunek |
| [43](#d43) | Miękkie reguły rozgrywki | Kierunki produktu | Kierunek |
| [44](#d44) | Ruch: najpierw błąd portu | Kierunki produktu | Kierunek |
| [45](#d45) | Funkcje tylko z Remake'a z G1 i G3 | Kierunki produktu | Przyjęte |
| [46](#d46) | Rynek | Kierunki produktu | Kierunek |
| [47](#d47) | Zwalnianie z Remake'a (dismiss) | Kierunki produktu | Proponowane |
| [48](#d48) | Skrypty misji | Kierunki produktu | Przyjęte |
| [49](#d49) | Rozgrywka na mapach proceduralnych | Kierunki produktu | Kierunek |
| [50](#d50) | Wojsko 1:1 z Remake'iem na razie | Kierunki produktu | Przyjęte |
| [9](#d9) | Woda i ściśnięte zbocza przy zoomie 1 | Wycofane | Wycofane |
| [25](#d25) | Ruch wojska: tryb alternatywny | Wycofane | Wycofane |
| [26](#d26) | Ruch wojska: tryb `Flow` | Wycofane | Wycofane |
| [39](#d39) | Pasek postępu szkoły na starcie | Wycofane | Wycofane |

## Teren i kamera

<a id="d1"></a>
### #1 Kafle przejść i maski

**Remake:** gotowe kafle przejść (np. piach+ziemia: róg / krawędź / ćwiartka).
**U nas:** oryginalne kafle przejść i maski Remake'a tam, gdzie kafla brak; rodzaj terenu w wierzchołkach, kompozycja w shaderze. Mapy Remake'a wyglądają identycznie.
**Dlaczego:** dowolne połączenia rodzajów w nowych mapach i generatorze, gładsze przejścia.
**Status:** Przyjęte ([ADR-0004](../decisions/0004-terrain.md)).

<a id="d4"></a>
### #4 Model siatki

**Remake:** ID kafla + rogi per kafel + warstwy (niejednoznaczne).
**U nas:** logika (jednostki, domy, obiekty, przechodniość) na kaflach; dual grid tylko dla rodzaju terenu i wysokości, flagi kafla z 4 rogów, w cache.
**Dlaczego:** jedno źródło prawdy rodzaju, brak niezgodnych rogów; w edytorze maluje się rogi zamiast wybierać kafle.
**Status:** Przyjęte (ADR-0004).

<a id="d5"></a>
### #5 Przekątne układy rogów

**Remake:** przekątne układy rogów (A=D lub B=C) są spłaszczane do wariantu „3 rogi”, przez co jeden róg jest tracony.
**U nas:** przekątne układy rysowane maską, bez spłaszczania.
**Dlaczego:** dokładność wyglądu (D-2 z przeglądu terenu).
**Status:** Przyjęte (ADR-0004).

<a id="d6"></a>
### #6 Szum na krawędziach masek

**Remake:** maski przejść bez szumu.
**U nas:** opcjonalny szum na krawędziach masek dla par bez gotowego kafla; do czasu edytora map bez szumu.
**Dlaczego:** propozycja dla nowych i generowanych map (D-4).
**Status:** Warunkowe: odłożone do edytora map ([#11](#d11)); do tego czasu bez szumu (decyzja użytkownika).

<a id="d7"></a>
### #7 Skalowanie tekstur i zoom

**Remake:** kółko zmienia zoom mnożnikowo, o kilka procent na ząbek, bez animacji; zakres 0,01–8. (KaM 2000: bez zoomu, 1:1.)
**U nas:** nearest (każdy teksel jako blok pikseli, bez wygładzania) i zoom w krokach mnożnikowych jak w Remake'u, wokół kursora, bez animacji; kafel 40 px przy zoomie 1. Granice kamery, wzory kółka i klawiszy oraz TopPad: [camera.md](camera.md).
**Dlaczego:** ostre piksele, zgodne z cieniowaniem per teksel ([#8](#d8)); sharp bilinear odrzucony (decyzja użytkownika, sesja 8).
**Status:** Przyjęte i wdrożone; kafel 40 px do ponownej oceny razem ze sprite'ami obiektów mapy.

<a id="d8"></a>
### #8 Cieniowanie per teksel

**Remake:** przy wysokiej rozdzielczości liczy gradient światła na pikselu ekranu, więc jest gładki. (KaM 2000: kafel 32×32 1:1, gradient wypada na piksele tekstury.)
**U nas:** światło i zaciemnienie krawędzi mapy kwantyzowane per teksel kafla (jasność liczona w jego środku, interpolacja dwuliniowa z rogów), niezależnie od zoomu; to samo dla alfy rogów warstw przejść ([ADR-0006](../decisions/0006-terrain-appearance.md) pkt 6) i proponowane dla mgły wojny. Rogi mapy zaciemnione jednakowo; Remake maluje czarny cały trójkąt w kaflach prawym górnym i lewym dolnym (światło −1 na wszystkich wierzchołkach), a nasze zaciemnienie zostaje (decyzja użytkownika, sesja 6).
**Dlaczego:** wierność odczuciu KaM z 2000 r. zamiast artefaktu skalowania w Remake'u; spójny pikselowy styl.
**Status:** Przyjęte (decyzja użytkownika, sesja 3).

## Interfejs

<a id="d16"></a>
### #16 Skala UI w opcjach

**Remake:** UI 1:1, bez ustawienia skali.
**U nas:** ustawienie w opcjach: całkowita skala UI 1–4 (nearest), domyślnie 1.
**Dlaczego:** na 4K panel 1:1 jest mały. Remake wydaje się większy tylko dlatego, że nie obsługuje DPI (Windows przy 150% rozciąga i rozmywa okno); przy 100% panel ma ten sam rozmiar co nasz (sprawdzone przez użytkownika, sesja 26).
**Status:** Proponowane (użytkownik, sesja 26); niski priorytet.

<a id="d27"></a>
### #27 Szturm: przycisk w trakcie biegu

**Remake:** przycisk szturmu (i klawisz `X`) pozostaje aktywny w trakcie szturmu; kolejny klik nic nie robi dla biegnących członków.
**U nas:** po rozkazie szturmu przycisk i klawisz są wyszarzone na stały czas najdłuższego możliwego biegu (opóźnienie startu ostatniego rzędu + maksymalna wytrzymałość razy czas kroku szturmu, z danych reguł), liczony w tickach od ticka rozkazu; stan tylko w UI, po wczytaniu zapisu przycisk jest aktywny. Miejsce: `stormRunTicks()` / `StormCooldowns` w `game`.
**Dlaczego:** gracz widzi, kiedy można ponownie wydać szturm.
**Status:** Przyjęte (decyzja użytkownika, sesja 51).

<a id="d41"></a>
### #41 Przycisk szczegółowych statystyk

**Remake:** strona statystyk w grze ma przycisk „szczegółowe statystyki” (GUI 669, podpowiedź 1172), który przenosi do widoku wyników z menu głównego, czyli wychodzi z gry ([economy-g5-stats.md](../research/kam-remake/economy-g5-stats.md)).
**U nas:** przycisku nie ma i nie jest budowany; widok wyników należy do końca gry i powstanie później.
**Dlaczego:** wyjście z trwającej gry jednym kliknięciem nie pasuje do reszty gry.
**Status:** Przyjęte (decyzja właściciela, 2026-11-15).

## Ruch i walka

<a id="d13"></a>
### #13 Rozkaz oddziału w walce (MP)

**Remake:** blokadę rozkazów oddziału w walce sprawdza tylko UI; rozkaz wysłany tuż przed wejściem w walkę dociera po nim i wykonuje się częściowo (niewalczący odchodzą, walczący zostają).
**U nas:** blokadę sprawdza symulacja w chwili wykonania; rozkaz, który dotarł po wejściu w walkę, jest odrzucany w całości ([ADR-0009](../decisions/0009-movement.md) pkt 7). W grze jednoosobowej bez różnicy.
**Dlaczego:** jeden autorytet reguły, oddział się nie rozrywa.
**Status:** Przyjęte (decyzja użytkownika, sesja 14).

<a id="d14"></a>
### #14 Zwierzę na przekątnej

**Remake:** r16397: wejście na przekątną bez pauzy; zwierzę zawracające po tej samej przekątnej może ją zablokować innym na zawsze. Późniejszy Remake naprawia to ticiem bez ruchu przed każdą przekątną.
**U nas:** bez pauzy jak w r16397; tick bez ruchu tylko przy zawróceniu po przekątnej właśnie przebytej ([ADR-0009](../decisions/0009-movement.md) pkt 9).
**Dlaczego:** brak blokady bez widocznego zamierania zwierząt.
**Status:** Przyjęte (decyzja użytkownika, sesja 14).

<a id="d17"></a>
### #17 Łucznicy bez trasy do celu

**Remake:** rozkaz ataku łuczników, gdy nie ma trasy na zasięg strzału, jest porzucany bez sygnału ([combat-group.md](../research/kam-remake/combat-group.md) §1.3).
**U nas:** rozkaz porzucany tak samo, ale symulacja wysyła zdarzenie, a gra odtwarza dla własnej ręki dźwięk odmowy. Miejsce: `onRangedAttackNoRoute()` w `combat_policy` ([ADR-0011](../decisions/0011-combat.md) pkt 16).
**Dlaczego:** wada Remake'a: gracz nie wie, że rozkaz nie zadziałał.
**Status:** Przyjęte (decyzja użytkownika, sesja 28, 2026-10-24). Dotyczy też przeglądu w [#50](#d50).

<a id="d18"></a>
### #18 Atak domu

**Remake:** zadanie ataku domu zakończone z powodu odległości nie jest odnawiane; członkowie stoją bezczynnie przy żywym rozkazie ([combat-house-attack.md](../research/kam-remake/combat-house-attack.md) §5).
**U nas:** co 7 ticków, przy żywym wrogim domu, niewalczący członek bez zadania ataku dostaje rozkaz ataku domu ponownie. Miejsce: `houseAttackRetry()` (ADR-0011 pkt 16).
**Dlaczego:** wada Remake'a; różnica widoczna tylko jako brak bezczynnych żołnierzy.
**Status:** Przyjęte (decyzja użytkownika, sesja 28, 2026-10-24). Do przeglądu w [#50](#d50).

<a id="d19"></a>
### #19 Strzelec za blisko domu

**Remake:** strzelec bliżej niż 4 kafle od domu stoi 20 ticków i kończy zadanie (niedokończony kod, H §2.2); gracz musi go cofnąć ręcznie.
**U nas:** strzelec idzie na najbliższy kafel w odległości 4–10,99 i strzela; bez trasy zachowanie jak w Remake'u. Miejsce: `rangedTooCloseToHouse()` (ADR-0011 pkt 16).
**Dlaczego:** wada Remake'a; zmiana widoczna i pożądana.
**Status:** Przyjęte (decyzja użytkownika, sesja 28, 2026-10-24). Do przeglądu w [#50](#d50).

<a id="d20"></a>
### #20 Melee walczący z cywilem

**Remake:** wojownik walczący z cywilem nie zmienia przeciwnika na nadchodzącego wojownika, który bije go bez odpowiedzi ([combat-warrior.md](../research/kam-remake/combat-warrior.md) Q4).
**U nas:** co 6 ticków szuka wojownika w zasięgu i przełącza się na niego. Miejsce: `switchFromCivilian()` (ADR-0011 pkt 16).
**Dlaczego:** wada Remake'a; mała różnica widoczna.
**Status:** Przyjęte (decyzja użytkownika, sesja 28, 2026-10-24). Do przeglądu w [#50](#d50).

<a id="d21"></a>
### #21 Wyprzedzenie celu idącego ukośnie

**Remake:** predykcja pocisku mnoży prędkość celu po przekątnej przez 0,70, więc ją zaniża ([combat-projectiles.md](../research/kam-remake/combat-projectiles.md) §4).
**U nas:** dokładny wektor prędkości (mnożnik 1). Miejsce: `projectiles.predictDiagonal100 = 100` w `combat.json` (ADR-0011 pkt 16).
**Dlaczego:** błąd stałej w Remake'u; mała różnica widoczna.
**Status:** Przyjęte (decyzja użytkownika, sesja 28, 2026-10-24). Do przeglądu w [#50](#d50).

<a id="d22"></a>
### #22 Pomoc w oddziale melee

**Remake:** gdy w chwili czyszczenia listy napastników żaden członek nie walczy, lista jest czyszczona, a pomocnicy idący do drugiego wroga zawracają (G §4.4).
**U nas:** lista zostaje przez jedną kontrolę (5 ticków); czyszczona dopiero przy drugiej kolejnej kontroli bez walczących. Miejsce: `pruneOffender()` (ADR-0011 pkt 16).
**Dlaczego:** wada Remake'a: oddział porzuca drugiego wroga.
**Status:** Przyjęte (decyzja użytkownika, sesja 28, 2026-10-24). Do przeglądu w [#50](#d50).

<a id="d23"></a>
### #23 Lądowanie pocisku

**Remake:** zwierzę lub zwłoki przy punkcie lądowania „pochłaniają” pocisk (P §6).
**U nas:** hit-test pocisku pomija zwierzęta i umierające jednostki. Miejsce: `projectileHitTestSkips()` (ADR-0011 pkt 16).
**Dlaczego:** efekt uboczny hit-testu Remake'a; mała różnica widoczna.
**Status:** Przyjęte (decyzja użytkownika, sesja 28, 2026-10-24). Do przeglądu w [#50](#d50).

<a id="d24"></a>
### #24 Przeładowanie procarza przy domu

**Remake:** `Cycle` procarza w typie `Byte` może się przekręcić przy animacji krótszej niż 15 klatek, co daje bardzo długie celowanie (H §2.2, niezweryfikowane).
**U nas:** `Cycle` ograniczony od dołu do 0. Miejsce: `rangedHouseCycle()` (ADR-0011 pkt 16).
**Dlaczego:** błąd typu w Remake'u.
**Status:** Warunkowe (decyzja użytkownika, sesja 28, 2026-10-24): działa tylko, gdy dane `unit.dat` potwierdzą animację procarza krótszą niż 15 klatek. Do przeglądu w [#50](#d50).

<a id="d28"></a>
### #28 Zamiana slotów w oddziale

**Remake:** członek grupy dochodzący do slotu zajętego przez stojącego kolegę z tej samej grupy przepycha go (tryb standard2).
**U nas:** zamienia się z nim celami zamiast go przepychać.
**Dlaczego:** zwiad ruchu (sesja 30) wskazał pchanie stojących jako słaby punkt ([movement-recon](movement-recon/README.md)).
**Status:** Przyjęte (decyzja użytkownika, sesja 51: standard2 jedynym trybem). Do przeglądu w [#50](#d50).

## Gospodarka

<a id="d31"></a>
### #31 Takt logistyki tragarzy

**Remake:** logistyka gracza przydziela dostawy tylko w tickach `tick mod liczba_rąk = id_ręki`, więc wolny tragarz czeka do `liczba_rąk − 1` ticków; reakcja gospodarki zwalnia z liczbą graczy ([economy-logistics-assign.md](../research/kam-remake/economy-logistics-assign.md)).
**U nas:** logistyka każdego gracza w każdym ticku, przeliczana tylko po zmianie (nowa oferta lub popyt, wolny tragarz); budżet przydziałów na tick dopiero, gdy pomiar pokaże potrzebę.
**Dlaczego:** szybkość gospodarki nie zależy od liczby graczy; koszt ograniczony przeliczaniem po zmianie.
**Status:** Przyjęte (decyzja użytkownika, sesja 55).

<a id="d33"></a>
### #33 Typ drzewa pod sadzonkę

**Remake:** typ drzewa (trawa, żółta trawa, ziemia), od którego zależy, czy drwal sadzi i jaki gatunek, wynika z tabeli id kafla, a dla kafli spoza niej z reguły par czterech rogów ([economy-trees.md](../research/kam-remake/economy-trees.md) §2.4).
**U nas:** zawsze reguła par na rodzajach terenu w czterech wierzchołkach (model siatki, [#4](#d4)); na kaflach przejść gatunek lub możliwość sadzenia mogą wyjść inaczej.
**Dlaczego:** jedno źródło rodzaju terenu, spójnie z przechodniością.
**Status:** Przyjęte (decyzja użytkownika, sesja 59).

<a id="d34"></a>
### #34 Kolejność prac robotników

**Remake:** wolny robotnik bierze prace w kolejności: naprawy, plany domów, plany dróg, pól i winnic, place budowy domów ([economy-construction-assign.md](../research/kam-remake/economy-construction-assign.md) §2; KaM 2000 miał naprawy na końcu).
**U nas:** naprawy, plany domów, place budowy domów, potem plany dróg, pól i winnic; reszta jak w Remake'u (dotyczy tylko wolnych robotników, praca w toku nie jest porzucana).
**Dlaczego:** domy są ważniejsze od dróg: nadmiar zaplanowanych dróg nie wstrzymuje budowy domów.
**Status:** Przyjęte (decyzja użytkownika, sesja 64).

<a id="d35"></a>
### #35 Takt przydziału robotników

**Remake:** przydział prac budowlanych tylko w tickach `tick mod liczba_rąk = id_ręki`, więc wolny robotnik czeka do `liczba_rąk − 1` ticków ([economy-construction-assign.md](../research/kam-remake/economy-construction-assign.md) §3).
**U nas:** przydział każdego gracza w każdym ticku, jak logistyka tragarzy ([#31](#d31)).
**Dlaczego:** reakcja gospodarki niezależna od liczby graczy.
**Status:** Przyjęte (decyzja użytkownika, sesja 64).

<a id="d36"></a>
### #36 Dojrzałe pole z misji

**Remake:** zboże w etapie 5 i wino w etapie 3 dostają wiek tuż przed progiem: wyglądają na dojrzałe, ale do zbioru są dopiero po 1–200 ticków ([economy-g3-production.md](economy-g3-production.md) F5).
**U nas:** wiek 255: dojrzałe i do zbioru od razu; tylko pola ustawione przez misję, pole rosnące dojrzewa jak w Remake'u.
**Dlaczego:** wygląd wynika u nas z wieku, więc wiek Remake'a pokazywałby przez chwilę poprzedni etap.
**Status:** Przyjęte (decyzja użytkownika, sesja 86).

<a id="d37"></a>
### #37 Pełna karczma

**Remake:** jednostka wchodząca do karczmy bez wolnego miejsca przeskakuje do etapu ryby i, jeśli karczma ma rybę, a jednostka jest głodna, zjada ją bez miejsca (ryba znika, kondycja rośnie, bez animacji, a kondycja dalej spada) ([economy-g4-inn.md](../research/kam-remake/economy-g4-inn.md) Open).
**U nas:** jednostka bez wolnego miejsca od razu wychodzi bez jedzenia, jak przy niedostępnej karczmie, i między zadaniami szuka karczmy ponownie ([economy-g4-people.md](economy-g4-people.md) I7).
**Dlaczego:** błąd w kodzie Remake'a; zamierzone było wyjście z karczmy.
**Status:** Przyjęte (decyzja użytkownika, sesja 91: mechaniki mają być spójne, także gdy odchodzą od błędów Remake'a).

<a id="d38"></a>
### #38 Kroki zadań bez pustych ticków

**Remake:** każdy krok zadania w ticku po zakończeniu poprzedniego; w karczmie do ok. 5 ticków na wizytę, absolwent szkoły stoi tick na kaflu ulicy, pętla wychodzenia głodnego rusza od nowa w następnym ticku ([economy-g4-inn.md](../research/kam-remake/economy-g4-inn.md) §1–2, [economy-g4-school.md](../research/kam-remake/economy-g4-school.md) §3).
**U nas:** następny krok rusza w tym samym ticku, w którym skończył się poprzedni ([economy-g4-people.md](economy-g4-people.md), reguła „No tick per task step”).
**Dlaczego:** bez ukrytych opóźnień i ticków stania między krokami.
**Status:** Przyjęte (decyzja użytkownika, sesja 91).

<a id="d40"></a>
### #40 Pasek postępu szkoły od zakolejkowania

**Remake:** kod (`KM_HouseSchool.pas:293-305`) pokazuje 0 przez 10 ticków bezczynności na starcie szkolenia i przez 9 na końcu; właściciel widzi jednak w r16397 ruch paska od razu, a kod tego nie tłumaczy.
**U nas:** pasek liczy upływ całego szkolenia, od ticka zakolejkowania do wyjścia absolwenta, więc rusza od razu i dochodzi do pełna.
**Dlaczego:** zgodność z tym, co widać w grze, ponad odczyt kodu.
**Status:** Przyjęte (decyzja użytkownika, sesja 98); właściciel potwierdził w grze, że pasek działa 1:1 jak w r16397, więc odstępstwo dotyczy tylko odczytu kodu.

## Technika symulacji

<a id="d2"></a>
### #2 Fixed-point i hash stanu

**Remake:** floaty + kontrola tylko stanu RNG.
**U nas:** fixed-point + hash pełnego stanu.
**Dlaczego:** pewny determinizm, wykrywanie desynców.
**Status:** Przyjęte ([ADR-0002](../decisions/0002-simulation-core.md)).

<a id="d3"></a>
### #3 Skala mapy do 1024×1024

**Remake:** maks. 256×256.
**U nas:** do 1024×1024 (pathfinding hierarchiczny, render w chunkach).
**Dlaczego:** większe mapy.
**Status:** Proponowane.

<a id="d32"></a>
### #32 Nadrabianie po przycięciu

**Remake:** gdy klatka trwa dłużej, niż wynika z tempa, gra nadrabia zaległe ticki, do 101 na wywołanie; po długim przycięciu przyspiesza ponad nominał ([game-speed.md](../research/kam-remake/game-speed.md)).
**U nas:** najwyżej 0,5 s czasu gry na klatkę (5 ticków × mnożnik prędkości); zaległość ponad limit przepada, jak dziś przy x1 ([scenario-tests.md](scenario-tests.md) E5).
**Dlaczego:** bez skoku tempa po przycięciu i bez stanu zaległości; przy płynnej grze bez różnicy.
**Status:** Przyjęte ([ADR-0016](../decisions/0016-scenario-tests-game-speed.md)).

## Kierunki produktu

<a id="d10"></a>
### #10 AI przeciwnika

**Remake:** AI oparte na regułach w kodzie; parametry misji `SET_AI_*`.
**U nas:** jedno inteligentne AI jako kontroler gracza, wydające te same komendy co człowiek, deterministyczne. Jego postawa (np. tylko obrona, bez budowy miasta, harmonogram ataków: kiedy, czym, na co) to ustawienia misji; misje TSK i TPR dostają je z `SET_AI_*` (charakter, pozycje obronne, ataki, `NO_BUILD`), więc ich przebieg zostaje. Taktyka jest mądrzejsza niż w Remake'u: odpowiedź proporcjonalna do zagrożenia, pościg na smyczy do pozycji obronnej, bez wchodzenia pod wieże i łuczników bez przewagi, wsparcie sąsiednich pozycji; jednego łucznika nie da się już użyć do wywabienia oddziału w zasadzkę. Siła taktyki zależy od poziomu trudności. Mechanika jednostek i oddziałów zostaje jak w Remake'u (#50); zmienia się tylko to, jakie rozkazy wydaje komputer. Własny ADR przed implementacją.
**Dlaczego:** lepsze i testowalne AI; multiplayer i replay. Misje kampanii projektowano pod wabienie, więc właściciel przechodzi każdą przy zamykaniu fazy 5.
**Status:** Przyjęte (decyzja użytkownika, sesja 8; postawa z ustawień misji i taktyka: sesja 112). AI kampanii w fazie 5, strategia potyczek na mapach proceduralnych razem z generatorem.

<a id="d11"></a>
### #11 Edytor map

**Remake:** ręczne malowanie kafli i rodzajów terenu, obiekty pojedynczo, pędzle.
**U nas:** niedestrukcyjny stos warstw-generatorów z parametrami (wysokości, rzeki, góry i złoża, lasy, drobne obiekty), przeliczany po zmianie; ręczne narzędzia jak w Remake'u jako ostatnia warstwa wykończenia, której generatory nie nadpisują. Wymaga własnego formatu mapy.
**Dlaczego:** szybkie tworzenie dużych map.
**Status:** Kierunek przyjęty (decyzja użytkownika, sesja 8).

<a id="d12"></a>
### #12 Mgła wojny

**Remake:** statyczna: obszar raz odkryty zostaje widoczny na zawsze, razem z jednostkami i budynkami.
**U nas:** tryb mgły to ustawienie meczu: stała (jak w Remake'u) albo dynamiczna; kampania domyślnie stała, mapy proceduralne i multiplayer domyślnie dynamiczna. Dynamiczna: teren i budynki przeciwnika raz odkryte zostają widoczne (budynki w ostatnio widzianym stanie), jednostki przeciwnika tylko w bieżącym zasięgu widzenia, odkryty obszar poza nim jest wyszarzony, nie czarny. Mgła obowiązuje też AI; w kampanii misja wyłącza ją komputerowi, żeby zaplanowane ataki trafiały w gracza. Widoczność per gracz i kafel w dwóch stanach (odkryty, widoczny), czytana przez widok tylko do odczytu, bez flagi w encjach.
**Dlaczego:** więcej zwiadu i taktyki.
**Status:** Przyjęte (decyzja użytkownika, sesja 8; tryb meczu, budynki i AI kampanii: sesja 112). Implementacja w fazie 5.

<a id="d42"></a>
### #42 Grunt pod kamieniem

**Remake:** kopanie kamienia spłaszcza teren przy każdym kopnięciu.
**U nas:** nowe mapy (własny format, edytor, generator) pamiętają wysokość i rodzaj terenu pod złożem kamienia; góra kamienia nadpisuje wysokości tego gruntu, więc wykopanie jej odsłania zaprojektowaną równinę. Tylko kamień (węgiel zanika bez zmiany przechodniości, złoto i żelazo leżą w górach o stałej wysokości); stare mapy zostają przy mechanice Remake'a.
**Dlaczego:** unikamy nienaturalnej, często niezabudowywalnej dziury po kamieniu.
**Status:** Kierunek (sesja 84); odstępstwo do wpisania razem z formatem mapy, wpływ na G3 w [notatce sesji 84](../sessions/2026-11-11-economy-g3-impl-2.md).

<a id="d43"></a>
### #43 Miękkie reguły rozgrywki

**Remake:** reguły rozgrywki zaszyte w kodzie.
**U nas:** zachowanie jak w Remake'u, ale każda miękka reguła to jedna wymienna funkcja lub parametr danych.
**Dlaczego:** łatwe późniejsze zmiany reguł.
**Status:** Kierunek (decyzja właściciela).

<a id="d44"></a>
### #44 Ruch: najpierw błąd portu

**Remake:** punkt odniesienia dla ruchu jednostek.
**U nas:** przy problemach z ruchem najpierw szukamy błędu portu lub researchu; bez nowych mechanik (pasy, mapy kosztów).
**Dlaczego:** proste, lokalne reguły ruchu.
**Status:** Kierunek (decyzja właściciela). Zob. [#50](#d50).

<a id="d45"></a>
### #45 Funkcje tylko z Remake'a z G1 i G3

**Remake:** suwaki rozdziału towarów (KaM miał kartę dystrybucji), przełączniki przyjmowania w magazynie, koszarach i warsztacie zbroi, tryb „zabierz” z flagą „nie wywoź” w magazynie (prawy klik), tryby drwala (tylko ścinanie, tylko sadzenie).
**U nas:** wszystkie przyjęte w wersji Remake'a: suwaki i przełączniki w G5 ([ADR-0021](../decisions/0021-economy-g5.md)), tryb „zabierz” (właściciel, 2026-11-16), tryby drwala (właściciel, 2026-11-18).
**Dlaczego:** funkcje Remake'a wycięte z G1 i G3, wracają razem z panelami G5.
**Status:** Przyjęte.

<a id="d46"></a>
### #46 Rynek

**Remake:** rynek z wymianą towarów na żądanie.
**U nas:** G5 buduje rynek Remake'a; później przebudowa z nowym panelem i mechaniką, np. handel między graczami albo losowe „paczki” z konkretnymi ofertami.
**Dlaczego:** rynek Remake'a jako baza, bez przygotowywania się na przebudowę.
**Status:** Kierunek (sesja 103).

<a id="d47"></a>
### #47 Zwalnianie z Remake'a (dismiss)

**Remake:** cywil idzie do najbliższej szkoły i znika, z dymkiem `thDismiss`.
**U nas:** nie ma tego w KaM ani w G4 ([notatka G4](economy-g4-people.md) §11); kandydat.
**Dlaczego:** funkcja tylko z Remake'a.
**Status:** Proponowane; decyzja właściciela później.

<a id="d48"></a>
### #48 Skrypty misji

**Remake:** misje używają skryptów PascalScript.
**U nas:** bez portu PascalScript. Blokady budynków i kolejność odblokowań, cele misji, trudność i konfiguracja AI są własnością danych mapy / misji i zapisu (API, nie skrypty); nieliczne zdarzenia misji obu oryginalnych kampanii (TSK i TPR) opisuje mały deklaratywny format wyzwalaczy, importowany ze skryptów w czasie budowania. Inne kampanie Remake'a i mapy fanowskie nie są wspierane (działałyby bez skryptów albo wcale).
**Dlaczego:** brak interpretera skryptów, deterministyczne i testowalne dane misji.
**Status:** Przyjęte (decyzja właściciela, sesja 112).

<a id="d49"></a>
### #49 Rozgrywka na mapach proceduralnych

**Remake:** rozgrywka na ręcznie robionych mapach.
**U nas:** rozgrywka zbudowana wokół map generowanych proceduralnie przez zaawansowany edytor / generator (jak w Civilization VI); TSK i TPR zostają wiernymi kampaniami.
**Dlaczego:** powtarzalność rozgrywki bez ręcznej pracy nad mapami; zob. [#11](#d11).
**Status:** Kierunek przyjęty (sesja 112).

<a id="d50"></a>
### #50 Wojsko 1:1 z Remake'iem na razie

**Remake:** r16397: ruch i walka wojska według jego kodu.
**U nas:** ruch i walka wojska wracają do zachowania Remake'a r16397. Cofane: [#17](#d17), [#18](#d18), [#19](#d19), [#21](#d21), [#22](#d22), [#23](#d23), [#24](#d24), [#28](#d28) oraz nieudokumentowana różnica B15 (popchnięty żołnierz nie dostaje ponownie rozkazu); po cofnięciu ich wpisy przechodzą do „Wycofane”. Zostają [#13](#d13) (tylko multiplayer), [#14](#d14) (zwierzęta), [#20](#d20) (przyjęte, ale niezaimplementowane, więc działa jak w Remake'u) i różnice B12–B14 z ADR-ów ruchu i walki (przydział slotów, trasa bez cache'u, kolejność ciosów). Lista: [sim-differences.md](army-fidelity-recon/sim-differences.md).
**Dlaczego:** spójna baza przed dalszymi zmianami; zob. [#44](#d44).
**Status:** Przyjęte (decyzja właściciela, sesja 112); cofnięcia w sesji wojska (roadmapa).

## Wycofane

<a id="d9"></a>
**#9 Woda i ściśnięte zbocza przy zoomie 1.** Proponowane: woda jak w KaM 2000 (nearest, bez uśredniania dithera) przy każdym zoomie, z akceptacją pasów (mora) na ściśniętych zboczach ([water-dither-notes.md](water-dither-notes.md)). Wycofane (decyzja użytkownika, sesja 9): woda jak w Remake'u, w kodzie od sesji 10 (do wyjaśnienia: water-dither-notes.md:8 mówi „reguła wiążąca”).

<a id="d15"></a>
**#15 Skala UI.** Proponowane: całkowity współczynnik `S = max(1, min(floor(H/768), floor(W/1024)))`, nearest, z ręczną zmianą w opcjach ([ui.md](ui.md) E2). Wycofane (decyzja użytkownika, sesja 24): UI 1:1 jak w Remake'u, panel 224 px niezależnie od okna, kursor bez skalowania; zmiana kodu w sesji 25. Zob. [#16](#d16).

<a id="d25"></a>
**#25 Ruch wojska: tryb alternatywny.** Proponowane: ustawienie meczu `standard` / `alternatywny` z kandydatami z [movement-recon](movement-recon/README.md) (oddział nie rozłamuje się przy przeszkodach, szybciej formuje szyk). Wycofane (tryb usunięty w sesji 52, 2026-10-29); kod w historii gita.

<a id="d26"></a>
**#26 Ruch wojska: tryb `Flow` (v2).** Proponowane: trzecia wartość ustawienia meczu, oddział jako jeden organizm (sloty przydzielane raz na rozkaz, zamiany celów, wspólne pole marszu; [ADR-0013](../decisions/0013-flow-movement-mode.md), [raport sesji 33](../sessions/2026-10-24-std-movement-fidelity.md)). Wycofane (tryb usunięty w sesji 52, 2026-10-29); kod w historii gita.

<a id="d39"></a>
**#39 Pasek postępu szkoły na starcie.** Proponowane: w pierwszych 10 tickach pasek pokazuje 0% zamiast skoku z 80% ([economy-g4-people.md](economy-g4-people.md) S7). Wycofane (sesja 94): założenie było błędne, bo stan bezczynności szkoły czyści fazy pracy (`KM_Houses.pas:2447-2454`), więc w Remake pasek stoi na 0 w pierwszych 10 i ostatnich 9 tickach; pasek działa jak w Remake. Zob. [#40](#d40).

## Kandydaci do omówienia

Multiplayer (reconnect, obserwatorzy), paleta kolorów graczy, wyjście oddziału z wymuszonej walki (np. po stracie ponad połowy stanu; ryzyko: walka zamienia się w pościg); miejsce zmiany: predykat `mayAutoEngage` i bramka rozkazów ([ADR-0011](../decisions/0011-combat.md) pkt 16).

## Zachowane jak w r16397, bez numeru odstępstwa

- Friendly fire: pociski ranią własne i sojusznicze jednostki oraz domy, także przy ostrzale własnego zwarcia (`projectiles.friendlyFire`). Pomysł na później: wzmocnienie tej mechaniki, propozycja w [friendly-fire.md](friendly-fire.md).
- Szturm nieprzerywalny: rozkazy wydane w trakcie biegu czekają do jego końca (zamierzona mechanika).
