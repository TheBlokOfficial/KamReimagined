# AI przeciwnika: notatki projektowe

> Status: **szkic z rozmowy z użytkownikiem (2026-10-21)**, bez decyzji technicznych. Kierunek: [deviations.md #10](deviations.md)
> (AI jako kontroler gracza wydający te same komendy co człowiek) i [#12](deviations.md) (dynamiczna mgła wojny).
> Przed implementacją: research walki i widzenia, potem ADR AI. AI zależy od walki i od ADR-u mgły wojny.

## Problemy AI Remake'a (obserwacje użytkownika)

| Problem | Skutek dla gracza |
|---|---|
| AI nie widzi mgły wojny: zna cały świat | Armia z drugiej strony mapy idzie prosto na bazę gracza, który sam widzi tylko odkryty teren |
| AI nie robi zwiadu | Gracz wysyła zwykle jednego konia na zwiad; AI tego nie potrzebuje, bo widzi wszystko |
| AI nie produkuje konnicy, a jeśli ją ma, nie umie nią grać | Brak typowych manewrów ludzi: objazd armii i atak konnicą na łuczników od tyłu |
| Brak ustawiania oddziałów | Ludzie ustawiają piki tak, by osłaniały przed konnicą; AI traktuje armię jak jedną masę |

## Warstwy

| Warstwa | Zadanie | Rytm | Technika |
|---|---|---|---|
| Percepcja i pamięć | Widzi tylko to, co gracz w mgle; pamięta „co, gdzie, kiedy ostatnio widziane” | co tick lub kilka | zwykły kod |
| Strategia | Gospodarka a wojsko, skład armii, moment ataku, zwiad | co kilka–kilkanaście s | utility AI / reguły |
| City planner | Miejsca domów, drogi, kolejność budowy | na zdarzenie | planowanie, szablony dzielnic, ocena miejsc |
| Dowódca armii | Który oddział, na co, którędy | co 1–2 s | skrypty manewrów; później ewentualnie sieć |

AI dowodzi **oddziałami**, nie pojedynczymi żołnierzami, tymi samymi komendami co gracz.

## Uczciwa percepcja

- AI nie ma dostępu do `World`, tylko do widoku gracza filtrowanego mgłą (tego samego, który dostaje render).
  Najlepiej wymuszone granicą modułu w CMake.
- Własna pamięć: budynki zostają w pamięci, jednostki „starzeją się” (pewność pozycji maleje z czasem).
- Wiedza startowa jak u człowieka (np. pozycje startowe, jeśli gracz widzi je na podglądzie mapy).
- Zwiad jako zadanie strategii: jeden zwiadowca na koniu, trasa maksymalizująca nowe informacje (granica odkrytego
  obszaru, prawdopodobne bazy), okresowe ponowne sprawdzenie, ucieczka przed zagrożeniem.
- Atak tylko na cel znany lub podejrzewany: armia idzie do ostatniej znanej pozycji.
- **Test uczciwości:** zmiana stanu świata poza polem widzenia AI nie zmienia wydanych przez nie komend.
- Oszukiwanie („AI widzi wszystko”) tylko jako jawna opcja poziomu trudności.

## Taktyka: konnica, piki, łucznicy

- **Mapa zagrożenia** (influence map): pokrycie kafli przez wrogą siłę, osobno zasięg łuczników i pik.
- **Ścieżka z kosztem zagrożenia:** A* konnicy omija kafle pod pikami, więc objazd na tyły wychodzi sam.
- **Wybór celu po wartości i kontrze:** łucznicy bez osłony to cel konnicy, piki to cel zakazany.
- Manewry skryptowe: młot i kowadło (piechota wiąże front, konnica wchodzi od tyłu), zasłona z pik (między
  zagrożeniem konnicy a łucznikami, przodem do zagrożenia), nękanie (uderz i odskocz przed pikami).
- Ludzkie ograniczenia dla każdego AI: limit rozkazów na sekundę, opóźnienie reakcji, uwaga na 1–2 miejscach naraz.
  Dają więcej „ludzkości” niż wybór techniki.

## Sieć neuronowa: gdzie ma sens

| Obszar | Sieć / RL | Powód |
|---|---|---|
| City planner | nie | Bardzo długi horyzont, rzadka nagroda, ogromna przestrzeń akcji; gospodarka jest deterministyczna i znana |
| Strategia | raczej nie | Mały zysk, utrata czytelności i łatwego strojenia trudności |
| Walka taktyczna | tak, jako drugi etap | Lokalny problem, krótki horyzont, jasna nagroda, symulacja headless pozwala rozegrać miliony bitew |

Szkic treningu na prywatnym PC:

- Arena 48×48–96×96, 2–6 oddziałów na stronę w losowym składzie, losowy teren, bitwa 600–1200 ticków.
- Obserwacja: lista oddziałów (typ, liczebność, HP, pozycja względna, kierunek, szyk, czy walczy) + zgrubna siatka
  terenu; model z attention nad oddziałami, 0,1–2 mln parametrów.
- Akcja co 1–2 s na oddział: idź do punktu (kierunek × odległość), atakuj oddział, stój, obróć, zmień szyk.
- PPO, self-play z ligą starych wersji, curriculum, start od naśladowania skryptowego AI.
- Wąskie gardło: szybkość symulacji na CPU, nie GPU.
- Poziomy trudności: starsze checkpointy, temperatura, opóźnienie reakcji.
- Ryzyka: reward hacking na błędach symulacji, ponowny trening po zmianie balansu, nieczytelność decyzji.

Najtańszy pierwszy krok z uczeniem maszynowym: **predyktor wyniku starcia** (nadzorowany, na symulowanych bitwach),
użyteczny także dla skryptowego AI przy decyzji „atakować czy się wycofać”.

## Determinizm

Inferencja na floatach może się różnić między CPU, co w lockstepie daje desync. Opcje:

1. Inferencja całkowitoliczbowa (kwantyzacja, fixed-point).
2. AI liczone tylko u hosta, który rozsyła jego komendy jak komendy gracza (preferowane: AI nie musi być
   deterministyczne ani siedzieć w `sim`; powtórki i tak zapisują komendy).

## Kolejność zależności

walka → ADR mgły wojny → percepcja AI → skryptowe AI → arena headless (też testy balansu i regresji walki) →
predyktor starć → ewentualnie RL.

## Do researchu

- System walki: premie typów jednostek (np. piki przeciw konnicy), czy atak od tyłu lub z boku daje premię do
  obrażeń. Od tego zależy, jak bardzo opłaca się manewr na tyły.
- Zasięg widzenia jednostek i domów (potrzebny do mgły i zwiadu).
- Graf stref i przesmyków z analizy terenu ([map-generator-notes.md](map-generator-notes.md)) jako wejście dowódcy armii.
