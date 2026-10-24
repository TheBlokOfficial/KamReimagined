# Friendly fire strzelców: analiza i propozycja wzmocnienia

Status: **propozycja do dyskusji, niewiążąca.** Liczby pochodzą z uproszczonej symulacji Monte Carlo, a nie z gry ani
z testów `sim`. Diagnozy w sekcji 5 są hipotezami. Przed wdrożeniem potrzebna jest decyzja użytkownika, odstępstwo
w [deviations.md](deviations.md) i zmiana [ADR-0011](../decisions/0011-combat.md) (wycinek C5b, lądowanie pocisku).

Pochodzenie: rozmowa projektowa z 2026-10-24, po [sesji 29](../sessions/2026-10-24-combat-impl-1.md). Sesja była
darmowa i chmurowa (Claude Code w chmurze, na darmowych tokenach z puli 100 USD), bez stacku agentów (`stack:*`),
bez kodu i bez raportu sesji. Research internetowy zrobił jeden zwykły subagent. Jego dostęp był ograniczony
(fora knightsandmerchants.net i Steam zablokowane przez proxy, treść tylko ze streszczeń wyszukiwarki). Kopia
referencyjna Remake'a nie była dostępna, więc fakty o mechanice pochodzą z raportów w `docs/research/kam-remake/`.

Cel użytkownika: zmniejszyć opłacalność strzelców w starciach w zwarciu. W Remake'u wystarczą 2–3 rzędy wręcz, żeby
zatrzymać wroga i dać swoim strzelać. Układ standardowy (zwarcie z przodu, strzelcy z tyłu) ma zostać opłacalny.
Friendly fire ma być mechaniką, która to robi.

## 1. Wybór celu (stan obecny, r16397)

Źródła: [combat-warrior.md](../research/kam-remake/combat-warrior.md) Q1/Q2, ADR-0011 pkt 4.

- Strzelec **losuje cel z równym prawdopodobieństwem** spośród wrogów w swoim polu ostrzału. Nie wybiera ani
  najbliższego, ani najdalszego, ani środka.
- Pole ostrzału: wycinek 90° wokół kierunku, w który patrzy strzelec, w odległości 4–10,99 kafla.
- Wojownicy mają pierwszeństwo przed cywilami. Bliskość, typ jednostki i to, czy wróg walczy z kimś naszym, nie mają
  znaczenia.
- Gałąź „najbliższy” jest w kodzie Remake'a, ale martwa (`FEAT_ARCHER_RANDOM_TARGETS = True`).
- Strzelec szuka celu tylko stojąc i patrząc w kierunku formacji. W marszu nie strzela.
- Rozkaz ataku obraca strzelca, ale nie wymusza strzału w kliknięty cel.

## 2. Rozrzut i trafienie (stan obecny)

Źródło: [combat-projectiles.md](../research/kam-remake/combat-projectiles.md) §4, §6.

Punkt lądowania to przewidziana pozycja celu plus przesunięcie losowane jednostajnie w kwadracie:

| Pocisk | Rozrzut (cel stoi) | Cel idzie (~0,1 kafla/tick) |
|---|---|---|
| strzała | ±0,26 kafla | ±0,46 |
| bełt | ±0,29 | ±0,49 |
| kamień z procy | ±0,26 | ±0,46 |

- Rozrzut nie zależy od odległości.
- Trafiona zostaje najbliższa jednostka w promieniu 1 kafla od punktu lądowania, z szansą `1 − odległość`.
- Potem rzut na obrażenia `dmg% = Round(Attack / max(Defence + tarcza, 1))`. Friendly fire używa tego samego rzutu
  przeciw obronie trafionego. Przykłady:

  | Pocisk | Trafiony | Szansa |
  |---|---|---|
  | strzała | własny pikinier | ~21% |
  | strzała | własna milicja | ~61% |
  | bełt | własny pikinier | ~41% |

- **Ochrona sojuszników:** gdy na wylosowanym kaflu stoi nasza jednostka, strzelec celuje dokładnie w bieżącą pozycję
  celu, bez rozrzutu.

Historia w changelogu Remake'a (subagent, plik `Changelog.txt`):

- r2039 (2011): friendly fire dodany celowo.
- r2678 (2011): naprawiony błąd „łucznicy często strzelali we własne wojska, gdy wróg szarżował, przez przewidywanie
  pozycji”. Wtedy prawdopodobnie powstała ochrona sojuszników.

Friendly fire istnieje więc nominalnie, ale w praktyce prawie nie działa. Martwy test sojuszu (`FRIENDLY_FIRE = True`)
nie ma znaczenia, bo rozrzut i tak nie sięga sąsiadów.

## 3. Model symulacji

Skrypt Python w scratchpadzie sesji chmurowej, poza repo. Opis wystarcza do odtworzenia.

- **Siatka:** jednostki na środkach kafli, szerokość 12–14 kafli.
  - Wróg: `E` rzędów (y = 0 to linia styku, dalej y = −1, −2, …).
  - Nasze zwarcie: `R` rzędów (y = 1..R).
  - Nasi łucznicy: 2 rzędy tuż za zwarciem.
- **Strzał:** łucznik losowany jednostajnie. Cel losowany jednostajnie z wycinka N (`|dx| ≤ −dy`, `dy < 0`),
  `4 ≤ d ≤ 10,99`.
- **Lądowanie:** cel + `U[−j, j]²`, docisk odległości do `[4; 10,99]`, opcjonalnie ochrona sojuszników.
- **Hit-test:** najbliższa jednostka w promieniu 1, przechodzi z szansą `1 − d`.
- **Wynik:** odsetek strzałów trafiających wroga albo swojego, przed rzutem na obrażenia.
- **Uproszczenia:**
  - wszyscy stoją, więc nie ma błędów predykcji, które są głównym źródłem friendly fire w Remake'u;
  - pozycje są idealne, bez przesunięć w walce;
  - brak docisku do granic mapy i brak efektu śmierci celu w locie (przy odstępstwie #23 pocisk szuka wtedy
    sąsiada).

## 4. Wyniki

### 4.1. Ile friendly fire jest dziś

Przy rozrzucie ±0,26 friendly fire wynosi **0,0%** we wszystkich układach (wróg 2/4/6 rzędów, zwarcie 2/3 rzędy),
z ochroną sojuszników i bez niej.

- Sąsiad z linii styku stoi o 1 kafel. Pocisk ląduje najdalej ok. 0,37 kafla od celu (róg kwadratu ±0,26), więc
  zawsze bliżej celu niż naszego żołnierza.
- Ochrona sojuszników przy stojących celach nic nie zmienia.

### 4.2. Większy rozrzut (bez ochrony sojuszników)

| Rozrzut | Trafia wroga | Trafia swojego |
|---|---|---|
| ±0,26 | ~80% | 0% |
| ±0,5 | ~62% | 0% |
| ±0,7 | 52–55% | 0,3–2,5% |
| ±1,0 | 50–58% | 0,6–5,4% |
| `0,07·d` (±0,28 przy 4 kaflach, ±0,7 przy 10) | 61–74% | 0% |

Większy rozrzut tnie celność wszędzie, także przy ostrzale podchodzącego wroga. Friendly fire pojawia się dopiero od
ok. ±0,6. To ogólne osłabienie strzelców, nie kara za strzelanie w zwarcie.

Strzał celowany w wroga na linii styku, hit-test jak w Remake'u:

| Rozrzut | Trafia wroga | Trafia swojego |
|---|---|---|
| ±0,26 / ±0,5 | 80% / 62% | 0% |
| ±0,6 | 53% | 3,7% |
| ±0,7 | 49% | 7,0% |
| ±1,0 | 46% | 15,5% |

### 4.3. Losowy wybór celu rozprasza ogień

Odsetek strzałów w linię styku:

| Wróg | Zwarcie 2 rzędy | Zwarcie 3 rzędy |
|---|---|---|
| 2 rzędy | 31% | 47% |
| 4 rzędy | 13% | 21% |
| 6 rzędów | 8% | 14% |

Reszta leci w tylne rzędy wroga, przy których nie ma naszych ludzi. Żadna forma friendly fire ich nie dotknie.

### 4.4. Wariant C: losowanie ofiary w tłumie

Szansa, że pocisk kogoś trafi, zostaje jak w Remake'u (`1 − d` najbliższej jednostki w promieniu 1), więc ogólna
celność się nie zmienia. Ofiara jest losowana spośród jednostek w promieniu `R`, z wagą `1 − d/R`. Rozrzut ±0,26.

| `R` | Cel na styku: wróg / swój | Cel rząd dalej: wróg / swój |
|---|---|---|
| 1,0 | 75,7% / 4,4% | 79,9% / 0% |
| 1,25 | 70,1% / 10,1% | 80,1% / 0% |
| 1,5 | 65,0% / 15,2% | 80,1% / 0% |
| 2,0 | 59,0% / 21,2% | 79,5% / 0,6% |

Całe starcie, `R = 1,5` (Remake w każdym z tych układów: ~80% / 0%):

| Układ | Wróg | Swój | Udział FF w trafieniach |
|---|---|---|---|
| czysta linia, wróg 6 rz., zwarcie 3 rz. | 78,0% | 2,1% | 3% |
| czysta linia, wróg 4 rz., zwarcie 2 rz. | 77,7% | 2,0% | 2% |
| czysta linia, wróg 2 rz., zwarcie 2 rz. | 75,0% | 4,9% | 6% |
| cienka linia 2×8 oskrzydlona | 78,2% | 1,9% | 2% |
| wymieszana kotłowanina (szachownica 2 rzędów) | 75,6% | 4,7% | 6% |

### 4.5. Wariant D: rozrzut eliptyczny

Rozrzut wzdłuż linii strzału większy niż w poprzek. Strzelec stoi za celem.

| Rozrzut (wzdłuż / w poprzek) | Hit-test | Cel na styku: wróg / swój | Cel 2 rz. dalej: wróg / swój |
|---|---|---|---|
| ±0,5 / ±0,2 | Remake | 71,5% / 0% | 71,8% / 0% |
| ±0,5 / ±0,2 | C, `R = 1,5` | 57,1% / 14,7% | 71,8% / 0% |
| ±0,7 / ±0,2 | Remake | 59,9% / 8,3% | 68,1% / 0% |
| ±1,0 / ±0,2 | Remake | 53,8% / 18,1% | 71,8% / 0% |

Wariant D daje friendly fire „za krótko”, w nasz przedni rząd, ale kosztuje 8–12 pkt proc. celności wszędzie.

## 5. Hipotezy: skąd bierze się siła strzelców

Niepewne. Szacunki z danych `unit.dat` ([combat-fight.md](../research/kam-remake/combat-fight.md) §1, §3.2).
W cyklu wręcz przyjęto ~14 ticków (12 klatek plus pauzy), w strzale średni rozrzut `d` daje szansę przejścia ~0,8.

- **Szerokość frontu.** Wręcz walczy tylko pierwszy rząd, a strzelają wszyscy strzelcy w zasięgu.
- **Obrażenia na tick przeciw pikinierowi:**

  | Jednostka | HP/tick | Względem pikiniera wręcz |
  |---|---|---|
  | łucznik (cykl ~26,5 ticku) | ~0,0063 | ~75% |
  | kusznik (cykl ~39,5 ticku) | ~0,0082 | ~100% |
  | pikinier wręcz | ~0,0085 | 100% |

  Strzelec przy tym nie ryzykuje i nie zajmuje miejsca na froncie.
- **Tylne rzędy atakującego** stoją w zasięgu i są darmowymi celami. Friendly fire ich nie dotyczy.
- **Społeczność** (subagent, streszczenia forów, niezweryfikowane w źródle):
  - wydanie testowe r4297 (2012): pikinierzy są tani i wystarczają jako „mięso” dla strzelców;
  - kusznik z atakiem 120 to częsta skarga;
  - twórcy Remake'a odpowiadali bonusem tarczy (+1 w r5503, bonus przeciw bełtom 0,25 → 0,5 w r15472) i łatwiejszym
    pościgiem, nie friendly fire'em.
- **Inne gry** (subagent):
  - zakaz strzału w zwarcie (Warhammer 40k);
  - kara do trafienia celu w zwarciu (Pathfinder −4, Battle Brothers 75% szans na trafienie zasłaniającego);
  - fizyczny rozrzut rosnący z dystansem i realny friendly fire ognia łukowego (Total War);
  - brak friendly fire u łuczników, równoważony niską celnością i kontrami (Age of Empires II).

Wniosek (hipoteza): friendly fire może być czytelną karą za strzelanie w kotłowaninę, ale sam nie złamie taktyki
„mięso + strzelcy”. Większość strzałów leci w cele, przy których nie ma naszych.

## 6. Propozycja

### A. Friendly fire jako mechanika „nie strzelaj w kotłowaninę”

1. **Wariant C z `R ≈ 1,5`:** zmienić, kogo trafia pocisk, a nie rozrzut. Celność ogólna bez zmian.
   - Strzał w styk: ~19% trafień w swoich.
   - Strzał w tylne rzędy: 0%.
   - Czysta linia: 2–3% trafień w swoich; płytkie starcie lub kotłowanina: ~6%.
2. **Usunąć ponowne celowanie przy sojuszniku.** Przy ±0,26 nie zmienia wyniku, a kłóci się z intencją.
3. **Opcjonalnie wariant D** (±0,5 wzdłuż, ±0,2 w poprzek), dopiero po pomiarze w grze, bo kosztuje celność wszędzie.

Szacunek kosztu wdrożenia:

- zmiana hit-testu przy lądowaniu w wycinku C5b, z jednym losowaniem więcej (determinizm bez problemu);
- pola `victimRadius100` (i ewentualnie rozrzut wzdłuż/w poprzek) w `combat.json`;
- odstępstwo w [deviations.md](deviations.md) w miejsce wpisu „zachowane jak w r16397”.

### B. Druga dźwignia, jeśli A nie wystarczy (osobne decyzje)

- **Liczby:** atak kusznika, bonus tarczy przeciw pociskom.
- **Zachowanie tylnych rzędów atakującej grupy:** żeby nie stały bezczynnie w zasięgu. To temat oddziału, nie pocisków.
- **Odradzane:** preferencja celu przy styku. Skupia ogień na wrogach walczących z naszymi i częściowo wzmacnia
  strzelców.

Rekomendacja: A1 i A2 w sektorze walki. B to decyzja balansowa podejmowana po zagraniu z A.

## 7. Otwarte

- Pomiar w prawdziwej symulacji. Model pomija ruch celów, a to w Remake'u główne źródło friendly fire (błędy
  predykcji, r2678). Odstępstwo #21 (dokładna predykcja po przekątnej) je zmniejsza, a #23 (pocisk pomija umierających)
  nieco zwiększa.
- Wybór `R` (1,25–1,5) i to, czy wariant C dotyczy też domów (dziś dom obrywa tylko przy braku ważnej jednostki).
- Czy friendly fire ma ranić własne domy przy obronie miasta: dziś tak, bez zmian w propozycji.
