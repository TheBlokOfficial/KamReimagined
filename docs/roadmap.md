# Roadmapa

Co trwa i co dalej. Fazy 0–3 (pierwszy obraz, świat z misji, wojsko, gospodarka) są zamknięte; stan faz zmienia
tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w
[rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md).

## Najbliższe sesje

1. **Menu główne według [ADR-0024](decisions/0024-main-menu.md)** ([notatka](design/main-menu.md)). Plasterki, każdy
   widoczny w grze po scaleniu; błąd i zapis kolejki komend z własnym mapowaniem i implementacją na `sim`:

   | | # | Cel | Główne pliki | Linie |
   |---|---|---|---|---|
   | ✓ | M1 | Moduł `menu`, strona główna jako ekran startowy (atlas GUIMain, styl przycisku, `fntAntiqua`, okno 1024×768, test granicy); Jeden gracz startuje dzisiejszy mecz | `src/menu/`, `render/ui_atlas*`, `ui/widgets*`, `game/application*` | ~300 |
   | ✓ | M2 | `Shell`, `Transition`, `MatchScreen` z `Application`, dane gry zachowane; Esc w meczu wraca do menu | `game/application*`, `game/shell*`, `game/match_screen*` | ~300 |
   | ✓ | M3 | Strona Jeden gracz (samouczki wyłączone), `content::assembleMatch`, ekran ładowania, powrót po meczu | `menu/single_player*`, `content/match_assembly*` | ~250 |
   | ✓ | M4 | Strona błędu, trasowanie do niej błędów ładowania (dziś błąd startu meczu z menu kończy grę kodem 1; `Transition::ShowError` jest zadeklarowane) | `menu/error*`, `game/shell*` | ~120 |
   | ✓ | M5 | `content::MapCatalog` (skanuje tylko `Maps/` gry, z `.libx`), kopiowanie przy konfiguracji CMake wybranych map (na start 2–3 działające dziś z `--map`) z listy w `assets_src/maps.json` do `Maps/` obok exe i strona map z prostą listą nazw, Start, Wstecz | `content/map_catalog*`, `menu/single_map*` | ~300 |
   | ✓ | M6 | Widżet listy kolumnowej zamiast prostej listy | `ui/column_list*` | ~300 |
   | · | M7 | Radio, typ mapy, tytuł i opis | `ui/widgets*`, `menu/single_map*` | ~200 |
   | · | M8 | Lista rozwijana, lokacja i kolor, sojusznicy i wrogowie | `ui/dropdown*`, `menu/single_map*` | ~280 |
   | · | M8b | Podgląd minimapy wybranej mapy i ikony warunków wygranej i przegranej z `.dat` (do zmapowania; cele misji wymagają researchu fazy 4) | `menu/single_map*`, `content/map_catalog*` | ? |
   | · | M9 | Plik ustawień i `Saves/` w katalogu instalacji (przenośna), rozmiar okna, pamięć menu; bez zapisu ustawień w `--frames` i `--scenario` | `data/settings*`, `platform/install_dir*` | ~250 |
   | · | M10 | Checkbox; opcje: tryb okna, VSync i prędkość przewijania (kamera) | `ui/widgets*`, `menu/options*`, `platform/window*`, `game/camera*` | ~300 |
   | · | M11 | Plasterek mapujący pod M12 | brak (wyciągi) | 0 |
   | · | M12 | `sim`: kolejka komend w zapisie świata i w haszu, wersja 76, komentarz w `world_save.hpp` | `sim/world_save*` | ~80 |
   | · | M13 | Kontener zapisu z odciskiem reguł, stan startowy i log komend od ticku 0 (zapisy odtwarzalne jako powtórki), `makeRulesWorld`, autozapis z rotacją, strona wczytania (lista, Wczytaj, Wstecz) | `content/save_file*`, `menu/load*` | ~300 |
   | · | M14 | Okno modalne, Usuń z potwierdzeniem do kosza | `ui/popup*`, `menu/load*`, `platform/recycle*` | ~250 |
   | · | M15 | Zmiana języka w locie: ponowne wczytanie `UiFiles`, przebudowa drzew UI | `game/shell*`, `menu/options*` | ~200 |

   M1–M3 zrobione w sesji 126 ([notatka](sessions/2026-11-22-main-menu-m1-m3.md)), M4–M6 i część M7 (kolumny listy,
   ikony trybu, sortowanie, podtekst z opisu mapy) w sesji 127 ([notatka](sessions/2026-11-23-main-menu-m4-m7.md)).
   Następny krok to reszta M7: widżet radio (M7d) i strona z filtrem typu, tytułem i opisem (M7e) według
   [m7-map.md](design/main-menu-recon/m7-map.md); potem M8 z własnym mapowaniem. Decyzje właściciela (sesja 125) są w notatce: gra nie czyta plików Remake'a w runtime, mapy z `Maps/` obok exe,
   instalacja przenośna ([#51](design/deviations.md#d51), [#52](design/deviations.md#d52)), samouczki wyłączone do
   własnego formatu zdarzeń misji.
2. **Reszta researchu fazy 4:** cele misji z `.dat`, drzewo odblokowań budynków, menu pauzy i ekran końca misji, dźwięk;
   potem notatki projektowe.

## Fazy

| Faza | Zakres | |
|---|---|---|
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy, dźwięk | · |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10), osobny ADR): jedno AI z mądrzejszą taktyką, postawa i harmonogram ataków z ustawień misji (w TSK i TPR z `SET_AI_*`); zdarzenia misji w deklaratywnym formacie, poziomy trudności jako dane misji, mgła wojny ([#12](design/deviations.md#d12)) | · |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | · |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka) i strategia AI do potyczek na nich, multiplayer, kiedyś czat głosowy | · |

**Faza 4, do pamiętania.** Składanie meczu z misji powstaje w `content` (`assembleMatch`); `WorldBuilder` w `sim` to
osobny refaktor, nie warunek wstępny. Kolejkę komend `m_pending` zapisujemy razem ze światem
([ADR-0024](decisions/0024-main-menu.md), [notatka sesji 115](sessions/2026-11-20-risk-audit-3.md)). Karczma zablokowana na TSK20
odblokuje się z drzewem odblokowań.

**Dźwięk.** Biblioteka audio jest budowana i dostarczana z grą, gracz nic nie instaluje; wybiera ją właściciel po
porównaniu technologii (nowa zależność wymaga zgody w briefie). Porównanie ocenia też gotowość na czat głosowy:
mikrofon w tym samym backendzie co odtwarzanie, mikser strumieni PCM, wątek audio poza symulacją, później Opus oraz
redukcja echa i szumu. Głos szedłby osobnym, zawodnym kanałem, nie przez komendy lockstepu.

**Skrypty.** PascalScriptu Remake'a nie przenosimy. Blokady budynków, cele, poziom trudności i ustawienia AI są
właściwościami mapy, misji i zapisu; zdarzenia z kampanii TSK i TPR trafiają przy imporcie do małego deklaratywnego
formatu. Innych kampanii Remake'a ani map fanów nie obsługujemy.

## Audyt ryzyk

Ostatni przegląd kodu: `c667e43` (20.11). Nieprzejrzany zakres to głównie przeprowadzki kodu z sesji 117–121,
sprawdzone zrzutem hasha. Bez osłony hasha zostały tabele scenariuszy (pilnują ich testy parsera i zestaw
scenariuszy), poprawki kontraktu ticka, sterownik scenariusza w `game`, panele domu oraz zmiany pól zapisu
(wersje 73–75) i komendy podziału i łączenia oddziałów z sesji 123, a także menu i powłoka ekranów z sesji 126 (`content::assembleMatch`
ma testy determinizmu). Kolejny audyt na koniec fazy.
