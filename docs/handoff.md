# Session 209 handover: phase 9 screens

**Traps.** Game processes launched from the same installation share `SavesMP`. Use separate installations or
machines when checking multiplayer saves. If ccache stalls, set `CCACHE_DISABLE=1` for the check process.
The regular quick suite needs a scoped run outside the Windows sandbox if pack replacement or UDP broadcast fails.

**Start with.** Queue row 3, [screen-core](recon/phase9-recon/screen-core.md). Keep the phase 9 decisions in
ADR-0051 and ADR-0052. Use the existing mission, terrain-edit and tick-zero fixtures when checking subsequent
changes to the simulation or save path. The full phase 9 risk audit remains at phase close.

To resume, use `faza 9`.
