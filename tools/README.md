# tools

Narzędzia pomocnicze, każde w swoim podkatalogu (`tools/<name>/`), budowane jako osobne pliki wykonywalne.

Istniejące:
- `session-metrics/session_metrics.ps1`: metryki sesji Claude Code (tokeny, wywołania, narzędzia, czas) z transkryptów
  z typem agenta, `maxTurns` i flagami limitów, wejście ważone cache'em, oraz ograniczone wycinki (`-Brief`, `-Find`,
  `-Timeline`). Wejście dla agenta `process-optimizer`. Skrypt PowerShell, nie jest
  częścią builda.

Planowane:
- `asset_inspector`: podgląd archiwów sprite'ów, palet i map KaM (weryfikacja loaderów z `data`).
- `sim_runner`: headless uruchamianie symulacji (replaye, testy determinizmu, benchmarki).
