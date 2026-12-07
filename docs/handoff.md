# Session 167 handover: AU audit done, P2 next

**In flight.** `feat/events-e7a-random-condition`: E7a WIP, paused with the mission events (B-065); delete the branch
if phase 12 drops it.

**Traps.** The packaged game reads Remake files from `kam/`, listed in `cmake/KrPackage.cmake`; a loader that starts
reading a new Remake file must be added there, or the zip shows a missing asset only at runtime (A1 removes this).
Every non-Debug build is `WIN32_EXECUTABLE`, so the `release` preset has no console; stderr goes to `log.txt` next to
the exe. A stray build directory `run/` (Release, CPack zip) sits untracked in the checkout; the owner deletes it.
Installed Heliotrop is 4.4.0, so the contract's `context-budget` override is ignored until 4.5.1 is installed.

**Open decisions.** In ADR-0034 under open questions, each with its recommendation: networking library (ENet, at the
start of phase 8, needs consent), multiplayer cap 12, fair AI by default, generator on the existing tileset first,
import from the original only on a decision to publish. Decided this session, to turn into an ADR at phase 8: peers
get the host's start snapshot (B-066).

**Start with.** P2 from the queue; B-067 (measure agent builds, then ccache) is worth doing early since it speeds up
every slice.

Resume phrase: `P2`
