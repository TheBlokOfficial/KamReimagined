# Roadmapa

Co trwa i co dalej. Fazy 0–3 (pierwszy obraz, świat z misji, wojsko, gospodarka) są zamknięte; stan faz zmienia
tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w
[rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md).

## Najbliższe sesje

1. **Faza 4: implementacja.** Menu główne jest skończone (sesja 131: własne teksty, Azjatyckie czcionki, siatka opcji
   [#56](design/deviations.md#d56), wersja i tryb w nagłówku zapisu). Plasterki w ADR-ach, w tej kolejności:
   najpierw pauza IG1 z [ADR-0027](decisions/0027-ingame-menu.md) (potrzebuje jej popup końca misji), potem cele
   G1–G2 z [ADR-0025](decisions/0025-mission-goals.md) (cele jako warunki AND/OR, sprawdzane co tick:
   [#57](design/deviations.md#d57), [#58](design/deviations.md#d58)), reszta menu w grze, a dźwięk
   ([ADR-0028](decisions/0028-sound.md)) od plasterka A1, który dodaje miniaudio i sprawdza dekodowanie MP2. Plasterki
   `sim` poprzedza plasterek mapowania.
2. **ADR-0026: drzewo odblokowań.** [Notatka](design/house-unlock.md) wymaga zmian po
   [przeglądzie](design/reviews/house-unlock-review.md): reguły na mapę i gracza „ukończenie X → blokada Y na
   Granted albo Default” zamiast list drzew. [Mapa skryptów kampanii](research/kam-remake/campaign-house-locks.md)
   (13 zestawów, model je pokrywa) nie ma jeszcze blokad z `.dat` tych misji ani momentu `OnHouseBuilt`; to pierwszy
   krok, potem poprawa notatki i ADR.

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
nagłówku zapisu. Kolejny audyt na koniec fazy.
