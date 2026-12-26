# Kierunek

Jedyny dokument, który wiąże agentów co do kierunku. Zmienia się tylko wtedy, gdy właściciel potwierdzi zmianę. Cała
reszta w `docs/design/` to propozycje, które mogą być błędne.

## Cel

Potyczki, do których chce się wracać: ludzie w sieci lokalnej i komputerowi przeciwnicy, którzy są prawdziwym wyzwaniem.
Zakres wersji 1.0: [ADR-0054](decisions/0054-scope-of-1-0.md).

## Teraz

**Zakład.** Budujemy generator map od nowa, element po elemencie. Są łąka i miejsca startowe, teraz rzeka.

**Gotowe, gdy** właściciel uzna w grze, że mapy z nowego generatora są warte rozegrania (założenie agenta, do
potwierdzenia).

**Dowody.** Przegląd z 25.12: w 21,5 godziny powstało pięć projektów rdzenia generatora, wszystkie wycięte. Ręczne mapy są
zmierzone pod kątem [rzeźby](recon/generator-recon/ground-relief.md), [lasków](recon/generator-recon/groves.md),
[rzek](recon/generator-recon/rivers.md) oraz [startów i granic](recon/generator-recon/starts-and-borders.md); to próbki, nie
reguły.

**Następna decyzja właściciela.** Czy laski i pierwsza rzeka wyglądają w grze dobrze.

## Decyzje właściciela

| Data | Decyzja | Dlaczego |
|---|---|---|
| 26.12.2026 | Generator powstaje od nowa, zostaje tylko jego panel | generator ma być zrobiony porządnie |
| 26.12.2026 | Każdy element projektujemy z właścicielem i sprawdzamy najpierw sam, potem z sąsiednimi; agent rusza dopiero po zgodzie właściciela | |
| 26.12.2026 | Wzorem wyglądu są ręcznie robione mapy; badamy tylko element, nad którym pracujemy. Układu nie bierzemy z nich wprost | nie powstały pod dynamiczną mgłę |
| 26.12.2026 | Kolejność: kod lasku od razu, równolegle projekt i próbki rzeki, potem skała z kamieniem; łąka na razie wystarcza, jej dopracowanie jest odłożone | lasek jest najbliżej kodu; nie dopracowujemy wiecznie tego samego |
| 26.12.2026 | Mapa jest dla 2-12 graczy i 0-4 drużyn w dowolnym układzie; starty zależą od ziarna, sojusznicy osiedlają się blisko siebie | |
| 26.12.2026 | Mniej więcej równe są tylko surowce startowe i miejsce do budowy; reszta ma być dzika i ciekawa, bez map lustrzanych i fraktalnych | to nie są mapy turniejowe |
| 26.12.2026 | Granice mają kierować tym, którędy się chodzi i co się trzyma; granica nie musi prowadzić od razu do przeciwnika, a środek mapy może mieć własne granice i miejsca do trzymania | przy dynamicznej mgle przez otwarte pole wchodzi się do wioski za darmo ([strategia](design/strategy.md)) |
| 26.12.2026 | Przejścia liczymy na granicę, nie na wroga; ma ich być dość dużo | za mało daje pat, za dużo zabija taktykę |
| 26.12.2026 | Rzeka jest ciągła i ładna, niezależnie od tego, co odgradza (wzór: rzeki z Across the Desert i Golden Cliffs); zwykle dzieli wrogów, a mapa może jej nie mieć, jeśli granice tworzy coś innego | |
| 26.12.2026 | Najpierw starty, potem swobodnie wijąca się rzeka przez luki między nimi, więc starty wyznaczają, którędy może płynąć; przejścia to zielone płycizny, nie piaszczyste brody | przy rzece kładzionej pierwszej brakowało miejsca na starty nierównych drużyn, a piasek przerywa rzekę ([przegląd](design/reviews/generator-river-review.md)) |
| 26.12.2026 | Rzeki mają różne kształty: przez całą mapę, zakończona jeziorem, rozwidlona, dwie osobne, a mapa bez rzeki dopiero razem z górami. Projekt obejmuje je od początku; w kodzie najpierw dwa pierwsze | jedna rzeka zawsze przez środek daje wciąż tę samą mapę; na ręcznych mapach tylko co piąta długa rzeka biegnie od krawędzi do krawędzi ([pomiary](recon/generator-recon/rivers.md)) |
| 26.12.2026 | Rzeka wchodzi do kodu: najpierw przez całą mapę i zakończona jeziorem, z łagodnymi brzegami, potem skarpy, potem rozwidlenie i dwie rzeki | próbki pokazały wyraźnie różne mapy; brzegi i kąty dopracowujemy na prawdziwym kodzie |
| 26.12.2026 | Dopóki nie ma gór, rzeka tylko rzadko nikogo nie rozdziela. Odnoga albo druga rzeka może rozdzielić sojuszników. Gdy każdy gra na każdego, niektórzy sąsiedzi mogą być bliżej siebie, żeby zmieściła się rzeka | bez rzeki między wrogami zostaje otwarte pole |
| 26.12.2026 | Skarpa rzeczna należy do rzeki: wąski pas skały tam, gdzie grunt leży dużo wyżej niż woda. Ma ją około dwóch rzek na pięć, po 1-3 odcinki | tak jest na ręcznych mapach ([pomiary](recon/generator-recon/river-banks.md)) |
| 26.12.2026 | Rzeka jest osobnym, wymiennym komponentem: jej przebudowa nie wymaga przebudowy reszty generatora | |
| 26.12.2026 | Gdy każdy gra na każdego, rzeka może osłaniać tylko część graczy, a reszta granic zostaje otwarta do czasu gór | |
| 26.12.2026 | Lasek to jeden element w trzech odmianach: gęsty las, luźny las i małe kępy; każdy gracz ma lasek przy starcie, z podobną liczbą drzew jak inni | drewno jest potrzebne od początku |
| 26.12.2026 | Laski są liściaste, iglaste i mieszane, od zwartych po luźne, losowane osobno dla każdego gracza. Stoją zwykle na trawie z łagodnymi przebarwieniami; wyraźna ziemia tylko czasem, głównie pod iglastymi. W lesie i obok leżą grzyby, pieńki, kłody i pojedyncze krzaki | na ręcznych mapach grunt pod lasem często zostaje taki, jaki był, a drobiazgi leżą przy większości lasów ([pomiary](recon/generator-recon/groves.md)) |

## Hipotezy

| Hipoteza | Skąd | Co by ją obaliło |
|---|---|---|
| Mały szkic przed terenem wystarczy: obszary (graczy i niczyje) oraz granice między nimi, twarde (rzeka, zwarte góry) i miękkie (góry do obejścia) | wniosek agenta z 26.12 z uwag właściciela o środku mapy i granicach; praktyka innych gier | szkic rozrasta się w plan całej mapy albo mapy z nim nie są ciekawsze niż bez niego |
| Generator ma działać bez przepisów na całe mapy | wniosek agenta z 23.12 po uwadze właściciela, że nie chce sztywnego podziału na mapy z rzeką i bez rzeki; research zalecał przepisy | mapy z przepisem wyglądają lepiej i nadal się od siebie różnią |
| Sceny wycięte z ręcznych map dadzą mapom brakujący środek | przegląd z 25.12 | mapa z wklejonymi scenami nie wygrywa wyraźnie w ocenie na ślepo |
