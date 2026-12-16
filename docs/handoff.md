# Session 192 handover: phase 8 after stage 8.1

**Open decisions.** Risk audit of the 8.1 network code (unaudited from `40e0da2b`): before 8.2 or at the close of
phase 8. Recommended to the owner: before 8.2, since 8.2–8.4 build on the same turn gate (`MatchPacer`, `Host::mayRun`);
no answer yet, so ask at the start.

**Traps.** File operations in the main checkout (git merge, `tools/slot.ps1`, `tools/check.ps1`) need the sandbox off.
Auto mode refuses `git restore` of uncommitted work: correct an agent's wrong edits in place instead. A slot
implementer once left a stray edit in the main checkout: run `git status` in the main checkout before merging a slot
branch. Slot2 still holds the merged `feat/game-net-start-guest`; reassign it with `-Force`.

**Owner's bug report (N1).** Two app instances on one PC: host "utwórz serwer", port e.g. 12345, "stwórz serwer
lokalny", slots open; the other instance "znajdź serwer przez IP", the PC's local IPv4, port 56789, room 0, "połącz":
"połączenie nie powiodło się, brak połączenia sieciowego". Same with the internet server. Not yet settled: whether the
port mismatch (12345 vs 56789) was the owner's input or a default the UI forces, and whether 127.0.0.1 or a Windows
firewall prompt changes it; ask first. Diagnose with an implementer (root cause before any fix). Slots offering only
"wolny"/"zamknięty" is expected: AI slots were removed, an open slot takes a human.

**Start with.** N1, then 8.2p (stage 8.2 into slices, map the first).

Resume phrase: `ruszaj z N1`
