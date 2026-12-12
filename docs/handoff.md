# Session 185 handover: lobby over the host

**Traps.**
- The lobby map hash comes from the map's name and size, not its file contents (7.3e-4): 9b (map download) must
  detect a guest's differing file, so it needs a content hash first.
- The lobby Setup panel still shows the locally picked map and speed, not the room's broadcast; equal in phase 7,
  wrong once a real guest edits through the room.
- Slice notes for the next lobby slices are in `docs/recon/net-recon/7.3e-map.md`, sections "as built" at its end.
- The save map-path prefixes (`maps:`, `campaigns:`, `mapsmp:`) in `src/game/src/shell.cpp` have no test; the risk
  audit before phase 8 should cover them.

**Open decisions.**
- B-090 (menu navigation as a nested `switch`): under the new-mechanism rule it gets a design note; when, before or
  after 7.3e-5/9a/9b grow the lobby, is the owner's call (recommended: before 9a).
- Classic and Advanced AI in the lobby slot list follow Remake, while the project's AI differs
  ([#10](design/deviations.md#d10)): recommended to keep both until AI joins the match (7.4/7.6), then one "AI" item.
- Carried: the source for the pikemen-vs-cavalry rule in `design/strategy.md`; from session 178: P7 (b) terrain types
  from tiles at import, the start-camera centre check, the builder tower-range rule in `GetOutOfTheWay`, the M1a
  doorway gap, the package build log.

**Start with.** 7.3e-5 (dev guest, sonnet, [map](recon/net-recon/7.3e-map.md)), then 7.1b-9a and 9b.

Resume phrase: `gość lobby pokój`
