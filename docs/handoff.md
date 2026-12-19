# Session 199 handover: 8.8 and 8.9 to slices

**In flight.** The 8.9 design review (opus reviewer) was still running at the end; it writes
`design/reviews/mp-save-lobby-review.md`, uncommitted. If the file is missing or cut short, run the review again from
`design/mp-save-lobby.md`, checking its §6 against §6 of `design/match-reconnect.md` (revised after its review: 8.8a
split into a1/a2, a timed-out peer is Away and stalls the match until Drop).

**Traps.** The owner accepted every recommendation in §10 of both notes (19.12), so the notes' open questions are
closed; record them as decided in the ADRs. To save budget, the owner agreed to skip a separate seam check: the 8.9
review covers it. Slices go to an external tool, so each queue row must be self-contained (spec links, files, tests,
done criteria, size); at the end replace the `## Audyt` paragraph about the external tool with the new review range,
from the last design commit to `main`.

**Open decisions.** In-match chat is in the phase 8 scope of `multiplayer.md` but in no stage; the lobby has chat,
the match screen does not. Recommendation: add stage 8.10 "Czat w meczu" (research and design to the queue), and
route the 8.8/8.9 notices through one sink so they become chat lines when chat lands, which removes deviation P1.
Ask the owner whether to add it and whether it goes before 8.8.

**Start with.** Apply the 8.9 review to its note, then both ADRs and slices (8.8p, 8.9r in `status.md`), one
doc-writer per stage.

Resume phrase: `projekt 8.8 i 8.9 do plasterków`
