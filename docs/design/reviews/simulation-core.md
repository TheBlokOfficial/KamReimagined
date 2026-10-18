# Przegląd projektu: rdzeń symulacji (przed rewizją ADR-0002)

- **Recenzent:** design-reviewer
- **Data:** 2026-10-18
- **Przedmiot:** [ADR-0002](../../decisions/0002-simulation-core.md), obecne `core::Rng`, `core::StateHasher`, `core::Fixed`
- **Źródła:** [simulation.md](../../research/kam-remake/simulation.md) (§1–3, §5–9), [overview.md](../../architecture/overview.md)
- **Cele docelowe:** lockstep MP, replaye, mapy do 1024×1024, tick 10 Hz, render z interpolacją

Reguła oceny: wierne ma być to, co gracz widzi i czuje (O = Observable). Wnętrze (I = Internal) ma być najlepsze dla nas, a nie podobne do Remake'a.

---

## 1. Tabela werdyktów

| ID | Element | Klasa | Werdykt | Uzasadnienie w skrócie |
|---|---|---|---|---|
| R1 | Algorytm RNG: Park-Miller (A=16807, M=2^31−1) | I | **replace** | Sekwencja liczb nie jest obserwowalna, a bit-zgodności z Remake'iem i tak nie będzie (ADR-0002, alternatywy). Słaba jakość statystyczna, okres 2^31, sekwencyjny stan. Zastępujemy go Philox4x32-10 (counter-based), szczegóły w §3 |
| R2 | Jeden globalny strumień RNG | I | **replace** | Każde dodatkowe losowanie gdziekolwiek przesuwa wszystkie kolejne. Psuje to złote testy, uniemożliwia zrównoleglenie i rozmywa desynce. Zastępujemy go strumieniami kluczowanymi `(domain, subject, nonce)` |
| R3 | Zużycie RNG jako część protokołu (random check co tick, losowanie na komendę, `Rand` w replayu) | I | **replace** | To protezy po braku hasha stanu. Wydanie komendy zmienia losowość walki gdzie indziej. Usuwamy je, a kontrolę spójności przejmuje hash stanu (H2–H5) |
| R4 | Rozkłady funkcji losujących (`KaMRandom(max)`, `I2`, `S1`, `S2`) | O (rozkład) / I (kwantyzacja) | **keep** | Zachowujemy rozkład: jednostajny na `[0,max)` i `[-r,r]`. Kwantyzacja 1/10000 w `S1`/`S2` i przekroczenie górnej granicy w `S2` są nieobserwowalne, więc ich nie odtwarzamy |
| R5 | Stałe ziarno przy ładowaniu mapy (Remake: 4) | O | **keep** (właściwość) | Gracz widzi, że ta sama misja zawsze startuje tak samo. Zachowujemy stałe ziarno inicjalizacji mapy, a jego wartość i algorytm są wewnętrzne |
| R6 | Losowość prezentacji (warianty dźwięków) na strumieniu symulacji | I, sprzężenie | **replace** | Remake musi pilnować, żeby dźwięki nie zużywały RNG zależnie od FOW. U nas audio i render mają własny, niedeterministyczny RNG, a symulacja nigdy go nie dotyka |
| T1 | Tick 10 Hz, prędkość gry zmienia tylko tempo, nadrabianie do 100 ticków | O | **keep** | To czasy i odczucie gry. Przypinamy testem |
| T2 | Zgrubna kolejność faz: skrypty → teren → (AIFields) → encje → zwierzęta → (pathfinding) → pociski → komendy | O częściowo (skrypty, opóźnienie komend) | **keep** | Kolejność jest widoczna dla skryptów misji i dla latencji komend. ADR pomija AIFields i pathfinding: trzeba je dopisać albo jawnie uzasadnić brak |
| T3 | Przeplot „ręka po ręce” (grupy → jednostki → budynki → FOW → … w każdej ręce) | I, przeciek | **replace** | Kolejność system-major po pulach i jawne reguły rozstrzygania remisów, patrz §4 |
| T4 | Logistyka i konstrukcje rotacyjnie: `tick mod liczbaRąk = id` | I, przeciek | **open** | Czas reakcji tragarzy zależy od liczby graczy. Pytanie w §7 |
| T5 | Teren: co tick co 200. kafel (`TERRAIN_PACE`) | O (okres 200 ticków, rozłożenie faz) / I (skan) | **replace** | Zamiast skanu harmonogram (timer wheel) tylko dla aktywnych kafli, z fazą `f(tileIndex)` taką jak w Remake'u |
| T6 | Kadencje okresowe: walka grupy co 5, rozkaz co 7, FOW co 10, regeneracja 1 HP/100, kondycja −1/10 | O (okresy) | **keep** | Okresy są liczbami gry. Globalne `tick mod N` jest najprostsze i przy setkach grup wystarczy. Fazowanie per encja dopiero po pomiarze |
| T7 | Zdarzenia skryptów wołane synchronicznie ze środka aktualizacji encji | I, przeciek do skryptów | **open** | Zależy od ADR-a skryptów. Pytanie w §7 |
| E1 | Pule per typ i uchwyty generacyjne, iteracja po indeksie | I | **keep** | Najlepszy wybór: deterministyczny, bez ref-countingu, cache-friendly. Free-lista musi być LIFO i deterministyczna |
| E2 | Osobny UID z permutacją 24-bit `(uid+8765423) mod 16777213 + 1` | I | **replace** | Permutacja służyła pickingowi kolorem, którego nie mamy. Wprowadzamy jeden identyfikator `EntityId<T>`: 32-bit indeks i 32-bit generacja, używany w komendach, zapisach i replayach |
| E3 | Hierarchia klas jednostek i budynków (dziedziczenie) | I | **replace** | Typ jako dane (definicja) plus tag rodzaju. Zachowanie przez `std::variant` zadań i akcji, bez wirtualnych obiektów na stercie |
| E4 | Dwie warstwy: Zadanie (maszyna faz) → Akcja (krok na tick) | I, kodujące O | **keep** | Fazy i czasy zadań odtwarzają widoczną sekwencję pracy. Implementujemy je jako POD w `std::variant` z jawnym `phase`: serializacja jest wtedy trywialna |
| E5 | Śmierć jako flaga i odroczone usunięcie | I | **keep** | Usuwamy w jawnym kroku na końcu ticku, bez liczników wskaźników. Posiadacze uchwytów sprawdzają ważność przy użyciu |
| E6 | AI mutuje stan bezpośrednio | I | **replace** | AI emituje `sim::Command` do kolejki bieżącego ticku, wykonywane na jego końcu. Widoczny moment działania się nie zmienia (ten sam tick) |
| C1 | Komenda jedyną drogą zmian z zewnątrz, komendy ticku N na końcu ticku N | O (latencja) | **keep** | To samo w SP i MP (SP: opóźnienie 0, czyli koniec bieżącego ticku, jak w Remake'u) |
| C2 | Format komend: typowany ładunek, cel przez UID z wyszukiwaniem liniowym | I | **replace** | `std::variant` struktur POD, wersjonowany kodek binarny, cel jako `EntityId<T>` walidowany w O(1) |
| C3 | Kolejność komend w obrębie ticku | I, przeciek | **replace** (uzupełnienie) | ADR milczy. Wprowadzamy kanoniczny porządek `(handIndex, seq)`, niezależny od kolejności przyjścia pakietów |
| C4 | Opóźnienie MP: `Ceil(speed*(maxRTT/200+1.2))`, zakres [2, 32], strojenie co 40 ticków, `MAX_SCHEDULE=100` | O (input lag w MP) | **keep** | Liczby bazowe przyjmujemy z Remake'a. Każda poprawka (np. estymacja jittera) idzie do deviations.md |
| C5 | Natychmiastowe potwierdzenie rozkazu (dźwięk, znacznik) przed jego wykonaniem w MP | O | **open** | Pytanie w §7 |
| C6 | Replay = `.bas` i kolejka `{Tick, Rand, komenda}` | I | **replace** | Stan początkowy (lub ziarno i mapa) z `{tick, hand, seq, command}`, plus hash co K ticków zamiast `Rand` |
| S1 | Snapshot do interpolacji (ADR: poprzedni i bieżący) | I | **keep** (z doprecyzowaniem) | Kierunek jest dobry. Specyfikacja (SoA gęste po slocie, flagi) w §5. `PrevPrev` z Remake'a jest zbędny |
| S2 | Interpolacja `tickLag = 1 − czasOdTicku/interwał` (render o tick z tyłu) | O (płynność, latencja wizualna) | **keep** | Odczucie ruchu. Alfa liczona w float po stronie renderu |
| S3 | Budynki i teren bez interpolacji | O | **keep** | Render czyta je przez widoki tylko do odczytu, między tickami |
| S4 | Jedna pętla, tick ma priorytet nad renderem | I | **keep** (MVP) | Snapshot jest granicą, która później pozwoli przenieść symulację na osobny wątek |
| H1 | Kontrola desynców tylko przez stan RNG | I | **keep** (decyzję ADR o zastąpieniu hashem) | ADR już to zastępuje hashem stanu |
| H2 | Zakres hasha: „pełny stan co N ticków” | I | **replace** | Hash hierarchiczny (sekcje, chunki terenu, pule) z cache'em brudnych chunków, patrz §6 |
| H3 | Osobny kod hashowania obok zapisu | I | **replace** | Jeden wizytor `visit(Archive&)` dla save, load i hash, żeby żadne pole nie wypadło z hasha |
| H4 | Algorytm: FNV-1a 64 bajt po bajcie | I | **open** | Wystarczy, jeśli z cache'em chunków koszt < 1 ms na tick. Pytanie w §7 |
| H5 | Częstotliwość wymiany hasha w MP | I | **replace** | Hash szczytowy (8 B) co tick, doklejany do pakietu komend. Drzewo podhashy tylko na żądanie po niezgodności |
| A1 | Arytmetyka ruchu i odległości w `Fixed` Q16.16 | I, przeciek | **replace** (doprecyzowanie) | Kroki ruchu jako liczniki całkowite, kwadraty odległości w int64, patrz §4 (P4) |

**Liczba werdyktów:** keep 15, replace 16, open 4 (razem 35).

---

## 2. Propozycje uszeregowane według wpływu

| # | Propozycja | Wpływ | Koszt | Ryzyko | Elementy |
|---|---|---|---|---|---|
| P1 | **RNG counter-based Philox4x32-10 ze strumieniami `(domain, subject, nonce)`**. Usuwamy RNG z protokołu (random check, losowanie na komendę). Losowość prezentacji wychodzi poza symulację | Wysoki: losowanie w jednym systemie nie zmienia wyników w innych, złote testy są stabilne, desync widać lokalnie, droga do jobów jest otwarta, w zapisie zostaje tylko ziarno | Niski: ok. 1 dzień, wymiana `core::Rng` i jego testów | Niskie. Główne ryzyko to ponowne użycie tego samego klucza w ticku (skorelowane wyniki), co łapie strażnik debug (§3.4) | R1, R2, R3, R6 |
| P2 | **Hierarchiczny hash stanu na wspólnym wizytorze serializacji**. Hash szczytowy co tick w MP, drzewo podhashy na żądanie, cache brudnych chunków terenu 32×32 | Wysoki: desync wykryty w ticku, w którym powstał, i zlokalizowany do sekcji, chunku lub encji. Hash jest zawsze kompletny (H3). Koszt przy mapie 1024² jest ograniczony | Średni: 2–4 dni razem z `Archive` dla save/load | Niskie. Trzeba pilnować, by cache'e wpływające na wynik były albo hashowane, albo odbudowywane deterministycznie | H2, H3, H5, C6 |
| P3 | **Tick system-major z jawnymi regułami remisów**. Kadencja logistyki niezależna od liczby rąk (po decyzji T4) | Średnio-wysoki: prostsza i szybsza iteracja po pulach, likwidacja przewagi niższego indeksu ręki, przygotowanie pod równoległość faz (FOW, pathfinding) | Niski–średni | Średnie. Subtelna zmiana rozstrzygnięć remisów (walka w tym samym ticku, rezerwacja kafla, przydział towaru) wymaga testów scenariuszowych | T3, T4 |
| P4 | **Ruch na licznikach całkowitych, odległości w int64**. Pozycja w kaflu to `step/StepsPerTile`, a `Fixed` służy tylko do wyprowadzeń. Do tego helpery `distSq` w int64 | Wysoki dla wierności: `Fixed(1)/7` dodane 7 razy daje 65534 raw zamiast 65536, więc jednostka „nie dochodzi” do środka kafla i liczba kroków się rozjeżdża. Przy 1024² `dist²` przekracza zakres Q16.16 (±32768) i cicho się zawija | Niski | Niskie | A1 |
| P5 | **Teren i wzrost na harmonogramie** (timer wheel / kolejka zdarzeń po ticku) z fazą `f(tileIndex)` jak w Remake'u | Średni: koszt O(aktywne kafle) zamiast 5243 kafli na tick przy 1024², przy identycznym rytmie wzrostu | Niski–średni | Niskie, jeśli `f` zostanie przypięta testem (§7, Q-T5) | T5 |
| P6 | **Komendy jako `std::variant` POD, kanoniczny porządek `(hand, seq)`, AI przez komendy** | Średni: jedna ścieżka walidacji (AI nie ma ścieżek omijających zasady), testowalność AI w izolacji, prosty replay | Średni | Niskie (AI w tym samym ticku, więc bez zmiany widocznego czasu) | C2, C3, E6 |
| P7 | **`EntityId<T>` = uchwyt generacyjny jako jedyny identyfikator** (zamiast osobnego UID) | Niski–średni: usuwa mapę UID→uchwyt i jedną klasę błędów | Niski | Niskie. Zapis musi zachować numery slotów i dziury w pulach | E2 |
| P8 | **Snapshot SoA gęsty po slocie** (§5) | Średni dla płynności i późniejszej wielowątkowości | Niski | Niskie | S1 |
| P9 | **Zadania i akcje jako warianty POD** zamiast hierarchii klas | Średni: modułowość, trywialny save/hash | Średni (rozkłada się na całą implementację jednostek) | Niskie | E3, E4 |

---

## 3. RNG: rekomendacja gotowa do briefu implementera

### 3.1 Czy losowanie jest obserwowalne?
- **Nieobserwowalne:** konkretna sekwencja liczb, algorytm, okres i to, który system losuje pierwszy. Gracz nie odróżni Park-Millera od Philoxa, a bit-zgodności z replayami Remake'a i tak nie mamy.
- **Obserwowalne:** prawdopodobieństwo każdego rzutu (np. trafienie wręcz `(Attack[+AttackHorse]) div Defence >= Random(101)`), niezależność rzutów (brak widocznych serii) i to, że misja zawsze startuje tak samo (R5).
- **Wniosek:** zgodność ze strumieniem Park-Millera nie daje nic, za to kosztuje sprzężenie całej gry z kolejnością wywołań. Wierność zapewniamy testami formuł z wstrzykniętą wartością rzutu i testami rozkładu, a nie testami sekwencji.

### 3.2 Algorytm
**Philox4x32-10** (Salmon i in., SC'11, „Random123”, wystandaryzowany w C++26 jako `std::philox4x32`). Uzasadnienie:
- counter-based: wynik to czysta funkcja `(klucz, licznik)`, bez stanu sekwencyjnego
- przechodzi BigCrush
- tylko mnożenia 32×32→64, XOR i dodawanie, więc jest przenośny i deterministyczny na każdym kompilatorze
- ok. 30 linii kodu
- ma znane wektory testowe

Odrzucone:
- PCG32/xoshiro z osobnymi strumieniami per domena: proste, ale w obrębie domeny nadal sekwencyjne i zależne od kolejności, a stan każdego strumienia trzeba zapisywać
- SplitMix64 jako hash klucza: brak formalnej gwarancji jakości dla strukturalnych liczników
- Squares: wymaga specjalnych kluczy

Funkcja blokowa (do `core`, `constexpr`):
```
kM0 = 0xD2511F53, kM1 = 0xCD9E8D57, kW0 = 0x9E3779B9, kW1 = 0xBB67AE85
round(c, k): p0 = u64(kM0)*c[0]; p1 = u64(kM1)*c[2]
             c = { hi(p1) ^ c[1] ^ k[0], lo(p1), hi(p0) ^ c[3] ^ k[1], lo(p0) }
philox4x32_10(c, k): round(c,k); 9x { k[0]+=kW0; k[1]+=kW1; round(c,k) }
```
Wektory KAT (implementer weryfikuje je z `kat_vectors` Random123 i z [rand.predef] C++26):
- `ctr=0, key=0 → {0x6627e8d5, 0xe169c58d, 0xbc57ac4c, 0x9b00dbd8}`
- dla adaptera silnika w teście: `std::philox4x32` z domyślnym ziarnem daje jako 10000. wynik `1955073260`

### 3.3 Klucz, licznik i API
- **Klucz:** 64-bitowe ziarno partii `seed` (`k[0]=lo`, `k[1]=hi`), wybierane przez hosta i zapisywane w nagłówku zapisu i replaya.
- **Licznik:**
  - `c[0]` = numer bloku w strumieniu
  - `c[1]` = `nonce` (domyślnie numer ticku)
  - `c[2]` = `subject` (indeks slotu encji, indeks kafla albo 0)
  - `c[3]` = `domain` (16 bit) | `salt` (16 bit)
- Jeden blok daje 4 wyniki u32, które strumień trzyma w buforze.

```cpp
namespace kr::core {

using PhiloxCounter = std::array<std::uint32_t, 4>;
using PhiloxKey = std::array<std::uint32_t, 2>;
[[nodiscard]] constexpr PhiloxCounter philox4x32_10(PhiloxCounter counter, PhiloxKey key) noexcept;

struct RngKey {
    std::uint64_t seed;
    std::uint16_t domain;   // sim::RngDomain, values append-only (replays, saves)
    std::uint16_t salt;     // optional sub-purpose within a domain, default 0
    std::uint32_t subject;  // entity slot index, tile index or 0
    std::uint32_t nonce;    // tick number by default
};

// Cheap value type, lives on the stack for one update; never stored in sim state.
class RandomStream {
public:
    explicit RandomStream(const RngKey& key) noexcept;
    std::uint32_t nextU32() noexcept;
    std::int32_t below(std::int32_t max) noexcept;               // [0, max), max > 0; (u64(x) * max) >> 32
    std::int32_t between(std::int32_t lo, std::int32_t hi) noexcept; // [lo, hi] inclusive
    std::int32_t signedRange(std::int32_t range) noexcept;       // [-range, range] (KaMRandomI2)
    bool chance(std::int32_t num, std::int32_t den) noexcept;    // P = num / den
    Fixed unit() noexcept;                                       // [0, 1), top 16 bits
    Fixed belowFixed(Fixed max) noexcept;                        // [0, max) at raw resolution (KaMRandomS1)
    Fixed signedFixed(Fixed range) noexcept;                     // [-range, range] at raw resolution (KaMRandomS2)
    [[nodiscard]] std::uint32_t drawCount() const noexcept;      // for debug logs
};

} // namespace kr::core
```

Reguły:
1. Każde wywołanie zużywa dokładnie jedno u32. Bez odrzucania próbek: bias multiply-shift wynosi ≤ max/2^32, jest nieobserwowalny i porównywalny z `Trunc` Remake'a.
2. Nigdy nie używamy `std::uniform_*_distribution`, bo jest zdefiniowana implementacyjnie.
3. `sim::World::rng(RngDomain, subject, salt = 0)` buduje klucz z `seed` i bieżącego ticku. Zasada: jeden strumień na `(domain, salt, subject)` na tick. Tworzy się go raz na początku aktualizacji danej encji lub kafla i przekazuje w dół.
4. Domeny sekwencyjne (skrypty, planer AI ręki) używają `subject = 0` lub `subject = handIndex` i jednego strumienia na tick.
5. Domeny startowe:
   - `MapInit`: `nonce` = stałe 0, co realizuje R5
   - `MapGen`: zastępuje osobny xorshift RMG
   - pozostałe: `Combat`, `Projectile`, `Animal`, `Terrain`, `Unit`, `Ai`, `Script`
6. W stanie symulacji i w zapisie RNG zajmuje tylko `seed`. Numer ticku i tak jest zapisywany.
7. Usuwamy `Rng::getSeed/setSeed` jako mechanizm kontroli. Desynce wykrywa hash (H2).

### 3.4 Wsparcie diagnostyki
- **Strażnik debug:** `World` zbiera klucze strumieni utworzonych w bieżącym ticku (posortowany `std::vector`, czyszczony co tick) i assertuje duplikaty. Nie wpływa na wynik.
- **`KR_RNG_TRACE`** (odpowiednik `DBG_RNG_SPY`) loguje `(tick, domain, salt, subject, drawCount)` po zakończeniu każdego strumienia. Porównanie logów dwóch klientów od razu wskazuje encję.

---

## 4. Ukryte sprzężenia (Internal przeciekające do Observable)

| # | Sprzężenie w Remake'u | Widoczny skutek | Jak zachować efekt bez sprzężenia |
|---|---|---|---|
| K1 | Przeplot ręka po ręce (T3) | W remisach w obrębie ticku (dwie jednostki zadają cios w tym samym ticku, dwie rezerwują ten sam kafel, dwóch tragarzy bierze ten sam towar) wygrywa ręka o niższym indeksie | Fazy system-major po pulach w porządku slotów. Remisy, które mają znaczenie, rozstrzygamy jawną regułą zależną od stanu, a nie od miejsca w pętli (np. rezerwacja kafla: kto pierwszy zgłosił w poprzednim ticku, potem `EntityId`). Walka zostaje sekwencyjna: kto ma krok animacji 5 wcześniej w porządku slotów, trafia pierwszy. Test scenariuszowy przypina, że obie strony mają statystycznie równe szanse |
| K2 | Logistyka per ręka co `liczbaRąk` ticków (T4) | Tragarze reagują co 0,1 s przy 1 ręce i co 0,8 s przy 8 rękach | Stały okres `K` niezależny od liczby rąk, z rozłożeniem `tick mod K == hand mod K`, żeby koszt się rozkładał. Wartość `K` wymaga researchu, a zmianę zapisujemy w deviations.md |
| K3 | Globalny strumień RNG (R2, R3) | Dowolna komenda, dźwięk czy nowe losowanie zmienia wyniki walk w innym miejscu mapy | P1: strumienie kluczowane |
| K4 | Dźwięki losowane z RNG symulacji (R6) | Ryzyko desynca zależnego od FOW lokalnego gracza | Symulacja emituje zdarzenie (np. `UnitHit{id, kind}`), a wariant dźwięku losuje audio z własnego RNG |
| K5 | Skan terenu co 200. kafla (T5) | Rytm wzrostu: każdy kafel co 200 ticków, opóźnienie pierwszej fazy od 1 do 200 ticków zależnie od położenia, przestrzenne rozłożenie dojrzewania | Harmonogram: obiekt rosnący planuje następny krok na najbliższy tick `t`, dla którego `t mod 200 == f(tileIndex)`. Wynik jest identyczny przy koszcie O(aktywne) |
| K6 | Prędkość `1/StepsPerTile` kafla na tick w floatach Remake'a; u nas groziłoby to akumulacją błędu `Fixed` (A1) | Liczba ticków na kafel to obserwowalny czas marszu | Całkowity licznik `step ∈ [0, StepsPerTile)`. Pozycja ułamkowa jest wyprowadzana tylko do renderu i hit-testów |
| K7 | Synchroniczne zdarzenia skryptów (T7) | Skrypt widzi i modyfikuje stan w połowie aktualizacji encji | Kolejka zdarzeń skryptowych opróżniana w zdefiniowanym punkcie ticku. Decyzja w ADR-ze skryptów (Q-T7) |
| K8 | Kolejność iteracji = kolejność tworzenia (lista z kompaktowaniem) vs u nas ponowne użycie slotów | Ewentualnie tylko w remisach (K1) | Po K1 kolejność slotów przestaje mieć widoczne znaczenie. Free-lista LIFO zostaje deterministyczna |
| K9 | (nasze ryzyko) `std::sort` niestabilny, rozkłady `std::` | Desync między bibliotekami standardowymi | Tylko `std::stable_sort` albo sortowanie po pełnym kluczu (z `EntityId` na końcu). Zakaz rozkładów `std::` w `sim`. Reguła trafia do CLAUDE.md lub linta |
| K10 | Śmierć jako flaga: systemy aktualizowane później w tym samym ticku widzą „umierającą” encję | Moment, od którego jednostka przestaje być celem | Ta sama semantyka: flaga `dying` ustawiana od razu i sprawdzana przez celowanie, usunięcie ze slotu na końcu ticku. Test: zabita jednostka nie zadaje ciosu w kolejnych ticku |

---

## 5. Snapshot do interpolacji: specyfikacja

| Aspekt | Propozycja |
|---|---|
| Zawartość | Tylko encje ruchome (jednostki, zwierzęta, pociski), SoA gęste po indeksie slotu: `generation`, `posX/posY` (Fixed raw), `direction`, `animId`, `animStep`, `owner`, `flags` (`kNoInterpolate` przy wejściu do budynku, spawnie i teleporcie) |
| Bufory | Dwa bufory `prev` i `curr` po stronie konsumenta (`game`), zamieniane wskaźnikiem. Symulacja wypełnia `curr` na końcu ticku, po komendach i sweepie usunięć |
| Dopasowanie | `prev[slot]` jest ważny, gdy `prev.generation[slot] == curr.generation[slot]`. W przeciwnym razie rysujemy `curr` bez interpolacji. Koszt O(1), bez map |
| Nadrabianie ticków | Przy serii ticków w jednej klatce snapshot wypełniamy tylko dla dwóch ostatnich |
| Alfa | `alpha = czasOdTicku / interwał(speed)`, float w renderze (poza symulacją). Pozycja = lerp(prev, curr). Klatki animacji zmieniają się co tick, bez interpolacji (zgodnie z odczuciem oryginału) |
| Reszta stanu | Budynki, teren i FOW render czyta przez widoki `const` między tickami. To bezpieczne w jednej pętli. Przy przyszłym wątku symulacji przechodzimy na trzy bufory i kopię brudnych chunków |
| Koszt | Ok. 24–32 B na encję. 10 tys. encji to ok. 300 KB na tick, czyli pomijalnie mało |

---

## 6. Hash stanu: specyfikacja

| Aspekt | Propozycja |
|---|---|
| Źródło prawdy | Jeden szablon `visit(Archive&)` na typ stanu. `SaveArchive`, `LoadArchive` i `HashArchive` (na `StateHasher`) korzystają z tego samego kodu, więc pole dodane do zapisu automatycznie trafia do hasha |
| Hierarchia | `world` = hash z `{tick, seed, terrainRoot, pool[unit], pool[house], pool[group], hands[], projectiles, scripts, ai}`. `terrainRoot` = hash z hashy chunków 32×32 (1024 chunki przy 1024²) |
| Inkrementalność | Chunk terenu ma bit `dirty` ustawiany przez każdą mutację kafla. Przeliczamy tylko brudne chunki. Pule (tysiące encji) przeliczamy w całości, bo to tanie |
| Częstotliwość | MP: `world` co tick, 8 B w pakiecie komend. Przy niezgodności peery wymieniają podhashe w dół drzewa do chunku lub slotu, a potem zrzucają stan tej encji do pliku diagnostycznego. Replay: `world` co K=10 ticków. Testy: co tick |
| Cache'e | Cache pathfindingu i podobne struktury albo są w hashu, albo są dowodnie odbudowywalne z hashowanego stanu. Decyzja per cache, wpisana przy jego definicji |
| Testy infrastruktury | Dwa przebiegi tego samego replaya dają identyczny `world` w każdym ticku. `save → load → hash` jest równe hashowi przed zapisem. Dwie instancje `World` w jednym procesie porównywane co tick (CI) |

---

## 7. Pytania otwarte (dokładne)

| ID | Pytanie | Kto i jak |
|---|---|---|
| Q-T4 | Czy w Remake'u `UpdateState` konstrukcji i dostaw ręki `h` naprawdę działa tylko przy `tick mod liczbaRąk == h`, czy liczba rąk obejmuje rękę zwierząt i ręce nieaktywne? Jaką kadencję miał oryginalny KaM (TSK/TPR)? Jaka wartość `K` daje odczucie typowej misji (2–6 rąk)? | Research (`KM_Hand.pas:2099-2135`, `KM_HandLogistics`). Decyzja i wpis w deviations.md |
| Q-T5 | Jaka jest dokładna funkcja `f(tileIndex)`, czyli który kafel jest obsługiwany w którym ticku (`TERRAIN_PACE`)? Co robi skan, a co jest poza nim (padające drzewa co tick)? | Research (`KM_Terrain.pas:5410+`). Potem test przypinający |
| Q-T7 | Czy zdarzenia skryptów mogą przejść do kolejki opróżnianej na końcu fazy encji (opóźnienie ≤ 1 faza, ten sam tick) bez łamania istniejących skryptów misji, np. `ProcUnitDied` czytającego stan martwej jednostki? | ADR skryptów: przegląd użyć w kampaniach i mapach Remake'a |
| Q-C5 | Czy Remake w MP pokazuje potwierdzenie rozkazu (głos jednostki, znacznik celu) w chwili kliknięcia, czy dopiero po wykonaniu komendy (`tick+delay`)? | Research GIP i UI. Jeśli dopiero po wykonaniu, proponujemy natychmiastowe potwierdzenie jako odstępstwo |
| Q-H4 | Ile kosztuje `HashArchive` na FNV-1a bajt po bajcie przy 1024² z typową liczbą brudnych chunków na tick? Jeśli > 1 ms, przechodzimy na XXH3-64 (dołączony do builda) albo FNV na słowach 64-bit | Benchmark po implementacji `Archive` |
| Q-E6 | (pochodne) Czy AI ma działać na wszystkich peerach (deterministycznie, jak w Remake'u), czy tylko u hosta i rozsyłać komendy? Wariant z hostem odciąża klientów i pozwala na niedeterministyczne AI, ale dodaje AI opóźnienie MP (zmiana odczucia) | Po MVP, w ADR-ze sieci |

---

## 8. Co przypiąć testem liczbami z oryginału

| Obszar | Liczba lub reguła (źródło: simulation.md) | Rodzaj testu |
|---|---|---|
| Tick | 100 ms. Prędkość dzieli interwał. Nadrabianie ≤ 100 ticków na aktualizację. Ticki liczone od 1 | Jednostkowy na `game::Session` |
| Czas gry | Czas pokoju = `Peacetime*600` ticków. Odpoczynek robotnika = `WorkerRest*10` ticków | Scenariusz |
| Komendy | Komenda ticku N działa na końcu ticku N, a efekt jest widoczny w stanie po ticku N. SP: opóźnienie 0 | Jednostkowy |
| Opóźnienie MP | `Ceil(speed*(maxRTT/200+1.2))`, obcięte do [2, 32], przeliczane co 40 ticków. `MAX_SCHEDULE=100` | Jednostkowy (`net`) |
| Ruch | Jednostka typu X przechodzi kafel w dokładnie `StepsPerTile(X)` ticków | Scenariusz per typ |
| Teren | Każdy kafel aktywny co 200 ticków, w fazie `f(tileIndex)` (po Q-T5). Etapy wzrostu zboża, wina i drzew w wielokrotnościach 200 | Scenariusz |
| Walka wręcz | Trafienie w kroku animacji 5, gdy `(Attack[+AttackHorse]) div Defence >= roll`, `roll ∈ [0,100]`. Trafienie = −1 HP. Testy z wstrzykniętym `roll` na granicach (0, q, q+1, 100) i test rozkładu P(hit) = min(1, (q+1)/101) | Formuła i chi-kwadrat |
| Grupy | Walka co 5 ticków, wykonanie rozkazu co 7 | Scenariusz |
| Regeneracja i głód | +1 HP co 100 ticków. Kondycja maks. 2700, −1 co 10 ticków (45 min) | Jednostkowy |
| FOW | Aktualizacja co 10 ticków przy dynamicznym FOW. Progi 255 / zanik 12 / min. 80 / render 160 | Jednostkowy |
| Interpolacja | `tickLag = 1 − czasOdTicku/interwał`. Budynki i teren bez interpolacji | Jednostkowy (render) |
| Start misji | Dwa ładowania tej samej mapy dają identyczny hash `world` po ticku 0 (R5) | Determinizm |
| RNG (nie z oryginału) | KAT Philox4x32-10 (§3.2). `below(max)` w `[0,max)` dla skrajnych `max`. Jednostajność `below(101)` (chi-kwadrat). Różne `subject` lub `nonce` dają niezależne strumienie | Jednostkowy (`core`) |

---

## 9. Zmiany do wprowadzenia w ADR-0002 (podsumowanie)
1. **Pkt 2:** zamienić „ręce w kolejności indeksów, w każdej: grupy → …” na fazy system-major. Dopisać AIFields i pathfinding. Kadencję logistyki oznaczyć jako otwartą (Q-T4).
2. **Pkt 3:** dopisać kanoniczny porządek `(hand, seq)`, AI przez komendy i brak zużycia RNG przez komendy.
3. **Pkt 4:** dopisać regułę liczników całkowitych dla ruchu i int64 dla `distSq`.
4. **Pkt 5:** Philox4x32-10, strumienie `RngKey`, w stanie tylko `seed`, osobny RNG prezentacji.
5. **Pkt 6:** `EntityId<T>` (indeks i generacja) jako jedyny identyfikator. Zachowanie przez warianty POD zadań i akcji.
6. **Pkt 8:** specyfikacja snapshotu z §5.
7. **Pkt 9:** hash hierarchiczny na wspólnym wizytorze `Archive`, co tick w MP.
8. **Konteksty i alternatywy:** usunąć uzasadnienie „Park-Miller dla zgodności liczb”, bo jest sprzeczne z odrzuceniem bit-zgodności.
