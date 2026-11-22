# Zwiad ruchu wojska (sesja 30)

Pomiary ruchu grup w naszym `sim` (logika jak w KaM Remake r16397) na bezgłowym poligonie i eksperymenty
z wariantami, które poruszają wojsko lepiej. Kod produkcyjny bez zmian; eksperymenty to łaty w tym katalogu.

## Zawartość

| Plik | Co to jest |
|---|---|
| [reports/logic.md](reports/logic.md) | obecna logika ruchu grup z `path:line`, porównanie z Remake'iem, słabe punkty S1–S14, hipotezy H1–H14 |
| [reports/proving-ground.md](reports/proving-ground.md) | poligon: budowanie, uruchomienie, kolumny CSV, model przeszkód, macierz scenariuszy (A–H) |
| [reports/strategies.md](reports/strategies.md) | strategie rozkazów (obrót wokół środka, dwie fazy, zwężanie przed przesmykiem) i warianty `movement.json` |
| [reports/exp-assign.md](reports/exp-assign.md) | P1–P3: koszt przydziału po trasie, osobne kafle dla nieosiągalnych slotów, obrót 180° z zachowaniem szeregów |
| [reports/exp-walk.md](reports/exp-walk.md) | W1, W1b, W2, W4: dowódca niepchalny, zamiana zamiast pchania, budżet korekt |
| [reports/exp-follow.md](reports/exp-follow.md) | F0–F6: rozłam oddziału przy górze, warianty „za dowódcą”, metryka rozłamu |
| [reports/exp-turn.md](reports/exp-turn.md) | R0–R4: kolejność wymarszu przy obrocie wokół dowódcy |
| [patches/](patches/) | łaty eksperymentów na `sim` (`exp-*.diff`, względem `ddf101c`, przełączniki `KR_EXP_*` w zmiennych środowiskowych) |

Poligon (`harness/`) i łaty jego kopii (`patches/harness-exp-*.diff`) usunięto 2026-10-30 (po sesji 56): był poza buildem,
budował świat i rozkazy z pominięciem ścieżki gry, miał syntetyczne statystyki jednostek i po wycofaniu
`MovementMode` po cichu liczył tryb Standard. Ostatnia wersja w historii Gita: `f9f3e7d`. Liczby w raportach poniżej
pochodzą z tego poligonu, więc opisują jego model, nie grę. Zastępstwo: testy scenariuszowe (roadmapa, „Sesja poboczna:
testy scenariuszowe”).

Łaty są eksperymentalne: przełączniki przez zmienne środowiskowe, stan poza zapisem i hashem. Nie nadają się do
scalenia; są wzorcem dla implementacji.

## Warunki pomiarów

- Build Linux (GCC 13) w chmurze; 1187 scenariuszy bazowych w ~2,5 s, deterministycznie (powtórka daje identyczne
  CSV).
- Prędkość: jedna dla wszystkich (Speed 24), konnica szybsza (40); oddział ma jeden typ jednostek.
- Przeszkody: kafle nieprzechodnie, woda, góry (kamień i wysokości). Drzewa i kamienie nie są przeszkodami
  (użytkownik).
- Wymóg: dowódca to stała jednostka, która sama dochodzi na swój slot na froncie. Przycisk obrotu kręci szykiem wokół
  stojącego dowódcy i tak zostaje.

## Wyniki

| Wariant | Efekt (wobec obecnej logiki) | Widoczne dla gracza | Werdykt |
|---|---|---|---|
| F6: pasy równoległe do trasy dowódcy, przy przeszkodzie korytarz dowódcy | rozłam przy górze 1440 → 0 członków; formowanie −1,5%, dowódca −13%; cała macierz ×0,976 | tak | kandydat |
| W2: zamiana miejsc zamiast pchania stojących swoich | pchnięcia −79%, korekty −87%, formowanie −5% | tak | kandydat |
| W1b: dowódca niepchalny, po 20 tickach czekania krótka zamiana | zepchnięcia dowódcy 315 → 102 (z W2: 79) | tak | kandydat; blokada z obcymi grupami niesprawdzona |
| R4: przy obrocie przyciskiem szeregi ruszają po kolei od przodu co 4 ticki, z W2 | obrót 90–180° −23% (180°: 144 → 106), pchnięcia 150 → 0, zepchnięcia dowódcy 20 → 0 | tak | kandydat |
| P2: osobny zarezerwowany kafel dla każdego nieosiągalnego slotu | koniec „stosu” na brzegu (213 → 0), −16% czasu, −49% utknięć | prawie nie | kandydat |
| Rozkaz nie kończy się, dopóki dowódca nie stoi na slocie | usuwa porażki dowódcy przy celu tuż za przeszkodą (F0, F6) | prawie nie | do zrobienia, nie mierzone |
| `orderDoneEvery` 7 → 3 | lepiej w 318 scenariuszach, gorzej w 40; obroty do −57% | tak | kandydat |
| Obrót wokół środka szyku (dowódca idzie do dawnego ostatniego szeregu) | 180°: 136 → 42 ticki | tak | odrzucone jako przycisk; to ręczny manewr gracza |
| P1: koszt przydziału po trasie | −1%, rozkaz 60 jednostek 0,1 → 32 ms | nie | odrzucone |
| F1 (gęsiego za dowódcą), F2 (kara za odejście od trasy) | brak rozłamu, ale formowanie 2× lub +6–23% wolniej | tak | odrzucone |
| Większy budżet korekt, `exactAssignmentMax` 64, `greedySwapPasses` 16 | brak efektu lub szum | nie | odrzucone |

Sprzężenia do sprawdzenia przy łączeniu kandydatów: F6, W2, W1b, R4 i P2 mierzone osobno (R4 tylko z W2/W1b).
Trasa dowódcy (F6) i tick wymarszu (R4) to nowy stan symulacji: muszą trafić do zapisu i hasha.
