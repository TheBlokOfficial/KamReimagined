# Rejestr odstępstw od oryginału

Przyjęte, celowe różnice względem KaM Remake r16397. Nie są błędami do naprawienia: testy i badania porównujące z liczbami oryginału uwzględniają je. Numery są stałe (kod i dokumenty się na nie powołują); numerów 29 i 30 nie ma. Szczegóły są w ADR-ach i notatkach projektowych podanych przy wpisach.

## Rozgrywka

<a id="d10"></a>
- **#10 AI przeciwnika:** jedno AI jako kontroler gracza wydający zwykłe komendy, poza symulacją, z postawą z ustawień misji i mądrzejszą taktyką, bez poziomów trudności ([ADR-0030](../decisions/0030-enemy-ai.md), [enemy-ai.md](enemy-ai.md)).
<a id="d12"></a>
- **#12 Mgła wojny:** tryb meczu klasyczny (jak w Remake'u) albo dynamiczny (dwie warstwy, widzenie budynków tylko z robotnikiem w środku, promień 6, pamięć terenu); kampania domyślnie klasyczna; rozkazy marszu i punkty zbiórki na „czarną mgłę” (kafel o wszystkich wierzchołkach nieodkrytych) są odrzucane, w odróżnieniu od Remake'a, który odrzuca tylko zakazany teren, bo marsz w mgłę pozwalał sondować przejezdne kafle i pozycje wroga. Część sprite'a jednostki (z dymkiem, flagą i pociskiem) nad niewidocznym terenem płynnie znika liniowo z pokryciem widoczności zamiast wyszarzenia jak w Remake'u; budynki i obiekty dalej szare. Umierająca jednostka odkrywa mgłę do końca animacji śmierci (do zniknięcia zwłok), więc śmierć ostatniego żołnierza na danym obszarze jest widać i słychać; jednostka ginąca w budynku nie odkrywa ([fog-of-war.md](fog-of-war.md), [ADR-0029](../decisions/0029-fog-of-war.md)).
<a id="d16"></a>
- **#16 Skala UI w opcjach:** ×1, ×1,25, ×1,5, ×1,75 albo ×2, domyślnie Auto = wysokość okna / 1440 zaokrąglona do 0,25 (co najmniej ×1, najwyżej ×2; 4K daje ×1,5), niezależnie od skali Windows. Skala, przy której interfejs miałby mniej niż 1024×768 pikseli logicznych, jest obniżana co 0,25. Całe ×1 i ×2 rysują się wprost, a pozostałe do tekstury w pikselach logicznych skalowanej ostrym filtrem dwuliniowym (brzegi pikseli mają około 1 piksel miękkiego przejścia). Kursor myszy rośnie tylko o całe wielokrotności (×1 do ×1,75, ×2 przy ×2), a obraz minimapy ma przy skalach niecałkowitych 176 px.
<a id="d27"></a>
- **#27 Szturm:** przycisk i klawisz szturmu wyszarzone na czas najdłuższego możliwego biegu.
<a id="d34"></a>
- **#34 Kolejność prac robotników:** naprawy, plany domów, place budowy domów, dopiero potem drogi, pola i winnice.
<a id="d41"></a>
- **#41 Statystyki:** brak przycisku szczegółowych statystyk wychodzącego z gry do widoku wyników.
<a id="d45"></a>
- **#45 Funkcje tylko z Remake'a z G1 i G3** (suwaki rozdziału, przełączniki przyjmowania, tryb „zabierz”, tryby drwala): przyjęte w wersji Remake'a, w G5 ([ADR-0021](../decisions/0021-economy-g5.md)).
<a id="d48"></a>
- **#48 Skrypty misji:** bez PascalScript; własność danych mapy i misji, a zdarzenia TSK i TPR w deklaratywnym formacie wyzwalaczy importowanym w czasie budowania; inne kampanie i mapy fanowskie nieobsługiwane.
<a id="d50"></a>
- **#50 Wojsko:** ruch i walka jak w r16397; zostają tylko #13, #14 i różnice B12–B14 z ADR-ów ruchu i walki (przydział slotów, trasa bez cache'u, kolejność ciosów); lista w sim-differences.md. Ruch grup (przydział slotów, trasy, start kroków) nadpisuje #80.
<a id="d57"></a>
- **#57 Cele misji:** lista celów z postępem dostępna w trakcie gry, bez nowej grafiki ([mission-goals-end.md](mission-goals-end.md)).
<a id="d58"></a>
- **#58 Wynik misji:** cele sprawdzane co tick, nie co 27 ticków.
<a id="d59"></a>
- **#59 Aktywna pauza:** kamera, panele i rozkazy działają, rozkazy czekają w kolejce do wznowienia i są widoczne jako „duchy”. Każdy stan zatrzymujący grę (pauza, oczekiwanie na graczy, zwycięstwo i porażka) ma to samo wspólne przyciemnienie 0,27, tylko widoku gry (panel boczny zostaje jasny), z tym samym banerem 40 px nad środkiem; Remake przyciemnia całe okno z 0,4 (a w wielu graczach okno zwycięstwa tylko własne pole). Decyzja właściciela 17.12.
<a id="d66"></a>
- **#66 Minimapa:** drogi w kolorze właściciela, a bez właściciela w neutralnym ([ADR-0032](../decisions/0032-minimap.md)). Dynamiczny widok (minimapa i kamera przycięte do odkrytego obszaru) wycofany 09.12.2026 ([ADR-0039](../decisions/0039-classic-minimap-only.md)): obszar kamery i kadr minimapy to cała mapa jak w Remake'u; krawędzie widoku są blokowane na granicy mapy, nigdy popychane, a oddalanie kończy się, gdy obie osie oprą się o granicę.
<a id="d67"></a>
- **#67 Serwer multiplayer:** serwer lokalny z gry jak w Remake'u oraz osobny build serwera dedykowanego (kierunek, realizacja z multiplayerem).
<a id="d82"></a>
- **#82 Opóźnienie komend AI w sieci:** komendy kontrolerów AI w grze sieciowej mają takie samo opóźnienie wejścia jak zamiary graczy (2–32 ticków); w Remake'u AI działa wewnątrz ticka bez opóźnienia. Solo: jeden tick. Decyzja właściciela (10.12), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).
<a id="d83"></a>
- **#83 Potyczka solo w tym samym lobby co multiplayer:** jedna strona lobby ze slotami (człowiek, otwarty, zamknięty); w Remake'u potyczka solo to lista map bez slotów. Decyzja właściciela (10.12), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).
<a id="d84"></a>
- **#84 Sloty AI dopiero w fazie 12:** do fazy 12 lobby nie ma slotów AI (potyczka solo nie ma przeciwnika); od fazy 12 jeden rodzaj slotu `AI` uruchamia nasze AI, bez wyboru Classic/Advanced z Remake'a (rozszerza #10). Decyzja właściciela (10.12), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).
<a id="d85"></a>
- **#85 Rozjazd stanu (desync):** mecz zatrzymuje się z komunikatem i diagnostycznymi zapisami zamiast raportu awarii jak w Remake'u. Decyzja właściciela (10.12), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).
<a id="d86"></a>
- **#86 Powrót do lobby po wynikach:** zachowuje sloty do rewanżu z nowym ziarnem (Remake: głosowanie nad zapisem albo wyjście). Decyzja właściciela (10.12), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).
<a id="d87"></a>
- **#87 Brak migracji hosta, brak wgrywania map na serwer dedykowany:** gdy host wyjdzie z gry, każdy klient dostaje automatyczny zapis meczu w uzgodnionym punkcie, z którego mecz można wznowić wczytaniem pod nowym hostem (Remake przekazuje hosta pierwszemu klientowi; nowy host za NAT bywa nieosiągalny z internetu). Gracz bez mapy pobiera ją od hosta albo od serwera dedykowanego, ale serwer oferuje tylko mapy, które sam ma; mapy, którą ma tylko właściciel pokoju, nie da się tam wybrać. Decyzja właściciela (10.12), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).
<a id="d88"></a>
- **#88 Powrót rozłączonego gracza:** odzyskuje sterowanie swoim graczem, dopóki host nie potwierdził odpadnięcia (Remake: porażka po rozłączeniu, powrót najwyżej jako obserwator). Ponieważ rozłączony gracz nie przegrywa (#98), jego gracz czeka bez rozkazów i powrót nie ma czego odwracać. Decyzja właściciela (10.12), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).
<a id="d89"></a>
- **#89 Bez czasu pokoju:** czasu pokoju z multiplayera Remake'a nie ma; start wyznacza mapa (bez presetów startu). Poza zakresem, backlog B-088; zamiennik na mapach ze strefami proponuje [#90](#d90). W lobby kontrolka czasu pokoju jest widoczna, ale wyłączona i ustawiona na 0, a suwak prędkości w czasie pokoju wyłączony razem z nią (12.12). Decyzja właściciela (10.12), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).

## Interfejs i menu

<a id="d51"></a>
- **#51 Marka:** napis „Reimagined” pod logo, wersja „KaM Reimagined - <wersja>” na wszystkich stronach menu.
<a id="d52"></a>
- **#52 Opcje ekranu:** tryb okna (okno, pełny ekran bez ramki), VSync, zapamiętany rozmiar okna; bez list rozdzielczości i odświeżania.
<a id="d53"></a>
- **#53 Tło przycisków:** tekstura przypięta do przycisku, nie do szerokości okna.
<a id="d54"></a>
- **#54 Zmiana rozmiaru okna:** symulacja biegnie dalej podczas przeciągania krawędzi.
<a id="d55"></a>
- **#55 Sortowanie zapisów po dacie:** strzałka „w dół” daje najnowsze na górze (w Remake'u odwrotnie).
<a id="d56"></a>
- **#56 Siatka strony opcji:** wspólna siatka 20 px, wysokość sekcji liczona z treści.
<a id="d60"></a>
- **#60 Statystyki:** tragarze i budowniczowie we własnym wierszu z podwójnymi kafelkami `wolni/wszyscy`.
<a id="d61"></a>
- **#61 Zakładki panelu:** cztery zakładki stale widoczne, otwarta jako wciśnięta, bez strzałki powrotu; Esc cofa o jeden poziom.
<a id="d62"></a>
- **#62 Strona statystyk:** sekcje w kolejności łańcucha gospodarki, bloki „dom + pracownik” na siatce sześciu kolumn ([side-pages-layout.md](side-pages-layout.md)).
<a id="d63"></a>
- **#63 Ekran wyników:** obraz w swoich proporcjach na kamiennym murze zamiast rozciągniętego na okno.
<a id="d64"></a>
- **#64 Dźwięk handlu na targu:** gra tylko na polach widocznych; odgłosy świń i koni w jednym rytmie (przyjęte przez milczenie, sesja 138).
<a id="d69"></a>
- **#69 Opis kampanii:** przewijany, bez kursora, zaznaczania i kopiowania.
<a id="d70"></a>
- **#70 Ekran ładowania przy starcie:** w oknie gry (strona ładowania menu: tło, ramka, napis „Wczytywanie”, linia stanu i pasek postępu) zamiast osobnego okna dialogowego Remake'a z ikoną i napisami autorów; okno otwiera się przed wczytaniem plików, które idzie w tle (przyjęte w sesji 138).
<a id="d71"></a>
- **#71 Dziennik komunikatów:** przeczytany wpis (szary) nie reaguje na najechanie kursorem; w Remake'u najechanie przyciemnia go jeszcze bardziej. Kliknięcie działa tak samo.
<a id="d76"></a>
- **#76 Język głosu:** zmiana języka w opcjach działa od razu, bez restartu (Remake wymaga restartu); głos podąża za językiem tekstu (przyjęte przez właściciela).
<a id="d91"></a>
- **#91 Lista serwerów bez serwera głównego:** w miejscu ogłoszeń stały tekst „Serwer główny jest niedostępny. Gra wielosobowa przez internet nie jest jeszcze gotowa.” zamiast „Loading announcements...” i tekstu z serwera; panel szczegółów serwera to zwykły panel bez przewijania (Remake dodaje pasek tylko w oknie niższym niż 768 px). Przyjęte przez właściciela 11.12.
<a id="d92"></a>
- **#92 Pusty lub błędny port:** pusty, nieliczbowy, 0 albo większy niż 65535 port przyjmuje domyślne 56789; Remake w tym miejscu kończy się wyjątkiem.
<a id="d93"></a>
- **#93 Menu MP bez sieci:** domyślna nazwa serwera „KaM Reimagined Server”; „Utwórz serwer” otwiera lobby z graczem jako hostem, „Połącz” i „Dołącz” pokazują „Connection failed” z powodem braku sieci (do czasu sieci w fazie 7–8). Przyjęte przez właściciela 11.12.
<a id="d94"></a>
- **#94 Bez panelu losowej mapy Remake'a:** lobby nie buduje panelu ustawień generatora map z Remake'a; własny generator (faza 11) dostanie własny, inny interfejs. Do tego czasu pozycja „losowa mapa” w lobby nie ma listy ani ustawień. Decyzja właściciela 12.12.
<a id="d95"></a>
- **#95 Powrót do lobby zachowuje wybrane miejsca startu:** po wynikach każdy slot zachowuje miejsce startu wybrane przed Startem („Losowe” zostaje losowe i nowe ziarno tasuje je od nowa); sloty, kolory, drużyny, mapa i prędkość też zostają, goście nie są gotowi. Remake przy powrocie zeruje miejsca startu i gotowość. Przycisk wyników ma tekst „Back to Multiplayer” (274 z Remake'a; osobnego tekstu „wróć do lobby” nie ma), a Restart na wynikach jest ukryty, gdy w lobby było więcej niż jeden człowiek (Remake nie ma Restartu w MP), zostaje przy lobby jednoosobowym. Rozszerza [#86](#d86). Decyzja właściciela 14.12.
<a id="d96"></a>
- **#96 Opóźnienie komend gracza zdalnego:** w etapie 8.1 komenda gracza zdalnego wchodzi do gry o ok. jeden RTT później niż komenda gracza na hoście, bo najpierw musi dojść do hosta; w Remake'u opóźnienie jest równe dla wszystkich. Na LAN-ie niewidoczne, przy RTT 200 ms ok. +200 ms dla gościa. Decyzja właściciela 14.12 ([ADR-0043](../decisions/0043-network-session-stage-8-1.md)); 17.12 wyrównanie odłożone poza etap 8.4 do backlogu (B-095), do czasu gry przez internet.
<a id="d97"></a>
- **#97 Ikony komunikatów pod ekranem zatrzymania:** gdy stan zatrzymujący grę ma przyciski (zwycięstwo, porażka, oczekiwanie na graczy), ikony komunikatów są zablokowane; w Remake'u pozostają klikalne. Pauza klawiszem P nie blokuje niczego. Decyzja właściciela 17.12.
<a id="d98"></a>
- **#98 Odejście gracza nie jest porażką, poddanie to jego własna komenda:** gracz, którego połączenie przekroczyło limit czasu, jest „Away”: zostaje w blokadzie kroków i mecz czeka na jego powrót albo na „Drop” (pojawia się po 15 s, jak w Remake'u). Dopiero „Drop” hosta albo własne wyjście gracza zdejmuje go z blokady; mecz toczy się dalej, jego gracz zostaje w świecie bez rozkazów i nie przegrywa, a wszyscy widzą „<nazwa> has quit” (bez „and is defeated”), a przy samym zerwaniu łącza „lost connection” i „has reconnected” ([#88](#d88), [ADR-0047](../decisions/0047-match-reconnect.md)). Wynik meczu pochodzi tylko z symulacji (cele misji) i z komendy `Surrender` wydanej przez rękę gracza; Wyjście z meczu w multiplayerze ją wysyła, więc w czacie jest „X was defeated!”, potem „X has quit”. Gracz, którego cel wymaga pokonania odeszłego, wygrywa dopiero po zniszczeniu go albo po jego poddaniu. W Remake'u rozłączenie kończy się porażką nadaną przez hosta. Decyzja właściciela 17.12 ([ADR-0044](../decisions/0044-match-outcome-only-from-sim.md)).
<a id="d99"></a>
- **#99 Pauza w multiplayerze: tylko host, zatrzymuje wszystkich:** w multiplayerze klawisz P działa tylko u hosta i zatrzymuje mecz u wszystkich graczy, także gdy jest kilku żywych ludzi; goście nie mogą pauzować i widzą ekran oczekiwania z imieniem hosta. W Remake'u pauza działa tylko przy najwyżej jednym niepokonanym graczu-człowieku. Pauza na ekranie wyników (po własnym zwycięstwie lub porażce) działa jak w Remake'u: tylko przy najwyżej jednym niepokonanym człowieku, więc czytanie statystyk nie zatrzymuje trwającego meczu. Decyzja właściciela 17.12.
<a id="d100"></a>
- **#100 Prędkość gry w multiplayerze zmienia host:** w multiplayerze host może zmieniać prędkość gry w trakcie meczu (F5-F8), także gdy jest kilku żywych ludzi, a goście przejmują ją od hosta i sami jej nie zmieniają. Domyślna jest prędkość ustawiona w lobby i przy niej zegar prędkości się nie pokazuje; zegar pojawia się tylko, gdy prędkość różni się od lobbyjnej (u wszystkich graczy), a F5 oraz ponowne F6-F8 wracają do prędkości z lobby. W Remake'u prędkość ustala lobby, a w meczu zmienia ją tylko host przy najwyżej jednym niepokonanym graczu-człowieku. Decyzja właściciela 17.12.
<a id="d101"></a>
- **#101 Serwer dedykowany bez pokoi:** jeden proces serwera prowadzi jedno lobby i jeden mecz; w Remake'u serwer ma do 16 pokoi. Pokoje znikają także z miejsc, które je dziś oferują. Serwer i gry utworzone lokalnie ogłaszają się na liście serwerów w grze (beacon LAN, etap 8.6). Kod serwera nie blokuje późniejszej budowy na Linuksie i w Dockerze (B-096): bez API tylko pod Windows poza modułem `platform`, cel serwera bez renderera, UI i dźwięku. Decyzja właściciela 17.12.
<a id="d102"></a>
- **#102 Lista serwerów LAN z okresowych ogłoszeń:** serwer dedykowany i gra utworzona lokalnie ogłaszają się co ok. 2 s przez UDP 56790, a gra nasłuchuje na otwartej liście. Wpis znika po 6 s bez ogłoszenia. Na jednej maszynie może się ogłaszać kilka serwerów. W Remake'u gra rozsyła zapytanie, odpytuje każdy znaleziony serwer przez TCP, a wpisy utrzymują się do odświeżenia. Ogłoszenia podają nazwę, stan i liczbę graczy. Tylko wybrany serwer jest odpytywany o mapę i graczy, a czas odpowiedzi daje rzeczywisty ping. Bez pomiaru pole pingu jest puste. Serwer z hasłem udostępnia tylko ping, a przy pustej liście graczy odblokowany serwer może nadal pokazać mapę. `beacon=false` w `server.properties` wyłącza ogłoszenia i odpowiedzi. Decyzje z 18–19.12 ([ADR-0045](../decisions/0045-lan-beacon.md), [ADR-0046](../decisions/0046-lan-details.md)).

<a id="d103"></a>
- **#103 Prędkość z zapisu zablokowana w lobby:** po wybraniu zapisu meczu multiplayer lobby pokazuje zapisaną prędkość gry i blokuje jej edycję. W Remake'u host może ją edytować przed wznowieniem meczu. Po wznowieniu obowiązują zasady z [#100](#d100). Decyzja właściciela 20.12 ([ADR-0048](../decisions/0048-mp-save-and-lobby-return.md)).
<a id="d104"></a>
- **#104 Limit historii czatu:** log czatu trzyma najwyżej 500 linii, a historia wysłanych tekstów 500 wpisów; Remake nie ma limitu. W praktyce niewidoczne. Decyzja właściciela 20.12 ([ADR-0049](../decisions/0049-match-chat.md)).
<a id="d105"></a>
- **#105 Tekst zaczynający się od `/` idzie do czatu jak zwykły tekst:** „/foo” trafia do wszystkich, bo konsoli skryptowej nie ma. W Remake'u tekst zaczynający się od jednego `/` nigdy nie jest rozsyłany (uruchamia polecenie konsoli albo kończy się błędem lokalnie), a `//x` wysyła `/x`. Decyzja właściciela 20.12 ([ADR-0049](../decisions/0049-match-chat.md)).
<a id="d106"></a>
- **#106 Wyciszenie w meczu dopiero z panelem sojuszników:** do czasu panelu sojuszników gracz nie może wyciszać w trakcie meczu; wyciszenia z lobby przechodzą do meczu. W Remake'u wycisza się też z panelu sojuszników w grze. Decyzja właściciela 20.12 ([ADR-0049](../decisions/0049-match-chat.md)).
<a id="d107"></a>
- **#107 Wyciszony szepczący nie dostaje informacji:** gracz wyciszony przez adresata nie widzi komunikatu „wyciszony” (1019) po szeptie; Remake mu go pokazuje. Decyzja właściciela 20.12 ([ADR-0049](../decisions/0049-match-chat.md)).
<a id="d108"></a>
- **#108 Linie drużyn na minimapie lobby jako drzewo:** zajęte pozycje jednej drużyny łączy minimalne drzewo rozpinające (n−1 najkrótszych odcinków, bez przecięć), a nie każda para sojuszników jak w Remake'u, gdzie przy 4+ sojusznikach robi się plątanina. Gracze z losową pozycją nie są łączeni. Decyzja właściciela 20.12.

- **#109 Krótka przerwa łącza goszcząca bez komunikatu:** gość uznaje łącze z hostem za zerwane po 10 s ciszy (tylko w meczu; host i lobby zostają przy 30 s), a przerwa krótsza goi się bez żadnej linii o ponownym łączeniu. W Remake'u po błędzie gniazda od razu pojawia się ponowne łączenie. Decyzja właściciela 19.12 ([ADR-0047](../decisions/0047-match-reconnect.md)).

- **#110 Powrót bez czekania na stare łącze:** gracz z ważnym kluczem powrotu wraca od razu, także gdy jego stare łącze jeszcze wygląda na żywe, i zamyka je; w Remake'u musi ponawiać próby, aż serwer zauważy martwe gniazdo. Pozostali widzą „lost connection” przed „has reconnected”, jak w Remake'u. Decyzja właściciela 19.12 ([ADR-0047](../decisions/0047-match-reconnect.md)).

- **#111 Serwer dedykowany kończy opuszczony mecz:** gdy wszyscy ludzie są „Away”, serwer trzyma mecz 60 s i kończy go jako opuszczony; Remake nie ma takiej reguły. Decyzja właściciela 19.12 ([ADR-0047](../decisions/0047-match-reconnect.md)).

<a id="d112"></a>
- **#112 Edytor pyta o niezapisane zmiany tylko, gdy są:** edytor map śledzi niezapisane zmiany i pyta o potwierdzenie przy „Quit”, ale tylko gdy takie zmiany są. Remake pyta zawsze przy wyjściu, nawet bez zmian (nie ma znacznika zmian). Faza 10. Decyzja właściciela 21.12 ([screen-contract.md](screen-contract.md)).

<a id="d113"></a>
- **#113 Na liście map w menu zawsze coś jest wybrane:** strona pojedynczej misji i strona edytora map otwierają się z wybraną mapą (zapamiętaną, a bez niej pierwszą na liście), a gdy filtr ukryje wybraną, wybór przechodzi na pierwszą widoczną. Ramka podglądu i tło opisu w edytorze są widoczne także przy pustej liście. Zapamiętywana jest tylko mapa kliknięta albo uruchomiona przez gracza. Remake bez zapamiętanej mapy nie wybiera nic. Decyzja właściciela 22.12.

<a id="d116"></a>
- **#116 Własny układ lewego panelu edytora:** panel edytora map ma własny układ (gracze, zakładki, podzakładki, stopka z akcjami). Przyciski są te same co w meczu, a obrazki to sprite'y gry; własne ikony zostały tylko tam, gdzie oryginał nie ma obrazka (obiekty i dodanie gracza). Kolory graczy to lista 26 kolorów z lobby. Faza 10. Decyzja właściciela 22.12 ([editor-panel.md](editor-panel.md)).

<a id="d117"></a>
- **#117 Podgląd mapy oznacza też miejsca bez pozycji startowej:** kółko z numerem i linia drużyny stoją wtedy przy spichlerzu gracza, a bez niego przy pierwszym budynku lub jednostce. Remake oznacza tylko graczy z ustawionym startem kamery, więc na podglądzie brakuje miejsc, które da się zająć. Dotyczy list map, lobby i minimapy edytora. Faza 10, 23.12.

<a id="d118"></a>
- **#118 Edytor map stawia i blokuje na osobnych zakładkach, a PPM odznacza narzędzie:** Osada tylko stawia, blokady budynków, jednostek i handlu są u Graczy. Przy budynkach, drogach, polach, cywilach i zwierzętach PPM na mapie zawsze odznacza, przy wojsku obraca oddział; usuwa gumka. Faza 10. Decyzja właściciela 22–23.12 ([editor-panel.md](editor-panel.md)).

<a id="d119"></a>
- **#119 Przesuwając jednostkę w edytorze, wybiera się kierunek:** przytrzymany PPM pokazuje kursor kierunku z gry i ustawia, w którą stronę patrzy przesunięty oddział lub cywil (kliknięcie zachowuje kierunek). Remake w edytorze tylko przenosi. Faza 10. Decyzja właściciela.

<a id="d121"></a>
- **#121 Zmianę rozmiaru mapy w edytorze można cofnąć:** strona „Rozmiar mapy” przyjmuje kafle na każdy bok, pokazuje nową ramkę na minimapie i przed zastosowaniem wylicza usuwane domy, jednostki i pozycje startowe; całość cofa jedno cofnięcie, a plik zmienia dopiero zapis. Remake po potwierdzeniu zapisuje mapę i wczytuje ją od nowa (bez cofania, niedostępne dla mapy jeszcze niezapisanej), a obcinany obszar pokazuje ramką na mapie. Faza 10.

<a id="d122"></a>
- **#122 Mapa ustawia mgłę wojny:** autor wybiera w edytorze ("Ustawienia mapy"), czy mgła dynamiczna jest domyślnie włączona i czy jest zablokowana. Wybór mapy zawsze ustawia checkbox na wartość mapy (także przy powrocie do niej), klik gracza obowiązuje do wyboru innej mapy, blokada wyłącza checkbox i serwer odrzuca zmianę. Mapa bez ustawienia zachowuje się jak dotąd. Remake nie ma takiego ustawienia mapy. Faza 10. Decyzja właściciela.

<a id="d124"></a>
- **#124 Powtórzona nazwa domyślna dostaje numer:** drugi gracz z domyślną nazwą „NoName” wchodzi do lobby jako „NoName 2”; w Remake'u odmowa. Zajęta nazwa wybrana przez gracza dalej jest odrzucana.

<a id="d125"></a>
- **#125 Zamknięcie okna w trakcie meczu pyta o potwierdzenie:** X i Alt+F4 pokazują na środku ekranu pytanie z tekstami strony wyjścia. Pytanie wstrzymuje grę tylko wtedy, gdy nie gra nikt inny.

## Gospodarka

<a id="d31"></a>
- **#31 Takt logistyki tragarzy:** przydział dostaw każdego gracza w każdym ticku, nie co `liczba_rąk` ticków.
<a id="d33"></a>
- **#33 Typ drzewa pod sadzonkę:** zawsze reguła par rodzajów terenu w czterech wierzchołkach.
<a id="d35"></a>
- **#35 Takt przydziału robotników:** w każdym ticku, jak #31.
<a id="d36"></a>
- **#36 Dojrzałe pole z misji:** dojrzałe i do zbioru od razu (wiek 255).
<a id="d37"></a>
- **#37 Pełna karczma:** jednostka bez wolnego miejsca wychodzi bez jedzenia (w Remake'u błąd: zjada rybę bez miejsca).
<a id="d38"></a>
- **#38 Kroki zadań:** następny krok w tym samym ticku, bez pustych ticków.
<a id="d40"></a>
- **#40 Pasek postępu szkoły:** liczy upływ szkolenia od jego rozpoczęcia (`trainingStart`), nie od zakolejkowania; w grze zachowuje się jak w r16397.
<a id="d72"></a>
- **#72 Zburzony dom:** mieszkańcy wychodzą na zewnątrz od razu, w tym samym wywołaniu (w Remake'u w swojej następnej aktualizacji), żeby żaden zapisany stan nie wskazywał zwolnionego domu.
<a id="d73"></a>
- **#73 Komendy budowy:** plan domu, droga, pole i winnica mają jawne komendy dodania i usunięcia, a nie przełączniki Remake'a.
<a id="d74"></a>
- **#74 Remisy przydziału:** przy równym koszcie wygrywa niższy numer slotu w puli (Remake przeszukuje place budowy od końca).
<a id="d75"></a>
- **#75 Odblokowanie budynku:** komenda postawienia planu domu zablokowanego typu jest odrzucana przez symulację (w Remake'u blokuje się tylko przycisk).

## Ruch i walka

<a id="d13"></a>
- **#13 Rozkaz oddziału w walce (MP):** blokadę sprawdza symulacja w chwili wykonania, spóźniony rozkaz odrzucany w całości ([ADR-0009](../decisions/0009-movement.md)).
<a id="d80"></a>
- **#80 Ruch grup bez zatorów:** jeden mechanizm dla wszystkich jednostek z trasą (cywile, wojsko; zwierzęta tras nie mają), bez trybu oddziału. Najpierw przydział slotów wg głębokości zamiast algorytmu węgierskiego: członkowie biorą sloty po kolei, wg rzutu na oś marszu (najdalej do przodu pierwszy), każdy najgłębszy wolny; dowódca zostaje na slocie 0. Potem start wg rzędu: członek przyjmujący rozkaz grupowy rusza po opóźnieniu równym swojej randze od frontu × 1 tick (front pierwszy, od wspólnego startu; ranga z pozycji, nie z indeksu), tylko przy przyjęciu rozkazu, i losowy rozstrzygacz remisów na jednostkę (klucze RNG symulacji). „Pasy” (koszt zatłoczenia w planowaniu tras) wycofane 10.12: pomiar nie pokazał zysku, a między grupami pogarszały czasy. Zapis może się zmienić, jeśli opóźnienie trzeba przechowywać. Widoczna różnica względem r16397 (drabina i progi były przeniesione wiersz po wierszu); testy przypięte do czasów Remake'a zmieniają się celowo. Decyzja właściciela (10.12), [ADR-0040](../decisions/0040-group-movement-slot-claim-and-lanes.md). Nadpisuje część #44 i #50 o ruchu grup.
<a id="d81"></a>
- **#81 Szturm czeka na swoich:** rzędy szturmu wg pozycji, opóźnienia liczone od wspólnego startu; bieg szturmu, który trafia na kolegę z grupy jeszcze ruszającego przed sobą, czeka na niego zamiast się kończyć (Remake kończy bieg). Krok zablokowany drzewem na wierzchołku (po przekątnej) lub inną przeszkodą nadal kończy bieg jak w Remake'u: szturm przez las jest trudny, to taktyka. Decyzja właściciela (10.12), [ADR-0040](../decisions/0040-group-movement-slot-claim-and-lanes.md).
<a id="d14"></a>
- **#14 Zwierzę na przekątnej:** tick bez ruchu tylko przy zawróceniu po przekątnej właśnie przebytej ([ADR-0009](../decisions/0009-movement.md)).
<a id="d20"></a>
- **#20 Melee walczący z cywilem:** co 6 ticków szuka wojownika w zasięgu i się przełącza. Odrzucone (08.12): zostaje zachowanie Remake'u.

## Teren i technika

<a id="d1"></a>
- **#1 Kafle przejść i maski:** rodzaj terenu w wierzchołkach, kompozycja w shaderze; mapy Remake'a wyglądają identycznie ([ADR-0004](../decisions/0004-terrain.md)).
<a id="d2"></a>
- **#2 Fixed-point i hash stanu** zamiast floatów i samej kontroli RNG ([ADR-0002](../decisions/0002-simulation-core.md)).
<a id="d4"></a>
- **#4 Model siatki:** logika na kaflach, dual grid dla rodzaju terenu i wysokości ([ADR-0004](../decisions/0004-terrain.md)).
<a id="d5"></a>
- **#5 Przekątne układy rogów:** rysowane maską, bez spłaszczania do „3 rogów”.
<a id="d7"></a>
- **#7 Skalowanie tekstur i zoom:** nearest i zoom mnożnikowy wokół kursora; kafel 40 px przy zoomie 1 ([camera.md](camera.md)).
<a id="d8"></a>
- **#8 Cieniowanie per teksel:** światło i zaciemnienie kwantyzowane per teksel kafla, niezależnie od zoomu; rogi mapy zaciemnione jednakowo ([ADR-0006](../decisions/0006-terrain-appearance.md)).
<a id="d32"></a>
- **#32 Nadrabianie po przycięciu:** najwyżej 0,5 s czasu gry na klatkę, reszta przepada ([ADR-0016](../decisions/0016-scenario-tests-game-speed.md)).
<a id="d78"></a>
- **#78 Grunt po wydobytym kamieniu:** odsłonięty grunt ma rodzaj kafla pod spodem także wtedy, gdy to losowa odmiana piasku, ziemi lub śniegu; Remake rozpoznaje tylko kafle podstawowe i w pozostałych przypadkach daje trawę. Decyzja właściciela (09.12): grunt pasuje do otoczenia. Tak wyznaczany jest przy wczytaniu grunt pod górami na mapach z Remake'a; wydobycie tylko go odsłania (#42).
<a id="d79"></a>
- **#79 Prędkości gry:** wycofane przez właściciela (19.12): F5–F8 ustawiają x1, x3, x6, x10 jak w Remake'u (wcześniej x1, x1,5, x3, x10). Pętla gry nadal obsługuje ułamkowe prędkości, symulacja dostaje zawsze całe ticki.

## Zachowane jak w r16397, bez numeru odstępstwa

- Friendly fire: pociski ranią własne i sojusznicze jednostki oraz domy (`projectiles.friendlyFire`); [friendly-fire.md](friendly-fire.md).
- Szturm nieprzerywalny: rozkazy wydane w trakcie biegu czekają do jego końca.
- Woda jak w Remake'u (#9 wycofane); UI 1:1 (#15 wycofane); poprawki wojska #17–#19, #21–#24, #28 wycofane; prędkości gry x1, x3, x6, x10 (#79 wycofane), a tryby ruchu #25 i #26 usunięte.

## Kierunki przyjęte, jeszcze niezrealizowane

Nie są różnicami w grze dziś; wpisane, żeby nie zginęły.

<a id="d11"></a>
- **#11 Edytor map:** niedestrukcyjny stos generatorów z ręcznym wykończeniem, własny format mapy.
- **#120 Edytor: losowy obrót i losowe elementy pędzla:** pędzel terenu ma pole „Losowy obrót” (dla wód domyślnie wyłączone); po wyłączeniu klawisz R obraca stawiane kafle, a brzegi idą za kierunkiem wody. „Losowe elementy” wyłączone zostawia ilość rudy bez zmian. Remake zawsze obraca kafle losowo, kierunek wody ustawia osobne narzędzie „magiczna woda”, a wyłączone „losowe elementy” sprowadza rudę do jednej ilości. Faza 10. Decyzja właściciela 23.12.
<a id="d43"></a>
- **#43 Miękkie reguły rozgrywki:** każda jako wymienna funkcja lub parametr danych.
<a id="d44"></a>
- **#44 Ruch:** przy problemach najpierw szukamy błędu portu, bez nowych mechanik. Nadpisane przez #80 w części zatorów grup: tam nowe mechaniki (przydział slotów wg głębokości, start wg rzędu) są przyjęte.
<a id="d46"></a>
- **#46 Rynek:** G5 buduje rynek Remake'a, później możliwa przebudowa (handel między graczami, losowe oferty).
<a id="d49"></a>
- **#49 Rozgrywka na mapach proceduralnych;** TSK i TPR zostają wiernymi kampaniami.
<a id="d68"></a>
- **#68 Czat głosowy:** dźwięk przygotowany pod niego, osobny zawodny kanał, razem z multiplayerem.
<a id="d6"></a>
- **#6 Szum na krawędziach masek:** odłożony do edytora map.
<a id="d77"></a>
- **#77 Podgląd mapy w menu:** dziś jak w Remake'u (rysowany z danych mapy po wybraniu). Na własnych mapach (własny format i edytor, faza 10) mapa niesie miniaturę o stałym rozmiarze i proporcjach: generowaną automatycznie (np. przy zapisie w edytorze) albo podmienioną przez autora na dowolny obraz (nie tylko z gry). Przy dynamicznej mgle wojny podgląd może ukrywać punkt startu gracza.

<a id="d42"></a>
- **#42 Teren wielowarstwowy:** pod każdą górą i złożem mapa przechowuje rodzaj gruntu i wysokość, które odsłania wydobycie (#114, #115). Własne mapy zapisują to, co ustawił autor; na mapach z Remake'a wynika to z wydobycia według reguł oryginału.
<a id="d114"></a>
- **#114 Góra kamienia osiada stopniowo:** z każdym uderzeniem kamieniarza góra obniża się po trochu, aż do wysokości gruntu pod nią, i po wydobyciu całego kamienia teren ma dokładnie tę wysokość. Kształt w trakcie i na końcu różni się trochę od Remake'a, także na mapach z Remake'a. Decyzja właściciela 22.12 ([ADR-0059](../decisions/0059-mining-reveals-the-ground.md)).
<a id="d115"></a>
- **#115 Po węglu odsłania się grunt spod niego:** wydobyty węgiel odsłania rodzaj gruntu namalowany pod nim w edytorze (w Remake'u zawsze ziemia); na mapach z Remake'a zostaje ziemia, poza miejscami, gdzie węgiel styka się z kamieniem: tam róg ma grunt spod kamienia albo, dopóki kamień leży, pozostaje kamienny. Decyzja właściciela 22.12 ([ADR-0059](../decisions/0059-mining-reveals-the-ground.md)).
- **#123 Edytor: etykiety zasobów złóż:** widać je zawsze, bez przełącznika (w Remake to domyślnie włączone pole „pokaż złoża” w oknie dodatków); etykieta, która przykryłaby inną, zsuwa się pod nią. Liczenie, wygląd i pomijanie pojedynczych kafli jak w Remake. Decyzja właściciela 23.12.

## Propozycje jeszcze nierozstrzygnięte

<a id="d3"></a>
- **#3 Skala mapy do 1024×1024** (w Remake'u 256×256).
<a id="d47"></a>
- **#47 Zwalnianie z Remake'a (dismiss):** kandydat, decyzja później.
<a id="d65"></a>
- **#65 Cykl dnia i nocy:** opcja meczu, w nocy mniejszy zasięg widzenia; tylko do omówienia.
<a id="d90"></a>
- **#90 Bariera zamiast czasu pokoju (propozycja):** kierunek zatwierdzony przez właściciela (10.12), do sprawdzenia w fazach 11–12 (generator, turnieje AI). Zamiast czasu pokoju z Remake'a (brak szkolenia w koszarach, istniejący żołnierze zamrożeni) między strefami drużyn stoi nieprzekraczalna bariera na linii środkowej, przez długość czasu pokoju ustawioną w lobby; wojsko można szkolić i przemieszczać od startu, w obrębie własnej strefy. Przy 2 drużynach to linia, przy 3–4 mapa podzielona na strefy drużyn. Tylko dla map z określonymi strefami (generator, edytor); mapy MP z Remake'a nie mają czasu pokoju ([#89](#d89)), a suwak czasu pokoju z lobby 1:1 steruje barierą.
  - **Po co:** klasyczny czas pokoju robi z gry grę binarną: ok. 2 godziny gospodarki, potem jedna bitwa, a zwycięzca w ok. 15 minut rozbiera przegranego. Bez czasu pokoju najlepszą grą jest rush. Dynamiczna mgła wojny ([#12](#d12)) już sama utrudnia all-in: ukryta kawaleria przeciw łucznikom, pikinierzy przeciw kawalerii, nieznana liczebność wroga.
  - **Reguły generatora do sprawdzenia:** (a) liczba przejść różna od liczby graczy (np. 3 albo 5–6 mostów przy 4v4), żeby „każdy trzyma swój most” nie działało; (b) za przejściem rozgałęzione sieci dróg sięgające 2–3 baz, nie korytarz; (c) nieregularne rozmieszczenie, przejścia nie zdradzają, kto stoi za nimi ani dokąd prowadzą; (d) mgła ukrywa, czy przejście jest obsadzone.
  - **Odrzucone w dyskusji:** otwarty sporny środek z surowcami (gospodarka KaM jest scentralizowana w jednej wiosce, nikt nie buduje ani nie wozi towarów daleko od startu); obronna asymetria dróg (przejście służy obu stronom).
  - **Otwarte:** jak pokazać barierę bez nowej grafiki (propozycje: linia na minimapie, przyciemniony pas, kursor „nie można”); czy wzrok przechodzi przez barierę (propozycja: tak, w zasięgu widzenia własnych jednostek); ataki przez barierę (propozycja: brak).
- **Kandydaci:** multiplayer (reconnect, obserwatorzy), paleta kolorów graczy, wyjście oddziału z wymuszonej walki, powtórki bez osobnej strony (jedna strona zapisów, [ADR-0024](../decisions/0024-main-menu.md)).
