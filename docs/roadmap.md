# Roadmapa

Co trwa i co dalej. Fazy 0–3 (pierwszy obraz, świat z misji, wojsko, gospodarka) są zamknięte; stan faz zmienia
tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w
[rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md).

## Najbliższe sesje

0. **Poprawki właściciela po sesji 137 (najpierw).** Cztery przyciski tabów w grze mają inne tło niż w Remake'u
   (wciskane taby, [#61](design/deviations.md#d61)), mają dostać teksturę z Remake'a. Strona Celów (G8) pokazuje surowy
   tekst: dla drzew celów All/Any `describeGoals` wypisuje „...”, więc przy czterech graczach są cztery wiersze kropek
   (jeden wpada pod tekst); najpierw agent projektuje wygląd i treść strony (co pokazać, jak opisać każdy warunek, układ),
   potem implementacja. Projekt korzysta z gotowych elementów interfejsu: przycisków, ramek i przyciemnionych,
   wgłębionych paneli, takich jak pod domami i jednostkami na stronie statystyk. Przycisk Cele zajął lukę
   przed „Wyjdź”, która w Remake'u jest celowym marginesem; „Wyjdź” ma znów stać z odstępem pod resztą przycisków
   (Wczytaj, Zapisz, Ustawienia, Cele). Ekran wyników z wykresami (G6b) jest prowizoryczny: ikony zakładek nachodzą na
   ich podpisy, zakładki, pole wykresu i pergamin z wierszami nie mają wspólnych marginesów ani tła, a tytuł wykresu
   „Wyprodukowane surowce” stoi także na zakładce Armia, a etykiety osi czasu nachodzą na siebie. Ekran nie musi być 1:1 z Remake'iem, ma być uporządkowany
   i spójny z resztą interfejsu. Tło ekranu wyników po wygranej lub porażce rozciąga obraz na cały ekran w złych
   proporcjach; obraz ma być mniejszym prostokątem na środku, a resztę ekranu wypełnia kamienny mur z menu głównego
   (najpierw szybko sprawdzić w Remake'u). Kafle pomocnika i budowniczego na stronie statystyk: liczba `idle/total` ma
   zaczynać się w tym samym miejscu co liczba w zwykłym kaflu (lewy dolny róg pod ikoną) i biec w prawo na drugi kafel,
   a nie stać na środku podwójnego kafla; każdy podwójny kafel ma pokrywać dokładnie dwie kolumny siatki rzędów nad
   nim (kolumny 1–2 i 3–4), z tym samym odstępem co między zwykłymi blokami. Szerzej: strona statystyk dostaje nowy
   układ, najpierw projekt (agent pokazuje 2–3 makiety do wyboru), potem implementacja: sekcje tematyczne w kolejności
   łańcucha gospodarki (podsumowanie u góry: pomocnicy, budowniczowie, przycisk statystyk; budulec; żywność; żelazo i
   broń; wojsko i usługi), bloki „domy + pracownik” różnej szerokości pakowane w rzędy na wspólnej siatce kolumn, z
   jednym odstępem między blokami w rzędzie; rząd nie musi wypełniać całej szerokości. Pracownik z domami w kilku
   sektorach (cieśla: tartak i warsztaty) zostaje jednym blokiem w sekcji swojego pierwszego produktu (budulec).
1. **Faza 4: implementacja.** Sesja 137 zrobiła G6b, G8, A8b, A10, poprawki panelu bocznego (statystyki, wciskane
   taby, wspólny layout) i przyspieszenie testów
   ([notatka](sessions/2026-12-01-phase4-alerts-goals-side-panel.md)). Dalej: IG3–IG6, A8c
   ([a8-map](design/sound-recon/a8-map.md)), potem audyt ryzyk na koniec fazy
   ([ADR-0025](decisions/0025-mission-goals.md), [ADR-0026](decisions/0026-house-unlock.md),
   [ADR-0027](decisions/0027-ingame-menu.md), [ADR-0028](decisions/0028-sound.md)). Zrobione plasterki mają ✓.

   | Plasterek | Cel | Linie |
   |---|---|---|
   | IG1 ✓ | Pauza: klawisz P, powody i bramka, nakładka, zamrożony zegar | ~250 |
   | IG1b ✓ | Aktywna pauza ([#59](design/deviations.md#d59)): wejście odblokowane, rozkazy w kolejce do wznowienia | ~100 |
   | CF1 ✓ | Widok oczekujących rozkazów: panele domów od razu, zawsze, bez osobnej logiki SP i MP | ~250 |
   | CF2 ✓ | Wspólna funkcja `sim` stosująca rozkaz do domu zamiast kopii reguł; proporcje, wybór jednostki, punkt zbiórki | ~150 |
   | IG1c ✓ | Duchy planów domów i pól na widoku CF, sprawdzanie nowych rozkazów względem kolejki | ~200 |
   | IG1d ✗ | Duchy celów marszu i ataku w kolejce; usunięte w sesji 136 na prośbę właściciela | ~100 |
   | G1m ✓ | Mapowanie celów ([g1-map](design/mission-goals-recon/g1-map.md)) | mapowanie |
   | G1a ✓ | `goal_sets.json`, parser w `data`, `ADD_GOAL` i `ADD_LOST_GOAL` w `content` | ~130 |
   | G1b ✓ | `GoalSystem` w `sim`, wynik ręki, zdarzenia, zapis | ~110 |
   | G1c ✓ | Zatrzymanie partii w `GameSession`, koniec do strony Single Player | ~60 |
   | G1t ✓ | Słownik scenariuszy i scenariusze celów | testy |
   | G2 ✓ | Popup końca misji z pauzą, Kontynuuj, przycisk wyników | ~200 |
   | IG2 ✓ | Strona menu w grze, strona Wyjdź, reguły Esc | ~250 |
   | G3 ✓ | Cele domyślne: flagi mapy, tryb, koop | ~120 |
   | G4 ✓ | Ekran wyników, Restart, „Misja przerwana” z Wyjdź | ~250 |
   | G5 ✓ | Liczniki i wiersze wyników | ~200 |
   | G6a ✓ | Wykresy w `sim`: próbkowanie, historia w zapisie (wersja 80), jeden tryb walki w składaniu meczu | ~180 |
   | G6b ✓ | Wykresy w `game`: kolory towarów, kontrolka wykresu, cztery zakładki, reguła spoilera | ~220 |
   | G7 ✓ | Statystyki w trakcie gry, Powrót do gry, autozapis na końcu | ~100 |
   | G8 ✓ | Cele i postęp w grze ([#57](design/deviations.md#d57)) | ~150 |
   | IG3 | `SaveCatalog`, strona Wczytaj w grze, wczytanie z meczu | ~300 |
   | IG4 | Pole tekstowe, podstawowa strona Zapisz | ~300 |
   | IG5 | Reguły zapisu: nadpisanie, nazwy, brak szablonu | ~200 |
   | IG6 | Jeden właściciel ustawień, ustawienia w grze | ~250 |
   | A1 ✓ | Muzyka w menu, miniaudio, MP2 | ~250 |
   | A2 ✓ | Głośność, wyłączenie muzyki, zapis ustawień | ~250 |
   | A3 ✓ | Bank efektów, kliknięcia UI | ~300 |
   | A4 ✓ | Dźwięki w świecie, 32 sloty, odcięcie 32 pól | ~300 |
   | A5 ✓ | Reguły 3/4 i 1/2, mgła, debounce | ~200 |
   | A6 ✓ | Głosy jednostek | ~300 |
   | A7m ✓, A7 ✓ | Mapowanie; zdarzenia i dźwięki walki | mapowanie, ~250 |
   | A8m ✓, A8a ✓ | Mapowanie; dźwięki pracy w domach, dzwonek szkoły | mapowanie, ~280 |
   | A8b ✓ | Dźwięki kroków pracy jednostek | ~250 |
   | A8c | Odgłosy zwierząt, handel na targu (opcjonalne) | ~150 |
   | A9 ✓ | Playlista, następny i poprzedni, przerwa; wyciszanie tylko jako API (wywoła je A10) | ~250 |
   | A10m ✓, A10 ✓ | Mapowanie; alarmy ataku, powiadomienie o wiadomości | ~150 |
   | H1 ✓ | Drzewo odblokowań ([ADR-0026](decisions/0026-house-unlock.md)): import pliku blokad z `.dat` i skryptu TSK20, blokady startowe widoczne w menu budowy | ~250 |
   | H2 ✓ | Mapowanie pól blokad, zapisu i tabel scenariuszy | mapowanie |
   | H3 ✓ | Słownik scenariuszy `houseLock`, `unlockRule`, `houseUnlocked` | ~130 |
   | H4 ✓ | Reguły „ukończenie X → Y Granted albo Default” w `sim`, zapis, scenariusze | ~140 |
   | H5 ✓ | Pozostałe 12 zestawów blokad, wszystkie misje TSK i TPR | ~90 |
   | H6 ✓ | Wygląd blokady na stronie proporcji, wiersz statystyk | ~70 |

   Plasterki dźwięku i drzewa odblokowań idą równolegle z resztą, gdy nie dotykają tych samych plików; A9 czeka na IG1,
   G1 i G2.

## Fazy

| Faza | Zakres | |
|---|---|---|
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy, dźwięk | · |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10), osobny ADR): jedno AI z mądrzejszą taktyką, postawa i harmonogram ataków z ustawień misji (w TSK i TPR z `SET_AI_*`); zdarzenia misji w deklaratywnym formacie, poziomy trudności jako dane misji, mgła wojny ([#12](design/deviations.md#d12)) | · |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | · |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka) i strategia AI do potyczek na nich, multiplayer, kiedyś czat głosowy | · |

**Faza 4, do pamiętania.** Składanie meczu z misji powstaje w `content` (`assembleMatch`); `WorldBuilder` w `sim` to
osobny refaktor, nie warunek wstępny. Kolejkę komend `m_pending` zapisujemy razem ze światem
([ADR-0024](decisions/0024-main-menu.md), [notatka sesji 115](archive/sessions/2026-11/2026-11-20-risk-audit-3.md)). Karczma zablokowana na TSK20
odblokuje się z drzewem odblokowań.

**Dźwięk.** Biblioteka audio: miniaudio 0.11.26 (wybór właściciela, sesja 130, po
[porównaniu](research/tech-stack/audio.md)); dodanie jej do budowania to zgoda na tę zależność. Jest budowana i
dostarczana z grą, gracz nic nie instaluje. Pod przyszły czat głosowy: mikrofon w tym samym backendzie co
odtwarzanie, mikser strumieni PCM, wątek audio poza symulacją, później Opus oraz redukcja echa i szumu (nowe
zależności). Głos szedłby osobnym, zawodnym kanałem, nie przez komendy lockstepu. Do sprawdzenia: muzyka Remake'a to
głównie MP2, więc dekoder musi je obsłużyć albo import je przekonwertuje.

**Skrypty.** PascalScriptu Remake'a nie przenosimy. Blokady budynków, cele, poziom trudności i ustawienia AI są
właściwościami mapy, misji i zapisu; zdarzenia z kampanii TSK i TPR trafiają przy imporcie do małego deklaratywnego
formatu. Innych kampanii Remake'a ani map fanów nie obsługujemy.

## Audyt ryzyk

Ostatni przegląd kodu: `c667e43` (20.11). Nieprzejrzany zakres to głównie przeprowadzki kodu z sesji 117–121,
sprawdzone zrzutem hasha. Bez osłony hasha zostały tabele scenariuszy (pilnują ich testy parsera i zestaw
scenariuszy), poprawki kontraktu ticka, sterownik scenariusza w `game`, panele domu oraz zmiany pól zapisu
(wersje 73–75) i komendy podziału i łączenia oddziałów z sesji 123, a także menu i powłoka ekranów z sesji 126 (`content::assembleMatch`
ma testy determinizmu), oraz z sesji 129 kolejka komend w zapisie (wersja 76), kontener zapisu z logiem komend
(testy formatu i powtórki), wczytywanie zapisu w powłoce i autozapis; z sesji 130 klatki w pętli zmiany rozmiaru okna
(symulacja biegnie z tego samego akumulatora); z sesji 131 nakładka własnych tekstów (testy parsera) i tryb misji w
nagłówku zapisu; z sesji 132 pauza (bramka symulacji, kolejka rozkazów w pauzie z testem hasha), moduł `audio` i
import blokad `tools/asset_import` (testy parsera i formatu); z sesji 134 cele misji w `sim` (wersja zapisu 78,
scenariusze celów), wspólne stosowanie rozkazów domu, reguły odblokowań w imporcie 22 misji i stan okna; z sesji 135 liczniki wyników w `sim` (wersja zapisu 79, scenariusze liczników), przejście `restart`, parser `voices.json` i cele domyślne w składaniu meczu; z sesji 136 historia wykresów w zapisie
(wersja 80, skrót hasha tylko z najnowszej próbki), jeden tryb walki w `assembleMatch` (czyta `.dat` każdej mapy),
parser `house_work.json` w odcisku reguł i zdarzenia `ProjectileFired`, `ProjectileNear`, `HouseWorkSound`; z sesji 137
parser `worker_steps.json` i kolory towarów w `wares.json`, zdarzenia `WorkerStepSound` i `HandAttacked`, zapytanie
`World::idleWorkers` oraz podział testu scenariuszy na części. Kolejny
audyt na koniec fazy.
