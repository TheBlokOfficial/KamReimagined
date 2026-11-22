# Tryb ruchu alternatywnego

Historyczne: tryb usunięty w sesji 52 (2026-10-29), kod w historii gita.

Wiążąca wersja po design review: [ADR-0012](../decisions/0012-alternative-movement-mode.md).

Notatka projektowa pod odstępstwo #25 ([deviations.md](deviations.md)). Źródła: zwiad sesji 30
([movement-recon/README.md](../archive/recon/movement-recon/README.md), raporty `exp-*.md`), mapa kodu
[movement-recon/code-map.md](../archive/recon/movement-recon/code-map.md), [ADR-0009](../decisions/0009-movement.md).

## Cel

Drugi zestaw reguł ruchu oddziałów, wybierany na cały mecz: `standard` (dzisiejsza logika, wierna Remake'owi r16397)
albo `alternative` (kandydaci ze zwiadu). Użytkownik ocenia tryb w grze. Tryb ma wejść, jeśli wygląda naturalnie i daje
same korzyści. Tryb `standard` ma pozostać bit w bit taki jak dziś: ten sam hash, zapis i wynik poligonu.

## Elementy

| # | Element | Observable / Internal | Opis |
|---|---|---|---|
| E1 | Ustawienie meczu | Internal (przełącznik) | `enum class MovementMode : std::uint8_t { Standard, Alternative }` jako stan `World`, ustalany w konstruktorze (parametr z domyślnym `Standard`), niezmienny w trakcie meczu. Wpis w `World::visitFields` daje zapis, wczytanie, hash i fingerprint naraz. Wersja zapisu 2 → 3, a zapis w wersji 2 wczytuje się jako `Standard`. |
| E2 | Argument uruchomienia | Internal | `--movement-mode standard\|alternative` w `ApplicationOptions` / `parseCommandLine`, wzorem `--hand`, potem do `buildWorld` → `World`. Później opcja hosta lub świata (poza zakresem). Replay: tryb wejdzie do nagłówka replaya razem z seedem (ADR-0002 pkt 10). Pliku replaya dziś nie ma, więc teraz nic do zrobienia. |
| E3 | Parametry w danych | Internal | Nowa sekcja `alternative` w `assets_src/units/movement.json` (wszystkie klucze wymagane, jak reszta pliku): `orderDoneEvery` 3, `laneOffPenalty` 40, `laneWidth` 0, `leaderSwapAfter` 20, `rowDepartGap` 4, `leaderExtraCorrections` (E10). Struktura w `MovementRules` i wybór po trybie w miejscu użycia. Przełączniki mechanizmów są w kodzie, liczby w danych. |
| E4 | `orderDoneEvery` 3 | Observable | Kontrola końca rozkazu co 3 ticki zamiast 7: obroty do −57%, lepiej w 318 scenariuszach, gorzej w 40 (strategies.md). |
| E5 | P2: osobny kafel dla nieosiągalnego slotu | Observable (mało) | Przy rozkazie każdy slot poza mapą, nieprzechodni lub w innym obszarze `WalkConnect` niż dowódca dostaje w kolejności slotów pierwszy kafel spirali `findPlace`: przechodni, w obszarze dowódcy, nie zajęty przez obcego, nie będący slotem dokładnym i nie zarezerwowany wcześniej. Przydział liczy koszt do tego kafla, a członek dostaje go jako `orderTile` (`exact` = false). Rezerwacje są stanem grupy i idą do zapisu i hasha. Efekt: koniec „stosu” na brzegu (sharedTargets 213 → 0), −16% czasu w rodzinach brzegowych (exp-assign.md). |
| E6 | W2: zamiana zamiast pchania stojących swoich | Observable | Członek idący przez kafel członka tego samego oddziału, który stoi na swoim slocie, zamienia się z nim miejscem. Stojący idzie 2 kroki tam i z powrotem z wymianą, bez korekty grupy. Nie dotyczy przypadku, gdy celem idącego jest ten kafel albo idący sam jest odpychany. Efekt: pchnięcia −79%, korekty −87%, rozkaz −5% (exp-walk.md). |
| E7 | W1b: dowódca niepchalny | Observable | Dowódcy stojącego na swoim slocie (`exact`) w czasie rozkazu marszu nie da się zepchnąć, a w `getOutOfTheWay` nie liczy się jako pchalny. Po `leaderSwapAfter` tickach czekania członek tego oddziału robi z nim krótką zamianę (krok w bok i powrót). Członek bez dokładnego slotu, którego `closestTile` wypadł na kafel dowódcy, kończy chód w miejscu. Bez nowego stanu, bo próg czyta licznik czekania z zapisanej akcji chodu. Efekt z W2: zepchnięcia dowódcy 315 → 79. |
| E8 | R4: wymarsz szeregami przy obrocie | Observable | Tylko obrót przyciskiem (`orderGroupFormation`) o 90–270°. Szeregi nowego szyku ruszają po kolei od rzędu dowódcy co `rowDepartGap` ticków. Sloty i przydział bez zmian, zmienia się tylko tick wyjścia. Tick wymarszu jest polem `MemberOrderTask`, więc trafia do zapisu i hasha. Efekt (z W2 i W1b): obrót −23%, 180°: 144 → 106 ticków, pchnięcia 150 → 0 (exp-turn.md). |
| E9 | F6: pasy równoległe do trasy dowódcy | Observable | Przy rozkazie marszu liczona jest jedna trasa A* dowódcy do jego slotu. Pas członka to ta trasa przesunięta o offset członka względem dowódcy w chwili rozkazu. A* członka dolicza `laneOffPenalty` za kafel dalej niż `laneWidth` (Czebyszew) od pasa. Jeśli pas członka przecina kafel nieprzechodni, bez kary jest też korytarz dowódcy (sama trasa). Strefa wokół `orderTile` (promień szyku + 1) jest bez kary. Trasa dowódcy jest stanem grupy (zapis, hash). Efekt: rozłam przy górze 1440 → 0, formowanie −1,5%, dowódca −13% (exp-follow.md). |
| E10 | Rozkaz kończy się z dowódcą na slocie | Observable (mało) | Gdy wyczerpie się budżet korekt, rozkaz nie kończy się, dopóki dowódca nie stoi na swoim celu, o ile ten cel jest osiągalny. Dowódca dostaje wtedy dodatkowe korekty poza budżetem, najwyżej `leaderExtraCorrections`, co `orderDoneEvery`. Usuwa porażki dowódcy przy celu tuż za przeszkodą (F6: `D-n60r8-lakefar`, `mountainfar`). Nie mierzone, liczbę ustala poligon. |

Wszystkie elementy E4–E10 działają tylko w trybie `alternative`, a każda gałąź w kodzie pyta o tryb `World`.

## Determinizm i stan

- Nowy stan symulacji: tryb (E1), rezerwacje P2 (E5), tick wymarszu (E8), trasa dowódcy (E9), licznik dodatkowych
  korekt dowódcy (E10). Każdy z nich ma wpis `visit` (zapis, hash), bez `getenv`, bez czasu ściennego. Przy ponownym
  użyciu slotu puli wszystko jest zerowane.
- Trasa dowódcy zależy od zajętości kafli w chwili rozkazu, więc się jej nie przelicza po wczytaniu, tylko zapisuje.
  Ważność trasy jest wiązana z rozkazem grupy, a nie ze slotem puli plus `orderTile`.
- Remisy są stałe: kolejność slotów i indeks kafla.

## Weryfikacja

- `Standard`: istniejące testy bez zmian. Poligon (`movement-recon/harness`) z trybem `standard` daje CSV identyczne
  z buildem bez zmian.
- `Alternative`: testy zachowania (liczby z raportów `exp-*` jako progi lub kierunek zmian na małych scenariuszach),
  determinizm (dwa przebiegi i zapis → wczytanie → ten sam hash), wersja zapisu 3 i wczytanie 2.
- Połączenie E4–E10 jest niezmierzone, bo kandydatów mierzono osobno, a R4 przy `orderDoneEvery` 7. Po implementacji
  pełna macierz poligonu w obu trybach. Regresja połączenia wobec pojedynczych wariantów wraca do decyzji
  orkiestratora (wyłączenie elementu z trybu).

## Poza zakresem

Opcja hosta lub świata w UI, plik replaya, zmiany w trybie `standard` (P2 i E10 jako poprawki błędów obu trybów: do
decyzji użytkownika), obrót wokół środka szyku (P3 pivot, odrzucony przez użytkownika), W4, P1.
