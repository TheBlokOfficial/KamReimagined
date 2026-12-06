# Rejestr odstępstw i kierunków produktu

Rejestr zmian względem KaM Remake r16397 oraz kierunków produktu. Decyduje właściciel projektu; numery są stałe (kod i ADR-y się na nie powołują), numerów 29 i 30 nie ma. Zasady: [CLAUDE.md](../../CLAUDE.md) (Project, Always / never) i [kontrakt](../../.claude/heliotrop/contract.md) (User decisions).

Część 1 zawiera odstępstwa w rozgrywce i kierunki produktu, czyli to, co gracz Remake'a zauważy i czym się przejmie; Część 2 zawiera zmiany techniczne i drobne: niewidoczne wnętrzności, poprawki błędów Remake'a o marginalnym skutku i detale wyglądu. Test, który je rozdziela: czy zmiana wpływa na decyzję gracza, strategię, regułę, na której polega, albo na to, jakim rodzajem gry jest ten projekt.

## Indeks

| # | Tytuł | Część | Podkategoria | Status |
|---|---|---|---|---|
| [3](#d3) | Skala mapy do 1024×1024 | Rozgrywka | | Proponowane |
| [10](#d10) | AI przeciwnika | Rozgrywka | | Przyjęte |
| [11](#d11) | Edytor map | Rozgrywka | | Kierunek |
| [12](#d12) | Mgła wojny | Rozgrywka | | Przyjęte |
| [16](#d16) | Skala UI w opcjach | Rozgrywka | | Przyjęte |
| [27](#d27) | Szturm: przycisk w trakcie biegu | Rozgrywka | | Przyjęte |
| [34](#d34) | Kolejność prac robotników | Rozgrywka | | Przyjęte |
| [41](#d41) | Przycisk szczegółowych statystyk | Rozgrywka | | Przyjęte |
| [42](#d42) | Grunt pod kamieniem | Rozgrywka | | Kierunek |
| [45](#d45) | Funkcje tylko z Remake'a z G1 i G3 | Rozgrywka | | Przyjęte |
| [46](#d46) | Rynek | Rozgrywka | | Kierunek |
| [47](#d47) | Zwalnianie z Remake'a (dismiss) | Rozgrywka | | Proponowane |
| [48](#d48) | Skrypty misji | Rozgrywka | | Przyjęte |
| [49](#d49) | Rozgrywka na mapach proceduralnych | Rozgrywka | | Kierunek |
| [50](#d50) | Wojsko 1:1 z Remake'iem na razie | Rozgrywka | | Przyjęte |
| [57](#d57) | Cele misji widoczne w grze | Rozgrywka | | Przyjęte |
| [65](#d65) | Cykl dnia i nocy | Rozgrywka | | Proponowane |
| [66](#d66) | Minimapa przycięta do odkrytego obszaru | Rozgrywka | | Przyjęte |
| [67](#d67) | Serwer multiplayer: lokalny i dedykowany | Rozgrywka | | Przyjęte |
| [68](#d68) | Dźwięk: czat głosowy | Rozgrywka | | Kierunek |
| [1](#d1) | Kafle przejść i maski | Techniczne | Teren i kamera | Przyjęte |
| [4](#d4) | Model siatki | Techniczne | Teren i kamera | Przyjęte |
| [5](#d5) | Przekątne układy rogów | Techniczne | Teren i kamera | Przyjęte |
| [6](#d6) | Szum na krawędziach masek | Techniczne | Teren i kamera | Warunkowe |
| [7](#d7) | Skalowanie tekstur i zoom | Techniczne | Teren i kamera | Przyjęte |
| [8](#d8) | Cieniowanie per teksel | Techniczne | Teren i kamera | Przyjęte |
| [13](#d13) | Rozkaz oddziału w walce (MP) | Techniczne | Ruch i walka | Przyjęte |
| [14](#d14) | Zwierzę na przekątnej | Techniczne | Ruch i walka | Przyjęte |
| [20](#d20) | Melee walczący z cywilem | Techniczne | Ruch i walka | Przyjęte |
| [31](#d31) | Takt logistyki tragarzy | Techniczne | Gospodarka | Przyjęte |
| [33](#d33) | Typ drzewa pod sadzonkę | Techniczne | Gospodarka | Przyjęte |
| [35](#d35) | Takt przydziału robotników | Techniczne | Gospodarka | Przyjęte |
| [36](#d36) | Dojrzałe pole z misji | Techniczne | Gospodarka | Przyjęte |
| [37](#d37) | Pełna karczma | Techniczne | Gospodarka | Przyjęte |
| [38](#d38) | Kroki zadań bez pustych ticków | Techniczne | Gospodarka | Przyjęte |
| [40](#d40) | Pasek postępu szkoły od zakolejkowania | Techniczne | Gospodarka | Przyjęte |
| [2](#d2) | Fixed-point i hash stanu | Techniczne | Technika symulacji | Przyjęte |
| [32](#d32) | Nadrabianie po przycięciu | Techniczne | Technika symulacji | Przyjęte |
| [43](#d43) | Miękkie reguły rozgrywki | Techniczne | Technika symulacji | Kierunek |
| [44](#d44) | Ruch: najpierw błąd portu | Techniczne | Technika symulacji | Kierunek |
| [51](#d51) | Napis pod logo i wersja | Techniczne | Menu i ekrany | Przyjęte |
| [52](#d52) | Opcje ekranu | Techniczne | Menu i ekrany | Przyjęte |
| [53](#d53) | Tekstura tła przycisków | Techniczne | Menu i ekrany | Przyjęte |
| [54](#d54) | Zmiana rozmiaru okna na żywo | Techniczne | Menu i ekrany | Przyjęte |
| [55](#d55) | Sortowanie zapisów po dacie | Techniczne | Menu i ekrany | Przyjęte |
| [56](#d56) | Siatka strony opcji | Techniczne | Menu i ekrany | Przyjęte |
| [58](#d58) | Wynik misji bez opóźnienia | Techniczne | Menu i ekrany | Przyjęte |
| [59](#d59) | Aktywna pauza | Techniczne | Menu i ekrany | Przyjęte |
| [60](#d60) | Wolni tragarze i budowniczowie na stronie statystyk | Techniczne | Menu i ekrany | Przyjęte |
| [61](#d61) | Wciśnięte zakładki zamiast strzałki powrotu | Techniczne | Menu i ekrany | Przyjęte |
| [69](#d69) | Opis kampanii przewijany bez zaznaczania | Techniczne | Menu i ekrany | Przyjęte |
| [9](#d9) | Woda i ściśnięte zbocza przy zoomie 1 | Wycofane | | Wycofane |
| [15](#d15) | Skala UI | Wycofane | | Wycofane |
| [17](#d17) | Łucznicy bez trasy do celu | Wycofane | | Wycofane |
| [18](#d18) | Atak domu | Wycofane | | Wycofane |
| [19](#d19) | Strzelec za blisko domu | Wycofane | | Wycofane |
| [21](#d21) | Wyprzedzenie celu idącego ukośnie | Wycofane | | Wycofane |
| [22](#d22) | Pomoc w oddziale melee | Wycofane | | Wycofane |
| [23](#d23) | Lądowanie pocisku | Wycofane | | Wycofane |
| [24](#d24) | Przeładowanie procarza przy domu | Wycofane | | Wycofane |
| [25](#d25) | Ruch wojska: tryb alternatywny | Wycofane | | Wycofane |
| [26](#d26) | Ruch wojska: tryb `Flow` | Wycofane | | Wycofane |
| [28](#d28) | Zamiana slotów w oddziale | Wycofane | | Wycofane |
| [39](#d39) | Pasek postępu szkoły na starcie | Wycofane | | Wycofane |

# Część 1: Odstępstwa w rozgrywce

<a id="d3"></a>
### #3 Skala mapy do 1024×1024

**Remake:** maks. 256×256.
**U nas:** do 1024×1024 (pathfinding hierarchiczny, render w chunkach).
**Dlaczego:** większe mapy.
**Status:** Proponowane.

<a id="d10"></a>
### #10 AI przeciwnika

**Remake:** AI oparte na regułach w kodzie; parametry misji `SET_AI_*`.
**U nas:** jedno inteligentne AI jako kontroler gracza, wydające te same komendy co człowiek, deterministyczne. Jego postawa (np. tylko obrona, bez budowy miasta, harmonogram ataków: kiedy, czym, na co) to ustawienia misji; misje TSK i TPR dostają je z `SET_AI_*` (charakter, pozycje obronne, ataki, `NO_BUILD`), więc ich przebieg zostaje. Taktyka jest mądrzejsza niż w Remake'u: odpowiedź proporcjonalna do zagrożenia, pościg na smyczy do pozycji obronnej, bez wchodzenia pod wieże i łuczników bez przewagi, wsparcie sąsiednich pozycji; jednego łucznika nie da się już użyć do wywabienia oddziału w zasadzkę. Poziomów trudności nie ma: każdy komputerowy gracz ma to samo AI. Mechanika jednostek i oddziałów zostaje jak w Remake'u (#50); zmienia się tylko to, jakie rozkazy wydaje komputer. Własny ADR przed implementacją.
**Dlaczego:** lepsze i testowalne AI; multiplayer i replay. Misje kampanii projektowano pod wabienie, więc właściciel przechodzi każdą przy zamykaniu fazy 5.
**Wymienne AI (kierunek, sesja 147):** AI jest w roli gracza i ma dokładnie ten sam interfejs interakcji z grą co
człowiek: odczyt świata tymi samymi zapytaniami (związanymi mgłą) i te same komendy. Konkretne AI to wymienne
kontrolery za tym interfejsem: najpierw klasyczne AI kampanii (zachowanie z `SET_AI_*`), później mądrzejsze AI potyczek;
misja albo lobby wybiera kontroler dla ręki. Interfejs powstaje z potrzeb AI klasycznego; wspólne klocki (oddziały,
planowanie budowy, wybór celu) jako biblioteka dla obu.
**AI jako gracz (sesja 152):** każde AI, także klasyczne, liczy się poza symulacją tylko tam, gdzie jest władza gry
(serwer: lokalny w grze albo dedykowany), a jego komendy idą do kolejki, sieci i replayu jak komendy człowieka.
Inaczej niż w Remake'u, gdzie AI liczy się w ticku na każdym kliencie i wydaje rozkazy z pominięciem komend. AI nie
musi być deterministyczne, replay i zapisy nie zależą od wersji AI; komendy AI dochodzą 1–2 ticki później. Cały stan
kontrolera da się zapisać i odtworzyć: jest w zapisie gry, a przy serwerze lokalnym host rozsyła co kilka sekund punkt
kontrolny, od którego nowy host wznawia AI po wypadnięciu starego (migracja w fazie multiplayer, #67). Brakujące
rozkazy klasycznego AI stają się zwykłymi komendami gracza. ADR-0030 przepisany pod ten model (sesja 153).
**Docelowe AI na pierwszym planie (sesja 153):** fokus to docelowe AI potyczek budowane od zera; kampanie są
poligonem, nie celem. Klasyczne AI dostaje tylko fundament i ekonomię armii (S0a–S4) jako ogólną bibliotekę, która nie
może wiązać przyszłego projektu; taktyka, burmistrz i budowa miasta powstaną jako klocki docelowego AI, a kampania
dostanie je skonfigurowane z ustawień misji. Skrypty kampanii tylko tam, gdzie misja bez nich się psuje.
**Status:** Przyjęte (decyzja użytkownika, sesja 8; postawa z ustawień misji i taktyka: sesja 112; bez poziomów trudności: sesja 141; wymienne kontrolery: sesja 147; AI jako gracz: sesja 152). AI kampanii w fazie 5, strategia potyczek na mapach proceduralnych razem z generatorem.

<a id="d11"></a>
### #11 Edytor map

**Remake:** ręczne malowanie kafli i rodzajów terenu, obiekty pojedynczo, pędzle.
**U nas:** niedestrukcyjny stos warstw-generatorów z parametrami (wysokości, rzeki, góry i złoża, lasy, drobne obiekty), przeliczany po zmianie; ręczne narzędzia jak w Remake'u jako ostatnia warstwa wykończenia, której generatory nie nadpisują. Wymaga własnego formatu mapy.
**Dlaczego:** szybkie tworzenie dużych map.
**Status:** Kierunek przyjęty (decyzja użytkownika, sesja 8).

<a id="d12"></a>
### #12 Mgła wojny

**Remake:** statyczna: obszar raz odkryty zostaje widoczny na zawsze, razem z jednostkami i budynkami.
**U nas:** tryb mgły to ustawienie meczu: klasyczna (jak w Remake'u) albo dynamiczna (domyślna); kampania domyślnie klasyczna, mapy proceduralne i multiplayer dynamiczna. Dynamiczna ma dwie warstwy: odkryty teren zostaje na stałe, a bieżący zasięg widzenia jednostek pokazuje to, co dzieje się teraz. Ukończony budynek widzi tylko wtedy, gdy w środku jest jego przypisany robotnik, z całego obrysu i promieniem 6 dla każdego typu (w Remake'u ukończony dom widzi zawsze, promieniem z `houses.dat`, 10–18); plac budowy nic nie widzi. Budynek bez robotnika (magazyn, szkoła, karczma, koszary, ratusz) jest ślepy; słudzy i budowniczowie wchodzący i wychodzący nic nie zmieniają. Promień 6 to dom i pas wokół: przy 10–13 magazyn, szkoła i karczma odkrywały kilkakrotność zasięgu cywila i mocno migały, gdy wchodzili i wychodzili tragarze. Złagodzenie migania to płynne odkrywanie (niżej), bez pamięci widzenia po wyjściu, bo myliłaby gracza. Planowany wyjątek, jeszcze niezaimplementowany (wieży nie ma w symulacji): wieża z rekrutem w środku widzi około 1,5 raza dalej niż żołnierz (13–14 zamiast 9; Remake: 18). Własne budynki są zawsze pokazane na żywo (także zburzenie), na szarym polu wyszarzone jak plany; zamrożony ostatnio widziany stan dotyczy tylko cudzych. Odkryty obszar poza zasięgiem jest delikatnie wyszarzony, nie czarny; jednostek przeciwnika tam nie widać, a budynki, drzewa, drogi i pola widać w ostatnio widzianym stanie. Rozkazy nie zdradzają, co jest pod mgłą: atak tylko na znane budynki, rozkaz marszu i punkty zbiórki na nieodkrytym (w dynamicznej: niewidocznym) terenie zawsze przyjęte, bez sprawdzania przejścia (w Remake'u te sprawdzenia pozwalały wymacać budynki i przeszkody). Plany domów, dróg i pól można stawiać na każdym odkrytym polu, także szarym (tylko nieodkryte są odrzucane); na szarych znaczniki, przyjęcie rozkazu i strzałka marszu czytają ostatnio widziany stan terenu, nie żywy, więc nic nie zdradzają; plan sprzeczny z prawdziwym stanem zostaje, dopóki pole nie stanie się widoczne (albo dojdzie do niego robotnik), i wtedy jest usuwany jak dziś zablokowany plan. Krawędzie mgły są wygładzone per teksel, z przekątną wybieraną osobno dla każdego kafla, jak per-teksel światło terenu z #8, więc nie mają schodków. Mgła jest czystą nakładką: wszystko (teren, domy, drzewa, kamienie, jednostki) jest rysowane, a potem zacieniane, i każdy piksel bierze mgłę gruntu pod sobą; drzewa nie mają osobnej reguły. Narożnik mgły jest oświetlony tylko wtedy, gdy każde pole wokół niego jest widoczne (odkryte), jak w Remake'u. Jedna reguła „wierzchołek oświetlony” obowiązuje wszędzie (decyzja właściciela, 2026-12-04): dom jest na żywo, dopóki oświetlony jest którykolwiek wierzchołek jego zasięgu widoku (obrys plus rzędy sięgające sprite'a w górę), inaczej staje się zapamiętanym duchem; obiekt mapy (drzewo itp.) jest na żywo, dopóki oświetlony jest jego wierzchołek kotwiczący (lewy górny róg pola), i tylko wtedy gra się animacja ścięcia drzewa. Rozkaz ataku na ducha zburzonego domu staje się marszem do wejścia, a po dojściu zapis znika. Drwale, kamieniarze i górnicy działają na prawdziwym świecie, jak w Remake'u; szare pole pokazuje stan ostatnio widziany z pamięci terenu (wysokości i rodzaje wierzchołków też). Robotnik nie czeka z dymkiem „?” i nie zawraca z powodu szarego zasobu. Odkrywanie animowane: warianty do wyboru na żywo w tymczasowym panelu (domyślnie oba przejścia płynnie 0,25 s), po wyborze właściciela zostaje jeden. Mgła obowiązuje też AI; w kampanii misja wyłącza ją komputerowi, żeby zaplanowane ataki trafiały w gracza. Projekt: [fog-of-war.md](fog-of-war.md).
**Dlaczego:** więcej zwiadu i taktyki; bez wymacywania mapy rozkazami.
**Status:** Przyjęte (decyzja użytkownika, sesja 8; tryb meczu, budynki i AI kampanii: sesja 112; dwie warstwy, widzenie budynków, pamięć mapy, rozkazy bez wycieków, animacja: sesja 140; plany na odkrytym, także szarym, sprawdzane względem ostatnio widzianego terenu: sesja 141; budynek widzi tylko z kimś w środku, plac budowy nic, własne budynki na żywo i wyszarzone: sesja 143; promień budynków 6: 2026-12-03; mgła jako nakładka i reguła oświetlonego wierzchołka dla domów i drzew: 2026-12-04). Implementacja w fazie 5.

<a id="d16"></a>
### #16 Skala UI w opcjach

**Remake:** UI 1:1, bez ustawienia skali.
**U nas:** ustawienie w opcjach: skala UI ×1 albo ×1,5 (ostre skalowanie: ×2 nearest, potem liniowo do ×1,5), domyślnie Auto: skala Windows 150% i więcej daje ×1,5, wspólna dla menu głównego i interfejsu w grze.
**Dlaczego:** na 4K panel 1:1 jest mały. Remake wydaje się większy tylko dlatego, że nie obsługuje DPI (Windows przy 150% rozciąga i rozmywa okno); przy 100% panel ma ten sam rozmiar co nasz (sprawdzone przez użytkownika, sesja 26).
**Status:** Przyjęte (użytkownik, sesja 26; zakres ×1–×3: sesja 139; ×1 i ×1,5 oraz Auto: sesja 139 po próbie na 4K).

<a id="d27"></a>
### #27 Szturm: przycisk w trakcie biegu

**Remake:** przycisk szturmu (i klawisz `X`) pozostaje aktywny w trakcie szturmu; kolejny klik nic nie robi dla biegnących członków.
**U nas:** po rozkazie szturmu przycisk i klawisz są wyszarzone na stały czas najdłuższego możliwego biegu (opóźnienie startu ostatniego rzędu + maksymalna wytrzymałość razy czas kroku szturmu, z danych reguł), liczony w tickach od ticka rozkazu; stan tylko w UI, po wczytaniu zapisu przycisk jest aktywny. Miejsce: `stormRunTicks()` / `StormCooldowns` w `game`.
**Dlaczego:** gracz widzi, kiedy można ponownie wydać szturm.
**Status:** Przyjęte (decyzja użytkownika, sesja 51).

<a id="d34"></a>
### #34 Kolejność prac robotników

**Remake:** wolny robotnik bierze prace w kolejności: naprawy, plany domów, plany dróg, pól i winnic, place budowy domów ([economy-construction-assign.md](../research/kam-remake/economy-construction-assign.md) §2; KaM 2000 miał naprawy na końcu).
**U nas:** naprawy, plany domów, place budowy domów, potem plany dróg, pól i winnic; reszta jak w Remake'u (dotyczy tylko wolnych robotników, praca w toku nie jest porzucana).
**Dlaczego:** domy są ważniejsze od dróg: nadmiar zaplanowanych dróg nie wstrzymuje budowy domów.
**Status:** Przyjęte (decyzja użytkownika, sesja 64).

<a id="d41"></a>
### #41 Przycisk szczegółowych statystyk

**Remake:** strona statystyk w grze ma przycisk „szczegółowe statystyki” (GUI 669, podpowiedź 1172), który przenosi do widoku wyników z menu głównego, czyli wychodzi z gry ([economy-g5-stats.md](../research/kam-remake/economy-g5-stats.md)).
**U nas:** przycisku nie ma i nie jest budowany; widok wyników należy do końca gry i powstanie później.
**Dlaczego:** wyjście z trwającej gry jednym kliknięciem nie pasuje do reszty gry.
**Status:** Przyjęte (decyzja właściciela, 2026-11-15).

<a id="d42"></a>
### #42 Grunt pod kamieniem

**Remake:** kopanie kamienia spłaszcza teren przy każdym kopnięciu.
**U nas:** nowe mapy (własny format, edytor, generator) pamiętają wysokość i rodzaj terenu pod złożem kamienia; góra kamienia nadpisuje wysokości tego gruntu, więc wykopanie jej odsłania zaprojektowaną równinę. Tylko kamień (węgiel zanika bez zmiany przechodniości, złoto i żelazo leżą w górach o stałej wysokości); stare mapy zostają przy mechanice Remake'a.
**Dlaczego:** unikamy nienaturalnej, często niezabudowywalnej dziury po kamieniu.
**Status:** Kierunek (sesja 84); odstępstwo do wpisania razem z formatem mapy, wpływ na G3 w notatce sesji 84.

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
**U nas:** ruch i walka wojska wracają do zachowania Remake'a r16397. Cofane: [#17](#d17), [#18](#d18), [#19](#d19), [#21](#d21), [#22](#d22), [#23](#d23), [#24](#d24), [#28](#d28) oraz nieudokumentowana różnica B15 (popchnięty żołnierz nie dostaje ponownie rozkazu); po cofnięciu ich wpisy przechodzą do „Wycofane”. Zostają [#13](#d13) (tylko multiplayer), [#14](#d14) (zwierzęta), [#20](#d20) (przyjęte, ale niezaimplementowane, więc działa jak w Remake'u) i różnice B12–B14 z ADR-ów ruchu i walki (przydział slotów, trasa bez cache'u, kolejność ciosów). Lista: sim-differences.md.
**Dlaczego:** spójna baza przed dalszymi zmianami; zob. [#44](#d44).
**Status:** Przyjęte (decyzja właściciela, sesja 112); cofnięcia w sesji wojska (`docs/status.md`).

<a id="d57"></a>
### #57 Cele misji widoczne w grze

**Remake:** cele misji widać tylko przed startem; w trakcie gry gracz ich nie sprawdzi.
**U nas:** lista celów z postępem (np. „Zniszcz koszary: 3 z 5”) dostępna w trakcie gry, w menu pauzy lub na panelu; sam tekst w istniejących elementach, bez nowej grafiki. Cele są ogólnymi warunkami (liczba rzeczy z zestawu u gracza porównana z N, wynik innego gracza, czas; łączone przez „wszystkie” i „dowolny”), a cele z `.dat` są ich gotowymi przypadkami ([notatka](mission-goals-end.md)).
**Dlaczego:** gracz powinien wiedzieć, co ma osiągnąć i ile mu zostało.
**Status:** Przyjęte (decyzja właściciela, sesja 131); plasterek po ekranie końca misji.

<a id="d65"></a>
### #65 Cykl dnia i nocy

**Remake:** brak cyklu dnia i nocy (do potwierdzenia researchem, gdy temat ruszy).
**U nas:** opcja meczu, domyślnie wyłączona. Noc krótsza od dnia, np. 20 min dnia i 10 min nocy, z ok. minutowym świtem i zmierzchem (proporcje do ustalenia). W nocy zasięg widzenia wszystkich jednostek wynosi ok. 2/3, zmienia się skokowo o całe kafle i jest liczony z numeru ticku, więc deterministycznie. Ma znaczenie taktyczne w grze sieciowej; wieża zyskuje na wartości. Wizualnie: globalna korekta koloru w shaderze (przyciemnienie z chłodnym odcieniem); proceduralna poświata (addytywny radialny gradient) przy drzwiach i w miejscach z ogniem w istniejących animacjach domów (np. kuźnia, piekarnia); pozycje świateł jako dane per typ domu, bez nowych grafik. Do sprawdzenia, czy sprite'y domów mają pochodnie.
**Dlaczego:** klimat i taktyka w grze sieciowej.
**Status:** Proponowane (pomysł właściciela, 2026-12-03; tylko do omówienia, nie przyjęty).

<a id="d66"></a>
### #66 Minimapa przycięta do odkrytego obszaru, drogi bez właściciela

**Remake:** minimapa 176×176 pokazuje całą mapę (piksel na pole, skalowanie z zachowaniem proporcji, odświeżana co 10
ticków); gracz od razu widzi rozmiar mapy i swoje położenie. Drogi i budynki mają kolor właściciela, pól zboża i wina
nie rysuje. Własność dróg i pól nie ma skutków w rozgrywce (rolnik pracuje na każdym polu, po drogach chodzi każdy)
([research](../research/kam-remake/minimap.md)).
**U nas:** minimapa pokazuje prostokąt obejmujący odkryty obszar gracza z marginesem i rośnie w miarę odkrywania, jak w
Cywilizacji: zawsze cały odkryty obszar naraz. Szczegół pola jest stały (każde pole to jednolity, ostry kwadrat w średnim
kolorze swojej grafiki, więc przejścia dają kafle przejściowe mapy, plus cieniowanie rzeźby z wysokości; płynne kolory z
narożników odrzucone w sesji 150 jako rozmyte), a obraz jest skalowany do panelu; krótszy bok kadru dopełnia czerń
nieodkrytego terenu. Kadr ma margines i minimalny rozmiar (na start 4 pola i 32×32, wartości w pliku danych do strojenia w grze), więc
przy jednej odkrytej kratce minimapa nie pokazuje jednej kratki na cały panel; kadr rośnie skokiem tylko wtedy, gdy
odkryty obszar z niego wyjdzie, i nigdy się nie kurczy ([ADR-0032](../decisions/0032-minimap.md)).
Minimapa pokazuje to co mapa przy mgle: nieodkryte czarne, szare z pamięci terenu (S9), wrogie domy z pamięci (S6),
wrogie jednostki tylko na widocznych polach; w trybie klasycznym jak w Remake'u. Drogi nie mają logicznego właściciela (w
symulacji już go nie mają) i na minimapie mają jeden neutralny kolor ciepłego szarego bruku (`#6F6B63`, sesja 151), różny od szarych
kolorów graczy (Grey `#838383`, Black `#1B1B1B`, White); drogi w kolorze właściciela jak w Remake'u czekają w backlogu.
Jednostki: tylko wojsko jako piksele, cywile pominięci (sesja 151: tragarze na drogach zasłaniali drogi). Pola zboża i wina jak w Remake'u
niewidoczne. Zwierzęta (stoją na wierzchołkach i nie mają funkcji w rozgrywce) mają warstwę, ale domyślnie wyłączoną.
Kamera trzyma się tej samej reguły: jej środek nie wychodzi poza kadr minimapy, a teren poza mapą jest czarny jak
nieodkryty, więc ani przewijanie, ani oddalenie nie zdradza krawędzi mapy; zoom bez zmian, w trybie klasycznym i dla
widza cała mapa. Kierunek na później (właściciel, sesja 151): bez kropek jednostek w ogóle; oddziały jako znacznik z oryginalnego sprite'a flagi oddziału w
kolorze właściciela (bez nowych grafik), cywile pominięci, kolor gracza niosą domy i znaczniki.
**Dlaczego:** rozmiar mapy i własne położenie są wiedzą zdobywaną zwiadem, jak reszta mgły; kolor właściciela na
drogach sugerował własność, której nie ma.
**Status:** Przyjęte (decyzja właściciela, sesja 146; ostre piksele, zwierzęta i kamera w sesji 150). Realizacja w fazie 5 po mgle S9: najpierw prosta wersja do
oceny w grze, dodatki (znaczniki oddziałów, sygnał ataku, animacja kadru) po ocenie.

<a id="d67"></a>
### #67 Serwer multiplayer: lokalny i dedykowany

**Remake:** gracz tworzy serwer z poziomu gry; jest też osobny build serwera dedykowanego, na którym pierwszy gracz,
który wejdzie, zostaje hostem i jest nim, dopóki na serwerze siedzi. Po jego wyjściu hosta dostaje ktoś inny, a gdy
nikogo nie ma, serwer jest pusty i prawdopodobnie wraca do stanu początkowego (kogo wybiera i czy reset jest pełny,
potwierdzi research przed projektem multiplayera).
**U nas:** to samo, dwie formy. Serwer lokalny tworzony z gry, jak w Remake'u. Osobny build serwera w osobnym folderze,
sama konsola, stawiany obok gry; pierwszy gracz, który na niego wejdzie, zostaje hostem na czas pobytu na serwerze i
ma uprawnienia do zmiany mapy, ustawień i podobnych rzeczy.
**Dlaczego:** zgodne z Remake'iem; zapisane jako kierunek produktu przed projektem multiplayera.
**Status:** Przyjęte (kierunek właściciela, sesja 147). Realizacja razem z multiplayerem.

<a id="d68"></a>
### #68 Dźwięk: czat głosowy

**Remake:** brak czatu głosowego.
**U nas:** dźwięk przygotowany pod przyszły czat głosowy: mikrofon w tym samym backendzie co odtwarzanie (miniaudio), mikser strumieni PCM, wątek audio poza symulacją, później Opus oraz redukcja echa i szumu (nowe zależności, każda za zgodą w zleceniu). Głos idzie osobnym, zawodnym kanałem, nie przez komendy lockstepu.
**Dlaczego:** czat głosowy w multiplayerze bez wpływu na determinizm symulacji.
**Status:** Kierunek (przeniesiony z dawnej roadmapy, sesja 157). Realizacja razem z multiplayerem.

# Część 2: Zmiany techniczne i drobne

## Teren i kamera

<a id="d1"></a>
### #1 Kafle przejść i maski

**Remake:** gotowe kafle przejść (np. piach+ziemia: róg / krawędź / ćwiartka).
**U nas:** oryginalne kafle i maski Remake'a tam, gdzie kafla brak; rodzaj terenu w wierzchołkach, kompozycja w shaderze; mapy Remake'a wyglądają identycznie. Dlaczego: dowolne połączenia rodzajów w nowych mapach, gładsze przejścia.
**Status:** Przyjęte ([ADR-0004](../decisions/0004-terrain.md)).

<a id="d4"></a>
### #4 Model siatki

**Remake:** ID kafla + rogi per kafel + warstwy (niejednoznaczne).
**U nas:** logika na kaflach; dual grid tylko dla rodzaju terenu i wysokości, flagi kafla z 4 rogów, w cache. Dlaczego: jedno źródło prawdy rodzaju, brak niezgodnych rogów; w edytorze maluje się rogi.
**Status:** Przyjęte (ADR-0004).

<a id="d5"></a>
### #5 Przekątne układy rogów

**Remake:** przekątne układy rogów (A=D lub B=C) są spłaszczane do wariantu „3 rogi”, jeden róg jest tracony.
**U nas:** rysowane maską, bez spłaszczania (D-2 z przeglądu terenu).
**Status:** Przyjęte (ADR-0004).

<a id="d6"></a>
### #6 Szum na krawędziach masek

**Remake:** maski przejść bez szumu.
**U nas:** opcjonalny szum na krawędziach masek dla par bez gotowego kafla (D-4); do czasu edytora map bez szumu.
**Status:** Warunkowe: odłożone do edytora map ([#11](#d11)); do tego czasu bez szumu (decyzja użytkownika).

<a id="d7"></a>
### #7 Skalowanie tekstur i zoom

**Remake:** kółko zmienia zoom mnożnikowo, o kilka procent na ząbek, bez animacji; zakres 0,01–8. (KaM 2000: bez zoomu, 1:1.)
**U nas:** nearest (każdy teksel jako blok pikseli) i zoom w krokach mnożnikowych jak w Remake'u, wokół kursora, bez animacji; kafel 40 px przy zoomie 1. Granice kamery, wzory kółka i klawiszy oraz TopPad: [camera.md](camera.md). Dlaczego: ostre piksele, zgodne z [#8](#d8); sharp bilinear odrzucony (decyzja użytkownika, sesja 8).
**Status:** Przyjęte i wdrożone; kafel 40 px do ponownej oceny razem ze sprite'ami obiektów mapy.

<a id="d8"></a>
### #8 Cieniowanie per teksel

**Remake:** przy wysokiej rozdzielczości liczy gradient światła na pikselu ekranu, więc jest gładki. (KaM 2000: kafel 32×32 1:1, gradient wypada na piksele tekstury.)
**U nas:** światło i zaciemnienie krawędzi mapy kwantyzowane per teksel kafla (jasność w jego środku, interpolacja dwuliniowa z rogów), niezależnie od zoomu; to samo dla alfy rogów warstw przejść ([ADR-0006](../decisions/0006-terrain-appearance.md) pkt 6) i proponowane dla mgły wojny. Rogi mapy zaciemnione jednakowo; Remake maluje czarny cały trójkąt w kaflach prawym górnym i lewym dolnym, a nasze zaciemnienie zostaje (decyzja użytkownika, sesja 6). Dlaczego: wierność odczuciu KaM z 2000 r., spójny pikselowy styl.
**Status:** Przyjęte (decyzja użytkownika, sesja 3).

## Ruch i walka

<a id="d13"></a>
### #13 Rozkaz oddziału w walce (MP)

**Remake:** blokadę rozkazów oddziału w walce sprawdza tylko UI; rozkaz wysłany tuż przed walką dociera po niej i wykonuje się częściowo.
**U nas:** blokadę sprawdza symulacja w chwili wykonania; spóźniony rozkaz odrzucany w całości ([ADR-0009](../decisions/0009-movement.md) pkt 7). W grze jednoosobowej bez różnicy.
**Status:** Przyjęte (decyzja użytkownika, sesja 14).

<a id="d14"></a>
### #14 Zwierzę na przekątnej

**Remake:** r16397: wejście na przekątną bez pauzy; zwierzę zawracające po tej samej przekątnej może ją zablokować innym na zawsze. Późniejszy Remake naprawia to ticiem bez ruchu przed każdą przekątną.
**U nas:** bez pauzy jak w r16397; tick bez ruchu tylko przy zawróceniu po przekątnej właśnie przebytej ([ADR-0009](../decisions/0009-movement.md) pkt 9). Brak blokady bez widocznego zamierania.
**Status:** Przyjęte (decyzja użytkownika, sesja 14).

<a id="d20"></a>
### #20 Melee walczący z cywilem

**Remake:** wojownik walczący z cywilem nie zmienia przeciwnika na nadchodzącego wojownika ([combat-warrior.md](../research/kam-remake/combat-warrior.md) Q4).
**U nas:** co 6 ticków szuka wojownika w zasięgu i przełącza się. Miejsce: `switchFromCivilian()` (ADR-0011 pkt 16).
**Status:** Przyjęte (decyzja użytkownika, sesja 28, 2026-10-24). Do przeglądu w [#50](#d50).

## Gospodarka

<a id="d31"></a>
### #31 Takt logistyki tragarzy

**Remake:** logistyka przydziela dostawy tylko w tickach `tick mod liczba_rąk = id_ręki`, więc wolny tragarz czeka do `liczba_rąk − 1` ticków ([economy-logistics-assign.md](../research/kam-remake/economy-logistics-assign.md)).
**U nas:** logistyka każdego gracza w każdym ticku, przeliczana tylko po zmianie; budżet przydziałów na tick dopiero, gdy pomiar pokaże potrzebę. Szybkość gospodarki nie zależy od liczby graczy.
**Status:** Przyjęte (decyzja użytkownika, sesja 55).

<a id="d33"></a>
### #33 Typ drzewa pod sadzonkę

**Remake:** typ drzewa (trawa, żółta trawa, ziemia) wynika z tabeli id kafla, a dla kafli spoza niej z reguły par czterech rogów ([economy-trees.md](../research/kam-remake/economy-trees.md) §2.4).
**U nas:** zawsze reguła par na rodzajach terenu w czterech wierzchołkach ([#4](#d4)); na kaflach przejść gatunek lub możliwość sadzenia mogą wyjść inaczej.
**Status:** Przyjęte (decyzja użytkownika, sesja 59).

<a id="d35"></a>
### #35 Takt przydziału robotników

**Remake:** przydział prac budowlanych tylko w tickach `tick mod liczba_rąk = id_ręki` ([economy-construction-assign.md](../research/kam-remake/economy-construction-assign.md) §3).
**U nas:** przydział każdego gracza w każdym ticku, jak w [#31](#d31).
**Status:** Przyjęte (decyzja użytkownika, sesja 64).

<a id="d36"></a>
### #36 Dojrzałe pole z misji

**Remake:** zboże w etapie 5 i wino w etapie 3 z misji wyglądają na dojrzałe, ale do zbioru są dopiero po 1–200 ticków ([economy-g3-production.md](economy-g3-production.md) F5).
**U nas:** wiek 255: dojrzałe i do zbioru od razu; tylko pola ustawione przez misję, rosnące pole jak w Remake'u.
**Status:** Przyjęte (decyzja użytkownika, sesja 86).

<a id="d37"></a>
### #37 Pełna karczma

**Remake:** jednostka wchodząca do karczmy bez wolnego miejsca przeskakuje do etapu ryby i, jeśli jest ryba, a jednostka głodna, zjada ją bez miejsca (bez animacji, kondycja dalej spada; [economy-g4-inn.md](../research/kam-remake/economy-g4-inn.md) Open).
**U nas:** bez wolnego miejsca od razu wychodzi bez jedzenia i między zadaniami szuka karczmy ponownie ([economy-g4-people.md](economy-g4-people.md) I7). Błąd w kodzie Remake'a; zamierzone było wyjście.
**Status:** Przyjęte (decyzja użytkownika, sesja 91: mechaniki mają być spójne, także gdy odchodzą od błędów Remake'a).

<a id="d38"></a>
### #38 Kroki zadań bez pustych ticków

**Remake:** każdy krok zadania w ticku po zakończeniu poprzedniego; w karczmie do ok. 5 ticków na wizytę, absolwent szkoły stoi tick na kaflu ulicy ([economy-g4-inn.md](../research/kam-remake/economy-g4-inn.md) §1–2, [economy-g4-school.md](../research/kam-remake/economy-g4-school.md) §3).
**U nas:** następny krok rusza w tym samym ticku ([economy-g4-people.md](economy-g4-people.md), reguła „No tick per task step”).
**Status:** Przyjęte (decyzja użytkownika, sesja 91).

<a id="d40"></a>
### #40 Pasek postępu szkoły od zakolejkowania

**Remake:** kod (`KM_HouseSchool.pas:293-305`) pokazuje 0 przez 10 ticków bezczynności na starcie i 9 na końcu; właściciel widzi jednak w r16397 ruch paska od razu, a kod tego nie tłumaczy.
**U nas:** pasek liczy upływ całego szkolenia od zakolejkowania do wyjścia absolwenta.
**Status:** Przyjęte (decyzja użytkownika, sesja 98); właściciel potwierdził w grze, że pasek działa 1:1 jak w r16397, więc odstępstwo dotyczy tylko odczytu kodu.

## Technika symulacji

<a id="d2"></a>
### #2 Fixed-point i hash stanu

**Remake:** floaty + kontrola tylko stanu RNG.
**U nas:** fixed-point + hash pełnego stanu; pewny determinizm, wykrywanie desynców.
**Status:** Przyjęte ([ADR-0002](../decisions/0002-simulation-core.md)).

<a id="d32"></a>
### #32 Nadrabianie po przycięciu

**Remake:** gra nadrabia zaległe ticki, do 101 na wywołanie; po długim przycięciu przyspiesza ponad nominał ([game-speed.md](../research/kam-remake/game-speed.md)).
**U nas:** najwyżej 0,5 s czasu gry na klatkę (5 ticków × mnożnik prędkości); zaległość ponad limit przepada ([scenario-tests.md](scenario-tests.md) E5). Przy płynnej grze bez różnicy.
**Status:** Przyjęte ([ADR-0016](../decisions/0016-scenario-tests-game-speed.md)).

<a id="d43"></a>
### #43 Miękkie reguły rozgrywki

**Remake:** reguły rozgrywki zaszyte w kodzie.
**U nas:** zachowanie jak w Remake'u, ale każda miękka reguła to jedna wymienna funkcja lub parametr danych; łatwe późniejsze zmiany reguł.
**Status:** Kierunek (decyzja właściciela).

<a id="d44"></a>
### #44 Ruch: najpierw błąd portu

**Remake:** punkt odniesienia dla ruchu jednostek.
**U nas:** przy problemach z ruchem najpierw szukamy błędu portu lub researchu; bez nowych mechanik (pasy, mapy kosztów). Zob. [#50](#d50).
**Status:** Kierunek (decyzja właściciela).

## Menu i ekrany

<a id="d60"></a>
### #60 Wolni tragarze i budowniczowie na stronie statystyk

**Remake:** tragarz i budowniczy mają po jednym kafelku 26 px w wierszu magazynu, szkoły, karczmy i targu, z samą liczbą jednostek.
**U nas:** tragarz i budowniczy mają własny wiersz z kafelkami podwójnej szerokości i napisem `wolni/wszyscy` (np. `5/15`); wolny to jednostka czekająca na zadanie (tragarz bez dostawy, budowniczy bez budowy). Wszystkie cztery zakładki panelu mają wspólną szerokość, wysokość i górny margines treści; przycisk szczegółowych statystyk stoi na prawym końcu ostatniej linii.
**Dlaczego:** gracz od razu widzi, czy brakuje mu tragarzy lub budowniczych. Przyjęte przez właściciela (sesja 137), do oceny w grze.

<a id="d61"></a>
### #61 Wciśnięte zakładki zamiast strzałki powrotu

**Remake:** wejście w zakładkę (Budowa, Podział towarów, Statystyki, Menu) chowa cztery przyciski i pokazuje strzałkę powrotu z tytułem strony; Esc i strzałka wracają do widoku z czterema przyciskami.
**U nas:** cztery zakładki stoją w swoim pasku cały czas, a otwarta jest narysowana jako wciśnięta (jak zakładki towarów w podziale). Ponowne kliknięcie wciśniętej zakładki zamyka stronę; na podstronie menu (Wyjście, Cele) wraca do głównej strony menu. Esc cofa o jeden poziom (podstrona, strona menu, zamknięte). Prawy przycisk na panelu nic nie robi (dalej anuluje tryb budowy). Bez strzałki i bez tytułu strony; nowa grafika niepotrzebna.
**Dlaczego:** jedna reguła dla wszystkich czterech zakładek i przełączanie stron jednym kliknięciem.
**Status:** Przyjęte (decyzja właściciela, sesja 137).

<a id="d62"></a>
### #62 Strona statystyk w sekcjach łańcucha gospodarki

**Remake:** domy i pracownicy w stałych wierszach po kafelkach 26 px.
**U nas:** sekcje w kolejności łańcucha (podsumowanie: tragarze, budowniczowie, przycisk statystyk; budulec; żywność; żelazo i broń; wojsko i usługi), bloki „domy + pracownik” pakowane w rzędy na wspólnej siatce sześciu kolumn z kafelkami 26 px i jednym odstępem między blokami; rząd podsumowania zostaje w 30 px z podwójnymi kafelkami `wolni/wszyscy` z [#60](#d60). Pracownik z domami w kilku sektorach (cieśla) jest jednym blokiem w sekcji swojego pierwszego produktu. Układ: opcja B w [side-pages-layout.md](side-pages-layout.md).
**Dlaczego:** gracz czyta stronę wzdłuż łańcucha produkcji; przy 30 px strona nie mieściła wszystkich domów (12 rzędów zamiast 9).
**Status:** Przyjęte (decyzja właściciela, sesja 138), do oceny w grze.

<a id="d63"></a>
### #63 Tło ekranu wyników

**Remake:** obraz zwycięstwa lub porażki rozciągnięty na całe okno (`KM_GUIGameResultsSP.pas:395-399`), w złych proporcjach przy innym kształcie okna.
**U nas:** obraz w swoich proporcjach na środku, reszta okna wypełniona kamiennym murem z menu głównego. Zakładki wykresów same ikony z podpowiedzią, wspólne marginesy zakładek, wykresu i pergaminu, osobny tytuł wykresu na każdej zakładce.
**Dlaczego:** obraz nie jest zniekształcony, ekran spójny z resztą interfejsu.
**Status:** Przyjęte (decyzja właściciela, sesja 138), do oceny w grze.

<a id="d64"></a>
### #64 Dźwięk handlu na targu za mgłą

**Remake:** dźwięk wymiany na targu gra także w mgle wojny.
**U nas:** gra tylko na polach widocznych, jak inne dźwięki gospodarki; odgłosy świń i koni brzmią w jednym rytmie we wszystkich zagrodach (wspólny licznik ticków zamiast licznika od ukończenia domu).
**Dlaczego:** jedna reguła mgły dla dźwięków gospodarki; rytm bez nowego pola w domu.
**Status:** Proponowane (sesja 138); milczenie właściciela oznacza akceptację.

<a id="d51"></a>
### #51 Napis pod logo i wersja

**Remake:** pod logo w menu stały angielski napis „Remake”; w lewym górnym rogu „KaM Remake - <wersja>”, widoczne tylko na stronie głównej menu.
**U nas:** napis „Reimagined” w tej samej czcionce i miejscu, wersja „KaM Reimagined - <wersja>” ([main-menu.md](main-menu.md)), widoczna na wszystkich stronach menu.
**Dlaczego:** to inna gra niż Remake; napis jest marką, nie elementem rozgrywki. Tło i ramka są wspólne dla wszystkich stron menu, zmienia się tylko zawartość, więc wersja należy do tła.
**Status:** Przyjęte (decyzja właściciela, sesja 125; wersja na wszystkich stronach: sesja 127).

<a id="d52"></a>
### #52 Opcje ekranu

**Remake:** pole „Pełny ekran”, listy rozdzielczości i odświeżania, przycisk „Zastosuj”; zmiana tworzy kontekst od nowa.
**U nas:** nowoczesne ustawienia, niewzorowane na stronie opcji Remake'a: tryb okna (okno, pełny ekran bez ramki), VSync, zapamiętany rozmiar okna; bez list rozdzielczości i odświeżania. Lista opcji Remake'a nie wyznacza, jakie ustawienia istnieją; research Remake'a służy tylko jako wzór układu ([main-menu.md](main-menu.md)).
**Dlaczego:** zmiana trybu monitora to dziś źródło kłopotów (czarny ekran, przestawione okna), a panel i tak nie skaluje się z rozdzielczością.
**Status:** Przyjęte (decyzja właściciela, sesja 125).

<a id="d53"></a>
### #53 Tekstura tła przycisków

**Remake:** wzór tekstury pod przyciskiem zależy od szerokości okna i przesuwa się przy jego zmianie.
**U nas:** tekstura jest przypięta do przycisku i wygląda tak samo przy każdym rozmiarze i położeniu okna.
**Dlaczego:** błąd implementacji Remake'a, nie zamierzony wygląd.
**Status:** Przyjęte (decyzja właściciela, sesja 130).

<a id="d54"></a>
### #54 Zmiana rozmiaru okna na żywo

**Remake:** podczas przeciągania krawędzi okna obraz dopasowuje się na bieżąco, ale symulacja stoi na jednym ticku.
**U nas:** obraz dopasowuje się na bieżąco, a symulacja biegnie dalej, także przy przesuwaniu okna.
**Dlaczego:** zatrzymanie gry przy zmianie rozmiaru okna nie jest regułą rozgrywki, tylko skutkiem pętli komunikatów Windows.
**Status:** Przyjęte (decyzja właściciela, sesja 130).

<a id="d55"></a>
### #55 Sortowanie zapisów po dacie

**Remake:** na stronie wczytywania sortowanie po dacie jest odwrócone: strzałka „w dół” daje najstarsze zapisy na górze. Domyślnie lista jest posortowana po nazwie A–Z, bez strzałki.
**U nas:** strzałka „w dół” daje najnowsze zapisy na górze, tak jak w pozostałych kolumnach malejąco. Domyślny porządek jak w Remake'u.
**Dlaczego:** błąd Remake'a; kierunek strzałki ma znaczyć to samo w każdej kolumnie.
**Status:** Przyjęte (poprawka błędu Remake'a, sesja 130).

<a id="d56"></a>
### #56 Siatka strony opcji

**Remake:** sekcje w kolumnach zaczynają się na różnych wysokościach, odstępy między nimi są nierówne (18 lub 23 px), a wysokość sekcji jest stała, więc zawinięty podpis wychodzi poza ramkę i nachodzi na następny nagłówek.
**U nas (propozycja):** wspólna siatka 20 px: górne krawędzie sekcji w sąsiednich kolumnach wyrównane tam, gdzie się da, jeden odstęp między sekcjami, wysokość sekcji liczona z treści (z zawiniętymi wierszami), suwaki i przyciski na tę samą szerokość w każdej kolumnie, Wstecz w jednej linii z dolną krawędzią najniższej sekcji. Sekcje i kolumny zostają te same co w Remake'u. Ta sama reguła później dla innych stron menu.
**Dlaczego:** nierówna siatka Remake'a wynika z ręcznie liczonych pozycji, nie z zamierzonego wyglądu; liczenie z treści usuwa też błąd zawiniętych podpisów w dłuższych językach.
**Status:** Przyjęte (decyzja właściciela, sesja 131).

<a id="d58"></a>
### #58 Wynik misji bez opóźnienia

**Remake:** cele każdego gracza sprawdzane są co 27 ticków, więc zwycięstwo lub porażka pojawia się do ~2,7 s po spełnieniu warunku.
**U nas:** cele sprawdzane co tick; wynik pojawia się w ticku, w którym warunek został spełniony.
**Dlaczego:** opóźnienie to oszczędność procesora Remake'a, nie zamierzona reguła; liczniki, na których opierają się warunki, już istnieją, więc sprawdzanie jest tanie.
**Status:** Przyjęte (decyzja właściciela, sesja 131).

<a id="d59"></a>
### #59 Aktywna pauza

**Remake:** pauza (P) szarzeje ekran i blokuje wszystko: kamerę, przyciski, rozkazy.
**U nas:** przy pauzie z klawisza P symulacja stoi, ale kamera, panele i rozkazy działają; rozkazy czekają w kolejce i wykonują się w pierwszym ticku po wznowieniu. Oczekujące rozkazy są widoczne jako „duchy” tymi samymi sprite'ami (plan drogi, pola, budynku, cel marszu), a nowy rozkaz sprawdzany jest także względem kolejki. Podczas pauzy przyciemniony jest tylko widok gry, lżej niż w Remake'u, a lewe menu nie. Popup końca misji i ekran wyników nadal blokują wejście.
**Dlaczego:** pauza do planowania; komendy i tak idą przez kolejkę z tickiem wykonania, więc determinizm i powtórki się nie zmieniają.
**Status:** Przyjęte (decyzja właściciela, sesja 132).

<a id="d69"></a>
### #69 Opis kampanii przewijany bez zaznaczania

**Remake:** opis kampanii to memo (`TKMMemo`): przewija się kółkiem i paskiem, a kliknięcie stawia kursor, pozwala zaznaczyć tekst i skopiować go Ctrl+C.
**U nas:** opis zawija się i przewija tak samo (kółko i pasek), ale nie ma kursora, zaznaczania ani kopiowania.
**Dlaczego:** opis służy do czytania; zaznaczanie i schowek to osobna mechanika bez wpływu na grę.
**Status:** Przyjęte (decyzja właściciela, 2026-12-06).

# Wycofane

<a id="d9"></a>
**#9 Woda i ściśnięte zbocza przy zoomie 1.** Proponowane: woda jak w KaM 2000 (nearest, bez uśredniania dithera) przy każdym zoomie, z akceptacją pasów (mora) na ściśniętych zboczach ([water-dither-notes.md](water-dither-notes.md)). Wycofane (decyzja użytkownika, sesja 9): woda jak w Remake'u, w kodzie od sesji 10 (do wyjaśnienia: water-dither-notes.md:8 mówi „reguła wiążąca”).

<a id="d15"></a>
**#15 Skala UI.** Proponowane: całkowity współczynnik `S = max(1, min(floor(H/768), floor(W/1024)))`, nearest, z ręczną zmianą w opcjach ([ui.md](ui.md) E2). Wycofane (decyzja użytkownika, sesja 24): UI 1:1 jak w Remake'u, panel 224 px niezależnie od okna, kursor bez skalowania; zmiana kodu w sesji 25. Zob. [#16](#d16).

<a id="d17"></a>
**#17 Łucznicy bez trasy do celu.** Proponowane: zdarzenie `RangedAttackNoRoute` i dźwięk odmowy, gdy łucznicy bez trasy porzucają rozkaz ataku ([ADR-0011](../decisions/0011-combat.md) pkt 16). Wycofane (sesja 123, 2026-11-22): wrócono do Remake r16397, rozkaz porzucany bez sygnału; kod w historii gita.

<a id="d18"></a>
**#18 Atak domu.** Proponowane: co 7 ticków członek bez zadania ataku domu dostaje rozkaz ponownie (`houseAttackRetry()`, [ADR-0011](../decisions/0011-combat.md) pkt 16). Wycofane (sesja 123, 2026-11-22): wrócono do Remake r16397, zakończone zadanie nie jest odnawiane; kod w historii gita.

<a id="d19"></a>
**#19 Strzelec za blisko domu.** Proponowane: strzelec bliżej niż 4 kafle od domu idzie na najbliższy kafel w odległości 4–10,99 i strzela (`rangedTooCloseToHouse()`, [ADR-0011](../decisions/0011-combat.md) pkt 16). Wycofane (sesja 123, 2026-11-22): wrócono do Remake r16397, strzelec stoi 20 ticków i kończy zadanie; kod w historii gita.

<a id="d21"></a>
**#21 Wyprzedzenie celu idącego ukośnie.** Proponowane: dokładny wektor prędkości celu po przekątnej, `projectiles.predictDiagonal100 = 100` w `combat.json` ([ADR-0011](../decisions/0011-combat.md) pkt 16). Wycofane (sesja 123, 2026-11-22): wrócono do mnożnika 0,70 z Remake'a; kod w historii gita.

<a id="d22"></a>
**#22 Pomoc w oddziale melee.** Proponowane: lista napastników zostaje przez jedną kontrolę i jest czyszczona dopiero przy drugiej kolejnej bez walczących (`pruneOffender()`, [ADR-0011](../decisions/0011-combat.md) pkt 16). Wycofane (sesja 123, 2026-11-22): wrócono do czyszczenia od razu, jak w Remake r16397; kod w historii gita.

<a id="d23"></a>
**#23 Lądowanie pocisku.** Proponowane: zwierzęta i umierające jednostki nie biorą udziału w hit-teście lądowania (`projectileHitTestSkips()`, [ADR-0011](../decisions/0011-combat.md) pkt 16). Wycofane (sesja 123, 2026-11-22): wrócono do Remake r16397, zwierzę lub zwłoki pochłaniają strzał bez obrażeń, a pocisk trafia wtedy w dom; kod w historii gita.

<a id="d24"></a>
**#24 Przeładowanie procarza przy domu.** Proponowane: `Cycle` ograniczony od dołu do 0 (`rangedHouseCycle()`, [ADR-0011](../decisions/0011-combat.md) pkt 16); warunkowe. Wycofane (sesja 123, 2026-11-22): wrócono do Remake r16397, `Cycle` w `Byte` może się przekręcić; kod w historii gita.

<a id="d25"></a>
**#25 Ruch wojska: tryb alternatywny.** Proponowane: ustawienie meczu `standard` / `alternatywny` z kandydatami z movement-recon (oddział nie rozłamuje się przy przeszkodach, szybciej formuje szyk). Wycofane (tryb usunięty w sesji 52, 2026-10-29); kod w historii gita.

<a id="d26"></a>
**#26 Ruch wojska: tryb `Flow` (v2).** Proponowane: trzecia wartość ustawienia meczu, oddział jako jeden organizm (sloty przydzielane raz na rozkaz, zamiany celów, wspólne pole marszu; [ADR-0013](../decisions/0013-flow-movement-mode.md), raport sesji 33). Wycofane (tryb usunięty w sesji 52, 2026-10-29); kod w historii gita.

<a id="d28"></a>
**#28 Zamiana slotów w oddziale.** Proponowane: członek dochodzący do zajętego slotu zamienia się z kolegą celami, zamiast go pchać. Wycofane (sesja 123, 2026-11-22): wrócono do Remake r16397, członek pcha stojącego kolegę; kod w historii gita.

<a id="d39"></a>
**#39 Pasek postępu szkoły na starcie.** Proponowane: w pierwszych 10 tickach pasek pokazuje 0% zamiast skoku z 80% ([economy-g4-people.md](economy-g4-people.md) S7). Wycofane (sesja 94): założenie było błędne, bo stan bezczynności szkoły czyści fazy pracy (`KM_Houses.pas:2447-2454`), więc w Remake pasek stoi na 0 w pierwszych 10 i ostatnich 9 tickach; pasek działa jak w Remake. Zob. [#40](#d40).

## Kandydaci do omówienia

Multiplayer (reconnect, obserwatorzy), paleta kolorów graczy, wyjście oddziału z wymuszonej walki (np. po stracie ponad połowy stanu; ryzyko: walka zamienia się w pościg); miejsce zmiany: predykat `mayAutoEngage` i bramka rozkazów ([ADR-0011](../decisions/0011-combat.md) pkt 16). Powtórki bez osobnej strony: Remake ma dwie strony nad tymi samymi plikami (Wczytaj: Załaduj, Usuń; Powtórki: Zobacz powtórkę, Zmień nazwę, Usuń, przełącznik SP/MP). U nas jedna strona zapisów z przyciskami Załaduj, Zobacz powtórkę, Zmień nazwę, Usuń w kolumnie pod listą, bez przycisku „Powtórki” w menu głównym, bo każdy zapis jest też powtórką ([ADR-0024](../decisions/0024-main-menu.md)); do wdrożenia z przeglądarką powtórek.

## Zachowane jak w r16397, bez numeru odstępstwa

- Friendly fire: pociski ranią własne i sojusznicze jednostki oraz domy, także przy ostrzale własnego zwarcia (`projectiles.friendlyFire`). Pomysł na później: [friendly-fire.md](friendly-fire.md).
- Szturm nieprzerywalny: rozkazy wydane w trakcie biegu czekają do jego końca (zamierzona mechanika).
