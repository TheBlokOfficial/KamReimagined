# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

Wersja po zamknięciu fazy według [ADR-0036](decisions/0036-version-numbering-to-1-0.md); obecna 0.2.1.

| Faza | Zakres | Status | Wersja |
|---|---|:---:|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ | |
| 4: Pętla gry | Menu główne, start misji z menu, cele misji, ekran zwycięstwa i porażki, menu pauzy z zapisem i wczytaniem, odblokowania budynków, dźwięk | ✓ | |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10)), zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)); AI i zdarzenia wstrzymane do fazy 12 | ✓ | |
| 6: Fundament | Paczka ZIP, przełącznik dojrzałości, audyt ryzyk, dokumentacja wiedzy, importer zasobów etap 1 | ✓ | 0.2 |
| 7: Pętla meczu | Lobby, presety startu, zwycięstwo, wyniki, rewanż | | 0.3 |
| 8: Multiplayer | Lockstep na LAN/IP, wykrywanie rozjazdu, powtórki | | 0.4 |
| 9: Edytor | Własny format mapy, edytor v1 jako plac zabaw dla AI | | 0.5 |
| 10: Autonomiczne AI | AI v1 przez `PlayerView`, turnieje AI kontra AI | | 0.6 |
| 11: Generator | Generator map v1, przeplatany z AI | | 0.7 |
| 12: Kampanie | Rozbudowa edytora, zdarzenia misji, kampanie TSK i TPR | | 0.8 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | | | 1.0 |
| Dalej | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Faza 5: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Mgła wojny | [0029](decisions/0029-fog-of-war.md) | 11/11 | ✓ |
| Minimapa | [0032](decisions/0032-minimap.md) | 9/9 | ✓ |
| Kampania (K1–K4) | | 4/4 | ✓ |
| AI przeciwnika | [0030](decisions/0030-enemy-ai.md) | 12/14 | wstrzymany |
| Zdarzenia misji | [0031](decisions/0031-mission-events.md) | 7/11 | wstrzymany |

## Faza 6: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Dokumentacja stanu podsystemów | | 5/7 | ✓ (D3, D4, D7 w backlogu, B-082) |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| MV2a | Sim | Pasy, część 1 ([ADR-0040](decisions/0040-group-movement-slot-claim-and-lanes.md) pkt 2): warstwa zajętości, koszt w `planRoute` dla wszystkich jednostek z trasą (właściciel 10.12: jeden organiczny system; scenariusze gospodarki mogą się przesunąć i są przypinane na nowo), flaga `RouteQuery::congestion` (logistyka i sonda stanowiska łuczników bez niej), dane `lanes.*`; zgodność warstwy z odbudowaną sprawdza test zapisu i wczytania, nie co tick; [mapa](recon/group-movement-recon/mv2-map.md); opus. W toku na gałęzi `feat/sim-mv2a-lanes` (stan w [mv2a-handover.md](recon/group-movement-recon/mv2a-handover.md) na gałęzi): pasy zbudowane, scenariusze nieprzypięte; squad_advance pokazał rozjeżdżanie oddziału idącego prosto. Właściciel 10.12: jednostka ignoruje znaczniki członków własnego oddziału (poprawić ADR-0040 pkt 2 i #80); potem pomiar perMark (3 najlepsze przy starej regule), przypięcie squad_* (z krokami squad_advance, brak klucza liczby kroków w słownictwie) i scenariuszy gospodarki; plan B, jeśli nie wystarczy: koszt tylko za stojące jednostki, zmierzony na tych samych scenariuszach | 400/330 | w toku | | |
| MV2b | Sim | Pasy, część 2: `RngDomain::UnitRoute`, rozstrzygacz remisów dla wszystkich jednostek, faza startu przy rozkazie grupowym wg rzędu od czoła, nie losowa (właściciel 10.12), test zapisu w ticku rozkazu + 1, zdjęcie `knownBug`, strojenie, ponowny zrzut metryk i zaostrzenie pułapów; szturm osobno w ST1; przed briefem przemapować (zmienione ADR: start wg rzędu, możliwa zmiana zapisu); opus | 250/210 | | | |
| M1b4 | Content | Scenariusze na płaskim terenie: oddziały 3x5, 5x5 i kilka innych rozmiarów, marsz i szturm piechoty prosto i po skosie; oczekiwanie: każdy dobiegł, wszyscy stoją równo na swoich miejscach w szyku, bez zatrzymań; brakujące słownictwo najpierw (liczba kroków, „każdy na swoim slocie”, rozkaz szturmu; luki w [diagnozie szturmu](recon/group-movement-recon/ch1-charge-start.md)); część szturmowa po ST1 | ? | | | |
| CU1 | UI | Skala kursorów: przy skali interfejsu x1–x1,75 kursor podstawowy (ręka) się nie zmienia, a kierunkowy wojska rośnie; wszystkie kursory skalować jak podstawowy (bez zmiany do x1,75, większy dopiero przy x2) (właściciel 10.12); [mapa](recon/cursor-recon/cu1-map.md); sonnet | 170/25 | | | |
| FW1 | Sim | Mgła dynamiczna: umierająca jednostka odsłania teren do końca animacji śmierci, nie znika z widoku w ticku śmierci (właściciel 10.12; dziś śmierć ostatniego widza jest bez animacji i dźwięku); źródło w opisie jednostki w `fog.cpp` (~373) nie wyklucza fazy umierania, wyklucza zniknięcie zwłok i śmierć w domu; reguła pracownika domu i widoczność celu ataku bez zmian; scenariusz z samotną jednostką; dopisać do #12; sonnet | 150/30 | | | |
| HD1 | Render | Płynny ruch (jak „HD movements” w Remake): z obecnej interpolacji za `--smooth-units` zrobić ustawienie z checkboxem, domyślnie wyłączone; kierunek i krok z bieżącego ticka; potem pociski, wyjście z domu i krawędź mgły jako HD2–HD3; podział i rozmiary w [badaniu](recon/smooth-anim-recon/research.md) (razem ~850/200); animacje w B-083 | ? | | | |
| P2c | UI | Linie wykresu wyników gładkie przy skali niecałkowitej (np. x1,5 na 4K): dziś schodkowe, bo rysowane bez wygładzania krawędzi, a przy skali niecałkowitej być może też w teksturze pikseli logicznych (deviations #16; do potwierdzenia); rysować je w pikselach fizycznych z wygładzaniem | ? | | | |
| A1 | Sim | Model aktora: zestaw akcji per rodzaj jednostki (cywil, żołnierz, zwierzę); A1–A4 przed fazą 7 (właściciel 10.12) ([porównanie](recon/unit-actor-recon/actor-model-comparison.md)) | ? | | | |
| A2 | Sim | Model aktora: jedno miejsce startu każdej akcji, przerwania zadeklarowane przy akcji | ? | | | |
| ST1 | Sim | Szturm bez zatoru, już w modelu akcji po A2 (właściciel 10.12; [diagnoza](recon/group-movement-recon/ch1-charge-start.md), ADR-0040 pkt 5, deviations #81): rząd liczony z pozycji, opóźnienia od wspólnego startu; bieg czeka na kolegę z oddziału, który jeszcze rusza, zamiast się kończyć; krok po skosie zablokowany drzewem na wierzchołku nadal kończy bieg jak w Remake'u; możliwa zmiana zapisu | ? | | | |
| A3 | Sim | Model aktora: zadania decydują tylko po końcu akcji (zmiana zapisu) | ? | | | |
| A4 | Sim | Model aktora: chodzenie jako pojedyncze kroki-akcje (zmiana zapisu, największe ryzyko) | ? | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `35e12fc3` (07.12, AU, sesja 167; raporty w historii gita, katalog `recon/au-audit-recon/`).
Pokrył od `627dc3c`: stan `sim` w zapisie i haszu, zagrożenia determinizmu w `sim`, `ai`, `content` i `data`, parsery
danych, długi bieg misji z AI, zdarzeniami i mgłą dynamiczną z zapisem w połowie. Poza zakresem z założenia: render,
menu i UI. Przegląd determinizmu nie przeczytał dokładnie plików bez trafień wyszukiwania. Nieaudytowane: wszystko od
markera do `main`.
