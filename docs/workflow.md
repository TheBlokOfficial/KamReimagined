# Workflow: użytkownik ↔ architekt ↔ podwykonawcy

Ten dokument jest **umową roboczą**. Obowiązuje każdą sesję Claude Code i każdego subagenta.
Zmiany w nim wprowadzamy świadomie (commit `docs(workflow): ...`).

## 1. Role

| Rola | Kto | Odpowiada za |
|---|---|---|
| **Właściciel produktu** | Użytkownik | Wizja gry, priorytety, decyzje strategiczne i nieodwracalne (D3), może odwołać każdą decyzję D2. |
| **Orkiestrator-architekt** | Główna sesja Claude | Architektura, podział pracy, briefy dla agentów, weryfikacja wyników, integracja, raportowanie. **Nie czyta długich plików i nie prowadzi śledztw sam** — deleguje. |
| **Podwykonawcy** | Subagenci z `.claude/agents/` | Wąskie, dobrze zdefiniowane zadania. Pracują na minimalnym zestawie narzędzi. |

## 2. Decyzyjność

| Poziom | Przykłady | Kto decyduje |
|---|---|---|
| **D0 – rutyna** | Nazwy, drobne refaktory, kolejność zadań, wybór agenta, poprawki testów | Architekt, bez pytania. |
| **D1 – techniczna, odwracalna** | Struktura modułu, wewnętrzne API, mała biblioteka header-only | Architekt decyduje, zapisuje krótko w raporcie lub ADR. |
| **D2 – architektoniczna, pragmatyczna** | Nowa zależność zewnętrzna, granice modułów, formaty danych, model symulacji, algorytmy | Architekt decyduje po przeglądzie (`design-reviewer`, `tech-scout`) i od razu zapisuje ADR jako `Accepted`. Użytkownik dostaje informację w raporcie i może decyzję odwołać. |
| **D3 – preferencja, kierunek, nieodwracalne** | Gust i odczucie (wygląd, feeling rozgrywki), odstępstwa widoczne dla gracza, ogólny kierunek i zakres gry, licencje, publikacja, usuwanie historii, force-push | Tylko użytkownik. |

**Zasada podziału:** jeśli opcje da się obiektywnie ocenić jako lepszą i gorszą (jakość, wydajność, modułowość, koszt),
decyduje architekt. Jeśli wybór zależy od gustu, preferencji lub kierunku projektu, decyduje użytkownik.
Gdy architekt czeka na decyzję D3, pyta **jednym, konkretnym pytaniem** z rekomendacją, a w międzyczasie kontynuuje
pracę, której decyzja nie blokuje.

## 3. Raportowanie (architekt → użytkownik)

- **Język:** polski. Kod, komentarze, commity, nazwy: angielski.

### Rytm sesji
1. **Raport startowy.** Pierwsza odpowiedź każdej sesji to krótki raport: czy wiem, co mam robić, czy zadany wycinek
   jest jednoznaczny, i pytania, jeśli są. Po nim architekt **czeka na zielone światło** użytkownika
   i do tego czasu niczego nie zmienia.
2. **Praca.** Bez raportów pośrednich, także gdy kończą kolejni subagenci. Wolno wysłać 1–2 linijki statusu
   (co teraz robię, na jakim etapie jestem).
3. **Zatrzymanie tylko przy kosztownej decyzji.** Gdy coś nieoczekiwanego blokuje pracę, architekt sam podejmuje decyzje
   tanie w odwróceniu lub logiczne i mało ryzykowne (D0–D2), po czym pracuje dalej. Zatrzymuje się i pyta tylko wtedy,
   gdy decyzja jest kosztowna w odwróceniu albo jest decyzją D3.
4. **Raport końcowy** po ukończeniu całego wycinka, według szablonu niżej. Zwięzły, ale może być dłuższy niż startowy.

**Wiadomości użytkownika w trakcie pracy:** odpowiadamy w stylu komunikatora, luźno i kontekstowo,
od jednego zdania do krótkiej wymiany.

### Raport końcowy
- **Forma:** krótko, konkretnie. Szablon:
  1. **Wynik** – 1–3 zdania: co jest teraz prawdą.
  2. **Decyzje do podjęcia** – tylko jeśli są (z rekomendacją).
  3. **Ryzyka / niezweryfikowane** – tylko jeśli są.
  4. Linki do plików zamiast wklejania treści.
- Szczegóły (analizy, porównania) lądują w `docs/`, nie w czacie.

## 4. Delegowanie (architekt → subagent)

### Zasady
- **Tylko zdefiniowani agenci.** Pracę zlecamy agentom z `.claude/agents/` (minimalne narzędzia, dobrany model).
  Brak pasującego agenta → najpierw definicja, potem zlecenie. Ad-hoc `general-purpose` tylko wyjątkowo,
  z jawnie podanym tańszym modelem.
- **Wąski zakres briefu.** Jeden temat, konkretne katalogi i pliki, limit słów raportu. Agent nie przeczesuje całego repo „na wszelki wypadek".
- **Budżet agenta: ~150k tokenów.** Twardy limit kroków to `maxTurns` w definicji agenta, ale to tylko przybliżenie:
  koszt rośnie z rozmiarem kontekstu, nie z liczbą kroków. Wycinek, który się nie mieści, dzielimy na kilka briefów.
  Research dzielimy tak, by jeden brief dotyczył jednego modułu źródłowego lub jednego pliku danych.
  Agent, który nie zdąży, kończy ze `STATUS: partial` i listą pozostałych kroków.
- **Kontekst architekta.** Architekt nie czyta długich plików. Po przekroczeniu ok. 120k kontekstu zapisuje stan
  w roadmapie, żeby sesję dało się wznowić. Większe redakcje dokumentów zleca `docs-writer`; drobne poprawki
  robi sam.
- **Poprawki procesu przed startem agentów.** Zmiany definicji agentów i workflow z raportu `session-doctor` wprowadzamy,
  zanim ruszą agenci, których dotyczą (definicja jest wczytywana przy starcie agenta).
- **Domyślnie równolegle i asynchronicznie.** Niezależne zadania = osobni agenci w jednym kroku, w tle.
- **Jedno zadanie = jeden agent = jeden obszar plików.** Dwóch piszących agentów nigdy nie dotyka tych samych plików.
- **Minimalny kontekst.** Agent dostaje brief, nie historię rozmowy. Brief jest samowystarczalny.
- **Pełne wyniki do plików, do architekta tylko streszczenie.** Raporty badawcze → `docs/research/`.
- **Weryfikacja.** Raport agenta to deklaracja, nie dowód — architekt sprawdza diff / wynik testów przed zgłoszeniem „gotowe".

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

Definicje: `.claude/agents/*.md`. Każdy ma tylko potrzebne narzędzia.

| Agent | Do czego | Pisze kod? | Model |
|---|---|---|---|
| `kam-researcher` | Śledztwa w kodzie KaM Remake (Pascal), formaty plików, zachowanie gry | Nie (tylko raport w `docs/research/`) | sonnet |
| `cpp-implementer` | Implementacja funkcji w jednym module wg briefu | Tak | opus |
| `test-engineer` | Testy jednostkowe/regresji, testy determinizmu | Tak (tylko `tests/`) | sonnet |
| `code-reviewer` | Przegląd diffu: poprawność, granice modułów, determinizm | Nie | opus |
| `build-doctor` | CMake, zależności FetchContent, kompilacja, błędy linkera, CI | Tak (pliki build) | sonnet |
| `docs-writer` | Dokumentacja, ADR-y z notatek architekta | Tak (tylko `docs/`, `*.md`) | haiku |
| `design-reviewer` | Rozdziela zachowanie obserwowalne od wnętrza, wyłapuje kopiowanie rozwiązań Remake'a 1:1, proponuje lepsze | Nie (tylko raport w `docs/design/reviews/`) | opus |
| `tech-scout` | Porównanie bibliotek i narzędzi ze źródeł w sieci przed decyzją D2 | Nie (tylko raport w `docs/research/tech-stack/`) | sonnet |
| `session-doctor` | Zdrowie pracy agentowej: koszt tokenów, szybkość, jakość delegowania, zgodność z workflow, jakość dokumentów procesu | Nie (tylko raport w `docs/process/session-reviews/`) | opus |

`session-doctor` wywołujemy sporadycznie: po sesji kosztownej lub problematycznej albo co kilka sesji. Pracuje na metrykach
z `tools/session-metrics/session_metrics.ps1`, nigdy na surowych transkryptach. Nie ma kwoty ustaleń: poprawkę proponuje
tylko przy złamanej regule, zmierzonym istotnym koszcie, problemie powtórzonym lub sprzeczności w dokumentach, a najpierw
sprawdza, czy poprzednie poprawki zadziałały. Raport jest wejściem do decyzji architekta, nie listą do odhaczenia:
architekt ocenia każdą poprawkę osobno, a obserwacji nie wdraża automatycznie.

**Ścieżka mechaniki:** `kam-researcher` (co gracz widzi + liczby) → `design-reviewer` (jak to zrobić najlepiej) →
ADR / brief → `cpp-implementer` + `test-engineer` (testy z liczbami z oryginału) → `code-reviewer`.

Nowego agenta tworzymy, gdy ten sam typ zadania powtarza się ≥ 3 razy i nie pasuje do istniejących.

## 6. Git i GitHub

- Repo prywatne na GitHubie, gałąź główna `main` (zawsze się buduje).
- **Gałęzie:** `feat/<obszar>-<krótko>`, `fix/...`, `docs/...`, `chore/...`. Drobne zmiany docs/chore mogą iść prosto na `main`.
- **Commit od razu po zweryfikowanym kroku**, nie zbiorczo na końcu sesji.
- Poprawki z review przed merge: architekt przegląda ich diff (`git diff --stat` + przejrzenie), nie tylko wynik testów.
- **Commity:** [Conventional Commits](https://www.conventionalcommits.org/) po angielsku, zakres = moduł:
  `feat(sim): add deterministic RNG`, `fix(assets): handle empty rxx entries`.
- Merge funkcji po review (`code-reviewer`). Decyzje D2 architekt podejmuje sam i informuje o nich w raporcie (§2); D3 akceptuje użytkownik.
- **Commit i push nie wymagają potwierdzenia** (gałęzie funkcji i `main` po zielonym review). Force-push, przepisywanie
  historii i usuwanie zdalnych gałęzi to D3.
- Nigdy: force-push na `main`, commit zasobów gry, commit sekretów.

## 7. Definicja ukończenia (DoD) dla zmian w kodzie

1. Buduje się bez ostrzeżeń (ostrzeżenia traktowane jako błędy).
2. Testy przechodzą; nowa logika symulacji ma testy.
3. Zachowane granice modułów (`docs/architecture/overview.md`).
4. Kod symulacji deterministyczny (brak `float` w stanie symulacji, brak zależności od czasu ściennego / adresów / kolejności haszowania).
5. Zaktualizowana dokumentacja, jeśli zmieniło się API lub decyzja.
