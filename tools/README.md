# tools

Narzędzia pomocnicze, każde w swoim podkatalogu (`tools/<name>/`), budowane jako osobne pliki wykonywalne.

Pomiar sesji agentowych nie jest narzędziem projektu: metryki i diagnozy prowadzi repozytorium silnika
(`D:\Projekty\agent-stack`, `tools/session-metrics/` i `diagnostics/`). Dawny dziennik procesu jest archiwum
w [docs/process/optimizer/](../docs/process/optimizer/).

Planowane:
- `asset_inspector`: podgląd archiwów sprite'ów, palet i map KaM (weryfikacja loaderów z `data`).
- `sim_runner`: headless uruchamianie symulacji (replaye, testy determinizmu, benchmarki).
