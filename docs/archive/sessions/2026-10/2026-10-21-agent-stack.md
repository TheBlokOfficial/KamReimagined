# 2026-10-21: silnik agentowy stack

## Zakres

Silnik agentowy jako plugin `stack` niezależny od projektu (`D:\Projekty\agent-stack`), kontrakt
[.claude/project.md](../../.claude/project.md), migracja obecnej konfiguracji agentowej, instalacja pluginu w scope
użytkownika, próbna sesja. Poza zakresem: kod gry i merytoryczna treść dokumentacji.

## Zrobione

- Silnik `stack` 0.1.0 w `D:\Projekty\agent-stack` (repo git, lokalny marketplace `agent-stack`): zasady orkiestratora
  `plugins/stack/core/orchestrator.md` (wstrzykiwane hookiem SessionStart), agenci `researcher`, `implementer`,
  `reviewer`, `doc-writer`, `verifier`, skille `plan`, `end`, `init`, `write-doc`, `protocol`, hooki SessionStart
  i PostToolUse (Node.js), szablony kontraktu i raportu, README. `claude plugin validate` przechodzi; hooki
  przetestowane ręcznie: bez kontraktu, z kontraktem, `on-edit` udane, nieudane i `none`.
- Plugin zainstalowany w scope użytkownika (`stack@agent-stack`, włączony, czytany w miejscu z katalogu źródłowego).
- Kontrakt [.claude/project.md](../../.claude/project.md) wypełniony z CLAUDE.md, `docs/workflow.md` i definicji
  agentów.

## Decyzje

- Brak agenta `planner`: planuje orkiestrator (skill `plan`), ciężkie czytanie potrzebne do planu robi `researcher` — mniejsza pula agentów.
- Procedury ról w definicjach agentów; wspólny protokół subagenta jako skill `protocol` preładowany do każdego agenta (`user-invocable: false`) — jedno źródło formatu zwrotu.
- Hooki w Node.js — działają pod Git Bash i PowerShell; na tej maszynie nie ma Git Bash.
- Hook po edycji uruchamia tylko szybką komendę `on-edit:` z kontraktu; pełny `check` uruchamia `verifier` — pełny build po każdej edycji jest za drogi dla projektów kompilowanych.
- Układ repo silnika: marketplace w korzeniu, plugin w `plugins/stack/` — udokumentowany wzorzec źródła względnego.
- Modele domyślne: `researcher` i `verifier` haiku, `implementer` i `doc-writer` sonnet, `reviewer` opus; kontrakt może je nadpisać.
- Plik sesji powstaje na starcie, log decyzji jest dopisywany w trakcie — przetrwa kompakcję kontekstu.
- Hook SessionStart wstrzykuje zasady orkiestratora tylko w projektach z kontraktem; w pozostałych jedną linię.
- Agenci z powłoką mają w `tools` zarówno `Bash`, jak i `PowerShell`; zachowanie przy narzędziu nieistniejącym na danej maszynie sprawdza próbna sesja.
- `reviewer` ma `Write` wyłącznie na raport z przeglądu — design review tego projektu to dokumenty 10–50 KB, których nie warto przepuszczać przez kontekst orkiestratora.
- Ogólne zasady z obecnej konfiguracji (status `partial`, dyscyplina czytania, recenzje bez kwot, zasady pisania dokumentów, test „obiektywne czy preferencja”) przeniesione do silnika w wersji niezależnej od projektu.
- Kontrakt po polsku z angielskimi nagłówkami — nagłówki są interfejsem czytanym przez silnik.
- Nadpisania modeli w kontrakcie zachowują dotychczasowe wybory projektu: `implementer` opus, `researcher` sonnet, `doc-writer` haiku.
- `on-edit: none` — automatyczny clang-format po edycji zmieniałby plik za plecami agenta i psuł kolejne edycje; formatowanie zostaje w DoD.
- Bez `maxTurns` w agentach silnika — rozmiar pilnują podział na wycinki i status `partial`.
- Obecną konfigurację (~35 KB) przeczytał orkiestrator sam — jest materiałem decyzji migracyjnej, subagent przesłałby ją z powrotem.
- Plugin zainstalowany przed migracją — następna sesja dostaje zasady z hooka od startu, sama trafia na ten raport i jest zarazem próbą hooka.

## Decyzje użytkownika

- Silnik w `D:\Projekty\agent-stack`, plugin `stack`, pliki silnika po angielsku.
- Sesja kończy się handoffem przed migracją; migrację i próbną sesję robi następna sesja.

## Otwarte

- Propozycja migracji (niżej) nie była jeszcze pokazana do akceptacji. Nic nie zostało usunięte ani przeniesione.
- Do czasu migracji obowiązują równolegle stary CLAUDE.md z `docs/workflow.md` i nowy kontrakt z zasadami silnika.
  Przy sprzeczności (np. raport startowy, czytanie `workflow.md` na starcie) wygrywa silnik i ten raport.
- Niezweryfikowane w prawdziwej sesji: wstrzyknięcie zasad przez hook SessionStart; preload skilla `protocol`
  z `user-invocable: false`; start agenta z `Bash` w `tools` na maszynie bez Git Bash (jeśli nie wystartuje: usunąć
  `Bash` z `tools` i opisać w README silnika, że lista narzędzi jest pod Windows); nazwy `stack:<agent>` w narzędziu
  Agent.

## Propozycja migracji (do akceptacji użytkownika)

**Do silnika (już dopisane w wersji ogólnej):** role i model pracy (`workflow.md` §1); zasada „obiektywne decyduje
orkiestrator, preferencja użytkownik” (§2); rytm sesji, tryby komunikacji, raport końcowy, wyniki w treści zamiast
ankiet i przycisków, linki zamiast wklejania (§3); szablon briefu i zwrotu ze statusem, budżet wycinka, kontynuacja
powyżej ~100k, czytanie przez orkiestratora do ~200 linii, równoległość, jeden piszący agent na pliki, worktree
startuje z `main`, recenzje bez kwot, zwrot to deklaracja (§4); zasady dokumentów (§8, skill `write-doc`); z definicji
agentów: Grep i offset/limit dla plików powyżej ~300 linii, `partial` przy przekroczeniu budżetu, zakaz osłabiania
ostrzeżeń i testów, nie zmieniać statusu dokumentu bez briefu, nie wymyślać faktów, notatka researchu zakładana na
starcie, porównania technologii, diff plik po pliku poniżej ~12k znaków. „Zielone światło” po raporcie startowym
(§3.1) wypada: nowy model go nie przewiduje.

**Do kontraktu (już wpisane):** z CLAUDE.md zakres gry, zasady KaM Remake, twarde reguły kodu, budowanie, git;
z `workflow.md` D3 i decyzje oddane orkiestratorowi (§2), język (§3), limity briefów, ADR w dwóch sesjach, buildy
równoległe (§4), ścieżka mechaniki (§5), git (§6), DoD (§7), mapa „co gdzie” i języki dokumentów (§8); z agentów:
`kam-researcher` (kopia referencyjna, r16397, Observable/Internal), `design-reviewer` (kryteria i werdykty),
`cpp-implementer`, `test-engineer`, `build-doctor` (reguły kodu, testów, buildu), `tech-scout` (kryteria porównań),
dotychczasowe modele jako nadpisania.

**Do usunięcia:**

- `.claude/agents/` (9 definicji). Zastępstwa: `kam-researcher`, `tech-scout` → `researcher`; `cpp-implementer`,
  `test-engineer`, `build-doctor` → `implementer`; `code-reviewer`, `design-reviewer` → `reviewer`; `docs-writer` →
  `doc-writer`; `process-optimizer` → bez zastępstwa (następne sesje, pkt 2).
- `docs/workflow.md`: treść rozdzielona między silnik i kontrakt.
- CLAUDE.md: skrócony do 2–3 zdań o projekcie i odsyłacza `Kontrakt projektu: .claude/project.md`.

**Zostaje:** `.claude/settings.json` (uprawnienia projektu); `docs/archive/process/optimizer/` i `tools/session-metrics/` do
decyzji w osobnej sesji; sekcja „Następna sesja” roadmapy jako plan wycinków; historyczne raporty, przeglądy i ADR-y
z odwołaniami do starych agentów (opisują przeszłość); pamięć Claude.

## Następne sesje

1. **Migracja konfiguracji i próbna sesja**: cel: pokazać użytkownikowi propozycję migracji i czekać na akceptację; po
   niej usunąć i skrócić pliki z listy, sprawdzić, że hook wstrzyknął zasady i agenci `stack:*` działają; próbne
   zadanie przez `stack:doc-writer`: odsyłacze do `workflow.md` i starych agentów w żywych dokumentach (`README.md`,
   `docs/roadmap.md`, `docs/design/deviations.md`, `docs/design/terrain-grid-notes.md`,
   `docs/research/kam-remake/README.md`, `docs/decisions/0000-template.md`, `tools/README.md`) wskazują na kontrakt;
   raport w `docs/sessions/`. Start: ten plik, `.claude/project.md`, `D:\Projekty\agent-stack\README.md`.
2. **Pomiar sesji w silniku**: cel: zdecydować o `process-optimizer`, `tools/session-metrics/`
   i `docs/archive/process/optimizer/`, czyli przenieść ogólny pomiar sesji do silnika albo usunąć. Start: `tools/README.md`,
   `D:\Projekty\agent-stack\README.md`.
3. **Sesja 15 gry**: W4, poprawki ruchu zwierząt, W6. Start: [roadmap.md](../../../roadmap.md), sekcja „Następna sesja (15)”.

## Stan

- KamReimagined: `main`; ten raport i kontrakt zacommitowane; CLAUDE.md, `docs/workflow.md`, `.claude/agents/` bez
  zmian.
- agent-stack: `main`, commit `0222fe7`, bez zdalnego repo.
