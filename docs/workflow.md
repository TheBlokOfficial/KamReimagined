# Workflow: użytkownik ↔ architekt ↔ podwykonawcy

Umowa robocza. Obowiązuje każdą sesję Claude Code i każdego subagenta. Zmiany: commit `docs(workflow): ...`.

## 1. Role

| Rola | Kto | Odpowiada za |
|---|---|---|
| **Właściciel produktu** | Użytkownik | Wizja gry, priorytety, decyzje D3. Może odwołać każdą decyzję D2. |
| **Orkiestrator-architekt** | Główna sesja Claude | Architektura, podział pracy, briefy, weryfikacja wyników, integracja, raporty. Ciężką pracę deleguje (§4). |
| **Podwykonawcy** | Subagenci z `.claude/agents/` | Zadania z briefu, na minimalnym zestawie narzędzi. |

## 2. Decyzyjność

| Poziom | Przykłady | Kto decyduje |
|---|---|---|
| **D0 – rutyna** | Nazwy, drobne refaktory, kolejność zadań, wybór agenta, poprawki testów | Architekt, bez zapisu. |
| **D1 – techniczna, odwracalna** | Struktura modułu, wewnętrzne API, mała biblioteka header-only | Architekt; zapis w raporcie lub ADR. |
| **D2 – architektoniczna, obiektywna** | Nowa zależność zewnętrzna, granice modułów, formaty danych, model symulacji, algorytmy | Architekt, po przeglądzie (`design-reviewer`, `tech-scout`). ADR od razu `Accepted`, informacja w raporcie końcowym. |
| **D3 – preferencja, kierunek, nieodwracalne** | Wygląd i odczucie rozgrywki, odstępstwa od oryginału widoczne dla gracza, kierunek i zakres gry, licencje, publikacja, force-push, przepisywanie historii, usuwanie zdalnych gałęzi | Użytkownik. |

- Opcje, które da się ocenić jako lepsze lub gorsze (jakość, wydajność, modułowość, koszt), rozstrzyga architekt.
  Wybór zależny od gustu, preferencji lub kierunku projektu rozstrzyga użytkownik.
- Odstępstwo od oryginału widoczne dla gracza architekt wpisuje do [docs/design/deviations.md](design/deviations.md)
  jako propozycję. Implementacja rusza po zatwierdzeniu przez użytkownika. Zmiana wewnętrzna, której gracz nie widzi, to D2.

## 3. Raportowanie

Język: polski we wszystkim, co czyta użytkownik, niezależnie od języka jego wiadomości.
Kod, komentarze, commity i identyfikatory: angielski.

### Rytm sesji
1. **Raport startowy** jest pierwszą odpowiedzią sesji. Mówi, czy zadanie jest zrozumiałe i czy wycinek jest
   jednoznaczny, oraz zadaje pytania, jeśli są. Do zielonego światła użytkownika architekt niczego nie zmienia.
2. **Praca** idzie bez raportów pośrednich, także po zakończeniu pracy subagenta. Bieżących kroków nie opisujemy,
   bo użytkownik widzi przebieg pracy. Wiadomość w trakcie, najwyżej 1–2 linie, wysyłamy tylko z informacją nową
   dla użytkownika (nieoczekiwany wynik, przyjęte założenie, zmiana planu), która nie wymaga odpowiedzi.
3. **Blokada.** Decyzję D0–D2 architekt podejmuje sam i pracuje dalej. Decyzję D3 albo kosztowną w odwróceniu
   zgłasza jednym pytaniem z rekomendacją i wstrzymuje tylko pracę, którą ta decyzja blokuje.
4. **Raport końcowy** przychodzi po ukończeniu całego wycinka.
5. **Wiadomość użytkownika w trakcie pracy:** odpowiedź w stylu komunikatora, o długości zależnej od potrzeby.
6. Wyniki, wnioski i pytania są zawsze w treści odpowiedzi. Nie zastępuje ich ankieta ani przyciski wyboru.

### Raport końcowy
1. **Wynik** – 1–3 zdania: co jest teraz prawdą.
2. **Decyzje do podjęcia** – z rekomendacją, jeśli są.
3. **Ryzyka i rzeczy niezweryfikowane** – jeśli są.

Linki do plików zamiast wklejania treści. Analizy i porównania trafiają do `docs/`, nie do czatu.

## 4. Delegowanie (architekt → subagent)

### Zasady
- **Agenci z `.claude/agents/`.** Typ zadania, który się powtórzy, dostaje definicję agenta przed pierwszym zleceniem
  (minimalne narzędzia, najtańszy wystarczający model, `maxTurns`). Zadanie jednorazowe bez pasującego agenta:
  `general-purpose` z jawnie podanym modelem `sonnet` lub `haiku`.
- **Brief:** jeden temat, wskazane pliki i katalogi, limit słów raportu. Brief jest samowystarczalny; agent nie dostaje
  historii rozmowy.
- **Budżet agenta:** wycinek mieści się w ~150k tokenów kontekstu. Większy dzielimy na kilka briefów; w researchu jeden
  brief to jeden moduł źródłowy lub jeden plik danych, a brief `cpp-implementer` obejmuje najwyżej ~600 nowych linii
  razem z testami (szacunek architekta przed zleceniem; testy dodają zwykle tyle linii co kod produkcyjny). Agent,
  który nie zdąży, zwraca `STATUS: partial` z listą pozostałych kroków.
- **Kontynuacja pracy agenta:** kolejny krok albo poprawki z przeglądu dla agenta, który zakończył
  z `subagent_tokens` > ~100k, architekt zleca nowemu agentowi briefem (gałąź, ścieżka worktree, ustalenia przeglądu),
  a nie przez `SendMessage`. `SendMessage` służy do dokończenia przerwanego briefu (limit tur, przerwa API).
- **Kontekst architekta:** architekt czyta pliki do ~200 linii albo wskazane fragmenty większych; resztę czytają agenci.
  Wycinek z nowym ADR-em zajmuje dwie sesje. Sesja projektu kończy się commitem ADR-u po przeglądzie `design-reviewer`
  i listą wycinków implementacji (cel, zakres plików, szacunek linii) w sekcji „Następna sesja” [roadmapy](roadmap.md);
  wolno w niej zlecać implementacje niezależne od tego ADR-u. Sesja implementacji czyta ADR i roadmapę, a research
  czytają implementerzy według briefu. Uzasadnienie: każdy token w kontekście architekta jest wysyłany ponownie przy
  każdym jego kolejnym wywołaniu.
  `docs-writer` nie ma powłoki, więc jego zmiany commituje architekt. CLAUDE.md, workflow, ADR-y i definicje agentów edytuje sam; pozostałe redakcje dokumentów zleca `docs-writer`.
  Zmiany workflow, definicji agentów i `tools/session-metrics/` przygotowuje też `process-optimizer` (§5).
- **Równolegle i w tle:** niezależne zadania to osobni agenci uruchomieni w jednym kroku.
- **Jeden piszący agent na obszar plików.** Dwóch piszących agentów nigdy nie dotyka tych samych plików.
- **Izolacja `worktree` startuje z `main`**, nie z bieżącej gałęzi. Gdy gałąź funkcji ma kod, którego agent potrzebuje,
  równolegli agenci pracują w głównym checkoucie: każdy w osobnym katalogu builda (`cmake --preset debug -B build/<nazwa>`)
  i commituje tylko jawnie wymienione pliki (bez `git add -A`).
- **Wyniki:** pełne w plikach (research → `docs/research/`), do architekta tylko streszczenie.
- **Recenzje bez kwot:** brief agenta recenzującego nie podaje liczby ustaleń, a „brak zmian” jest poprawnym wynikiem.
  Architekt ocenia każdą rekomendację osobno.
- **Weryfikacja:** raport agenta to deklaracja. Architekt sprawdza diff lub wynik testów, zanim uzna pracę za skończoną.

### Szablon briefu
```
CEL: <jedno zdanie – co ma być prawdą po zadaniu>
KONTEKST: <tylko niezbędne fakty + ścieżki do docs/ADR>
ZAKRES: <pliki/katalogi, które wolno zmieniać>  POZA ZAKRESEM: <czego nie ruszać>
DEFINICJA UKOŃCZENIA: <testy, build, plik raportu>
BUDŻET: <limit odczytów, czego nie czytać, co pominąć; obowiązkowe dla kam-researcher i code-reviewer>
RAPORT: <format i limit słów>
```

### Szablon raportu agenta (zwracany architektowi)
```
STATUS: done | partial | blocked
ZMIANY: <lista plików lub "brak">
WERYFIKACJA: <co uruchomiono i wynik>
UWAGI: <ryzyka, odstępstwa od briefu, pytania – tylko jeśli są>
```
Limit: **≤ 250 słów**, chyba że brief mówi inaczej. Bez powtarzania briefu, bez wklejania kodu.

## 5. Katalog agentów

Definicje, modele i limity: `.claude/agents/*.md`.

| Agent | Do czego | Pisze |
|---|---|---|
| `kam-researcher` | Śledztwa w kodzie KaM Remake (Pascal): zachowanie gry, liczby, formaty plików | Raport w `docs/research/` |
| `cpp-implementer` | Implementacja funkcji według briefu (rozmiar wycinka: §4) | Kod |
| `test-engineer` | Testy jednostkowe, regresji i determinizmu | `tests/` |
| `code-reviewer` | Przegląd diffu: poprawność, granice modułów, determinizm | Nic |
| `build-doctor` | CMake, zależności FetchContent, kompilacja, linker, CI | Pliki build |
| `docs-writer` | Dokumentacja i ADR-y z notatek architekta | `docs/`, `*.md` |
| `design-reviewer` | Oddziela zachowanie obserwowalne od wnętrza, wskazuje lepsze rozwiązania niż Remake'owe | Raport w `docs/design/reviews/` |
| `tech-scout` | Porównanie bibliotek i narzędzi przed decyzją D2 | Raport w `docs/research/tech-stack/` |
| `process-optimizer` | Optymalizacja procesu na podstawie metryk sesji: workflow, definicje agentów, narzędzie metryk | Commity na gałęzi `docs/process-<data>`, katalog [docs/process/optimizer/](process/optimizer/) |

- `process-optimizer` uruchamia architekt na polecenie użytkownika, z izolacją `worktree`. Architekt przegląda diff
  każdego commita z gałęzi i scala przyjęte na `main`. Każde odrzucenie zapisuje jednym wierszem z powodem
  w [rejected.md](process/optimizer/rejected.md).
- **Ścieżka mechaniki:** `kam-researcher` (co gracz widzi + liczby) → `design-reviewer` (jak to zrobić najlepiej) →
  ADR / brief → `cpp-implementer` + `test-engineer` (testy z liczbami z oryginału) → `code-reviewer`.

## 6. Git i GitHub

- Repo prywatne na GitHubie. Gałąź `main` zawsze się buduje.
- **Gałęzie:** `feat/<obszar>-<krótko>`, `fix/...`, `docs/...`, `chore/...`. Zmiany dotyczące wyłącznie dokumentacji
  albo typu `chore` idą prosto na `main`.
- **Commit po każdym zweryfikowanym kroku**, nie zbiorczo na końcu sesji.
- **Commity:** [Conventional Commits](https://www.conventionalcommits.org/) po angielsku, zakres = moduł:
  `feat(sim): add deterministic RNG`, `fix(assets): handle empty rxx entries`.
- **Merge** gałęzi funkcji po review `code-reviewer`. Poprawki z review architekt przegląda w diffie przed merge.
- Commit, push i merge nie wymagają pytania. Force-push, przepisywanie historii i usuwanie zdalnych gałęzi to D3 (§2).
- Nigdy: force-push na `main`, commit zasobów gry, commit sekretów.

## 7. Definicja ukończenia (DoD) dla zmian w kodzie

1. Buduje się bez ostrzeżeń (ostrzeżenia są błędami). Każdy zmieniony plik `.cpp`/`.hpp` przeszedł `clang-format -i`
   (ścieżka w [CLAUDE.md](../CLAUDE.md), sekcja „Budowanie”); `third_party/` jest wyłączone.
2. Testy przechodzą; nowa logika symulacji ma testy.
3. Granice modułów zgodne z [overview.md](architecture/overview.md).
4. Spełnione reguły determinizmu z [CLAUDE.md](../CLAUDE.md).
5. Dokumentacja zaktualizowana, jeśli zmieniło się API lub decyzja.

## 8. Zasady dokumentów

Dotyczą CLAUDE.md, `docs/`, README, definicji agentów i pamięci Claude.

1. **Wypowiedź użytkownika to intencja, nie tekst do zapisu.** Do dokumentu trafia reguła wynikająca z intencji,
   sformułowana od nowa. Bez cytatów, parafraz, przykładów z rozmowy i historii, z której reguła wynikła.
2. **Reguła jest jednoznaczna i sprawdzalna:** warunek → działanie, z progami liczbowymi zamiast przymiotników
   („długi”, „duży”, „drobny”).
3. **Uzasadnienie** dopisujemy tylko wtedy, gdy bez niego nie da się zastosować reguły w nietypowym przypadku.
   Najwyżej jedno zdanie.
4. **Jedna reguła, jedno miejsce.** Inne dokumenty linkują, nie powtarzają:

   | Treść | Miejsce |
   |---|---|
   | Zakres gry, twarde reguły kodu, budowanie | `CLAUDE.md` |
   | Proces: role, decyzje, raporty, delegowanie, git, DoD | `docs/workflow.md` |
   | Zachowanie konkretnego agenta | jego definicja w `.claude/agents/` |
   | Decyzja techniczna | ADR w `docs/decisions/` |
   | Status i plan | `docs/roadmap.md` |
   | Opis projektu dla człowieka | `README.md` |
   | Pamięć Claude | tylko to, czego nie ma w repo |

5. **Jeden dokument, jeden język.** Po polsku: CLAUDE.md, `docs/`, README. Po angielsku: definicje agentów, pamięć,
   kod, commity. Identyfikatory, ścieżki i komendy zostają w oryginale.
6. **Zmiana reguły** to edycja jej jedynego miejsca. Nowa reguła zastępuje starą, a nie stoi obok niej. Po zmianie
   szukamy sprzeczności w CLAUDE.md, `docs/workflow.md` i `.claude/agents/`.
7. **Szybko zmienne dane** (status, liczby, listy postępów) nie są kopiowane, tylko linkowane do źródła.
