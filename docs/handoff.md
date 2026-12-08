# Session 168 handover: A1 importer, S2c next

**In flight.** `feat/events-e7a-random-condition`: E7a WIP, paused with the mission events (B-065); delete the branch
if phase 12 drops it.

**Traps.** Until A1-S6, the packaged game still reads Remake files from `kam/` listed in `cmake/KrPackage.cmake`; a
loader that starts reading a new Remake file must be added there. Every non-Debug build is `WIN32_EXECUTABLE`; stderr
goes to `log.txt` next to the exe. Slice estimates in `docs/recon/a1-importer-recon/mapping.md` §4 carry a 2.2x factor
from S1 that proved too high: S2a used ~62k against ~120k, S2b ~75k; size S3–S7 for sonnet (budget now 150k) without it.

**Open decisions.** In ADR-0034 under open questions, each with its recommendation: networking library (ENet, at the
start of phase 8, needs consent), multiplayer cap 12, fair AI by default, generator on the existing tileset first,
import from the original only on a decision to publish. To turn into an ADR at phase 8: peers get the host's start
snapshot (B-066).

**Start with.** A1-S2c (opus; makes old saves incompatible, accepted by the owner as Q2), then S3–S7 on sonnet.

Resume phrase: `A1-S2c`
