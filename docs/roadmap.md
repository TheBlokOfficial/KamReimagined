# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0 (pierwszy obraz), 1 (świat z misji) i 2 (wojsko)
są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są w [backlogu](backlog.md),
a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel projektu.

## Gospodarka

Etapy G1 ([ADR-0015](decisions/0015-economy-g1.md)), G2 ([ADR-0018](decisions/0018-economy-g2.md)) i G3
([ADR-0019](decisions/0019-economy-g3.md)) są zamknięte. Po G3 pracują wszystkie łańcuchy produkcji: młyn, piekarnia,
rzeźnia, garbarnia, huty, warsztaty broni i zbroi na zamówienia z panelu, kamieniołom, trzy kopalnie, rolnik
z rosnącymi polami, winiarz, rybak oraz chlewnia i stajnia z hodowlą zwierząt. Dom, któremu skończył się surowiec,
pokazuje napis wyczerpania w panelu. Podsumowanie ostatniej sesji jest w
[notatce sesji 101](sessions/2026-11-15-economy-g4-impl-10.md).

G4, czyli ludzie, jest zaprojektowany ([ADR-0020](decisions/0020-economy-g4.md), [notatka projektowa](design/economy-g4-people.md)):
szkoła, głód i śmierć głodowa, karczma, myśli z bąbelkami, karmienie wojska. Zakres obejmuje też koszary i rekrutów
(decyzja właściciela z sesji 91). Implementacja idzie według kolejki poniżej. Szkoła jest kompletna: panel pokazuje
szkolonego, pasek postępu, pięć slotów kolejki i złoto pomniejszone o zarezerwowaną sztukę, a budynek animuje się
w fazach szkolenia. Lewy klik na slocie usuwa jednostkę, prawy usuwa ją i wszystkie za nią, Shift i Ctrl przesuwają
ją na miejsce 0 lub 1; Shift i Ctrl na przycisku szkolenia dodają jedną i od razu ją przesuwają. Nad jednostkami
widać bąbelki myśli (plasterek 9). Kliknięcie własnego obywatela zaznacza go i pokazuje panel jednostki z flagą,
nazwą, zwojem i paskiem kondycji (plasterek 10). Koszary działają (plasterki 11–16): rekruci bez wolnej wieży
wchodzą do koszar, broń i zbroje trafiają do koszar zamiast do magazynu, strona koszar pokazuje siatkę towarów,
rekrutów i wybór wojownika, a przycisk uzbrojenia wypuszcza wojownika, który dołącza do najbliższego oddziału tego
samego rodzaju w promieniu 5 albo tworzy własny. Punkt zbiórki działa (plasterki 17–19): prawy klik z zaznaczonymi
koszarami stawia flagę z przerywaną linią od wejścia, a nowy wojownik, który tworzy własny oddział, idzie do flagi.
Pasek postępu szkoły liczy teraz całe szkolenie od zakolejkowania i rusza od razu (odstępstwo #40). Karczma działa
(plasterki 20–23): głodni obywatele, rekruci, tragarze i budowniczowie idą do najbliższej karczmy z jedzeniem i wolnym
miejscem, jedzą do dwóch posiłków po 116 ticków i wracają do pracy, a tragarz, który przyniósł jedzenie do karczmy,
zostaje i je od razu. Jedzący są rysowani przy karczmie. Karmienie wojska działa (plasterki 24–27): przycisk Feed
w panelu oddziału zamawia jedzenie dla wojowników z kondycją poniżej 1485, tragarz niesie chleb, kiełbasę, wino albo
rybę (częściej to, czego jest dużo) z wyższym priorytetem niż budowa, idzie za wojownikiem, przy dojściu kondycja
skacze do 2700, a tragarz stoi jeszcze 5 ticków i idzie jeść, jeśli jest głodny. Gdy wojownik zginie po drodze, jedzenie
trafia do innego oddziału, który go potrzebuje. Kondycja spada (plasterek 28): −1 co 10 ticków, bez spadku podczas
posiłku w karczmie, zwierzęta nie głodują, przy zerze jednostka umiera. Kondycja startowa jednostek z misji pochodzi
z tej samej funkcji co szkolna, a cały oddział z misji dostaje jedną wspólną. Głodny obywatel albo rekrut w domu bez
dostępnej karczmy wychodzi z domu i wraca w pętli (plasterek 29), a jednostka umierająca z głodu w domu najpierw z niego
wychodzi. Plasterek 30 dodał scenariusze ze zmierzonymi tickami szkoły, koszar, głodu, karczmy i karmienia. Kolejka G4
jest wykonana; zamknięcie etapu należy do właściciela.

**Deski na placu budowy:** jak w Remake, tragarze najpierw noszą wszystkie deski. Oferty na plac budowy nie mają już
losowego szumu ani kary za towar leżący na placu; kamień ma tylko +0,1 kafla, a bliższy plac (bardziej zaopatrzony)
wygrywa. To przywrócenie zachowania Remake, nie odstępstwo.

**Luki scenariuszy:** słownictwo nie odczytuje bąbelka myśli ani kondycji jednostek bez `id` (np. świeżo uzbrojonego
wojownika, 1620), więc progi bąbelków Eat i Death oraz kondycja po uzbrojeniu nie są przypięte scenariuszem. Reguła
„od 2430 karczma nic nie podaje” też nie ma scenariusza, bo nie da się wysłać do karczmy jednostki z tak wysoką
kondycją. Mały plasterek słownictwa i te scenariusze to następny krok.

**Karczma na TSK20:** to nie błąd odblokowania. Misja blokuje karczmę (`BLOCK_HOUSE 27`), a odblokowuje ją dopiero
skrypt Pascala misji (`TSK20.script`, „szkoła odblokowuje karczmę”), którego nasza gra jeszcze nie wykonuje. Skrypty
są w fazie 4; do decyzji właściciela, czy wcześniej dodać ich namiastkę (tabelę odblokowań misji w danych).

**Do sprawdzenia w grze:** głodni bez karczmy wychodzą z domu i wracają, umierający z głodu wychodzi z domu, nowy
plac budowy dostaje najpierw wszystkie deski. Dalej karmienie wojska (Feed na głodnym oddziale, tragarz z jedzeniem idzie za maszerującym
oddziałem, pasek kondycji się wypełnia), głód (jednostki tracą kondycję, bąbelki Eat i Death, śmierć głodowa po
długiej grze). Dalej karczma (głodni idą jeść, jedzący widoczni przy karczmie i nie zasłonięci przez budynek,
tragarz z jedzeniem zostaje w środku), odstęp pod nagłówkiem „W zapasie:” na stronie szkoły (teraz 19 px jak
w Remake). Dalej punkt zbiórki (prawy klik z zaznaczonymi koszarami, flaga i linia, nowy wojownik idzie do
flagi), poprawione bąbelki myśli (już nie skaczą i wiszą niżej) i brak białej ramki przy przytrzymaniu slotów szkoły,
spichlerza i koszar. Dalej koszary (rekruci wchodzą, broń dociera, strona koszar, uzbrojenie, dołączanie nowego
wojownika do oddziału obok). Dalej panel jednostki (klik na tragarza, robotnika albo rekruta: pasek pokazuje kondycję
z misji, przyciski wojska są ukryte, klik na dom lub oddział przełącza panel). Dalej poprawiona strona szkoły (rząd złota nad kolejką, wyszarzone boczne zwoje). Do sprawdzenia są też bąbelki: `?` nad bezdomnymi, domek nad
idącymi do domu i losowy `?` tragarzy. Dalej: animacja szkoły i kliknięcia slotów z sesji 93, robotnicy domów z G3
przy pracy oraz to, czy wybrana jednostka przetrwa zapis i wczytanie. W `.claude/worktrees` zostało około 44 starych
worktree'ów agentów do sprzątnięcia, jeśli chcesz.

| # | Plasterek | Moduł | ~linii | |
|---|---|---|---|---|
| 1 | Dane: reguły jednostek, domów i towarów | data | 150 | ✓ |
| 2 | Słownictwo scenariuszy dla obecnego stanu | game | 150 | ✓ |
| 3 | Szkoła w symulacji: kolejka, szkolenie, absolwent wychodzi | sim | 290 | ✓ |
| 4 | Strona szkoły: wybór, przyciski szkolenia, wybór zapisany w ręce | game, ui, sim | 290 | ✓ |
| 5 | Szkoła: usuwanie i przesuwanie w kolejce | sim | 140 | ✓ |
| 6 | Słownictwo scenariuszy szkoły | game | 100 | ✓ |
| 7 | Strona szkoły: pasek postępu, ikony kolejki, przycisk szkolenia wyłączony przy pełnej kolejce, animacja szkoły | game, ui | 200 | ✓ |
| 8 | Strona szkoły: LMB, RMB, Shift, Ctrl na slotach | game | 80 | ✓ |
| 9 | Bąbelki myśli: sprite'y, klatki, `shownThought` | game, sim | 150 | ✓ |
| 10 | Panel jednostki: zaznaczanie jednej jednostki, pasek kondycji | game, ui | 250 | ✓ |
| 11 | Rekruci wchodzą do koszar | sim | 200 | ✓ |
| 12 | Towary wojenne w koszarach | sim | 120 | ✓ |
| 13 | Uzbrajanie w symulacji: `EquipWarriors`, wojownik wychodzi | sim | 220 | ✓ |
| 14 | Strona koszar: siatka towarów, rekruci, przycisk uzbrojenia | game, ui | 280 | ✓ |
| 15 | Słownictwo scenariuszy koszar | game | 80 | ✓ |
| 16 | Łączenie w oddziały: dołączanie w promieniu 5 | sim | 200 | ✓ |
| 17 | Punkt zbiórki w symulacji | sim | 130 | ✓ |
| 18 | Punkt zbiórki: prawy klik i flaga | game, render | 100 | ✓ |
| 19 | Słownictwo scenariuszy punktu zbiórki | game | 30 | ✓ |
| 20 | Karczma: obywatele i rekruci jedzą | sim | 280 | ✓ |
| 21 | Karczma: tragarze i budowniczowie | sim | 150 | ✓ |
| 22 | Jedzący rysowani w karczmie | render | 150 | ✓ |
| 23 | Słownictwo scenariuszy karczmy | game | 60 | ✓ |
| 24 | Rozkaz karmienia z minimalną dostawą | sim | 220 | ✓ |
| 25 | Przycisk Feed aktywny dla własnego oddziału | game | 40 | ✓ |
| 26 | Słownictwo scenariuszy karmienia | game | 60 | ✓ |
| 27 | Dostawa jedzenia w pełni: priorytet, losowy wybór, śledzenie, przekierowanie | sim | 250 | ✓ |
| 28 | Spadek kondycji i śmierć głodowa, wspólna kondycja startowa | sim, game | 220 | ✓ |
| 29 | Pętla wychodzenia głodnych z domu, wyjście umierającego z domu | sim | 200 | ✓ |
| 30 | Scenariusze ze zmierzonymi tickami | game | 0 | ✓ |

Do sprawdzenia w grze z G3: zamówienia w domach broni i zbroi (przyciski −/+, blok „Cost:”), kamieniarz i teren po
wyczerpanym kamieniu, górnicy, pola z misji i rolnik, winiarz, rybak, zwierzęta w chlewni i stajni oraz napis
wyczerpania. Z G2 zostały dostawa na plac budowy (towar znika z rąk i pojawia się na placu naraz) i przeciąganie
planu drogi. Jedyne znane odstępstwo G3: dojrzałe pole z misji da się zebrać od razu, a w Remake po do 20 s
(odstępstwo #36).

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | ✓ |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | ✓ |
| G4 | Ludzie: szkoła, koszary, głód, karczma, myśli | E19–E21 | ▶ |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | E22, E24, E25 | · |

Numery E odsyłają do [inwentarza researchu](design/economy-recon/remake-inventory.md).

## Czeka na właściciela

- Funkcje spoza oryginału z G1 (tryby drwala, „zabierz”, flagi magazynu) w
  [kierunkach produktu](design/product-directions.md).
- Ocena w grze `shieldLeader` i `rowDepart` (M4) z [sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md) oraz
  decyzja o [odstępstwach szturmu](design/combat-recon/storm-collision.md).
- Ocena w grze scenariusza marszu przez przejście
  (`kam_reimagined --scenario tests/data/scenarios/march_obstacle.json`) i prędkości gry F5–F8 ze wskaźnikiem.

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)), a termin następnej sesji przeglądowej, `c45fb84..main` (około
23 tys. dodanych linii w `src`), wybiera właściciel. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji
i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
