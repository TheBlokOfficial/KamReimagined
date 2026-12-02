# Session 140: phase 5 research and fog of war design

**Done.** On `main` (`5992118`), docs only: Remake research for the whole phase 5 in `docs/research/kam-remake/`
([fog-of-war-model](../research/kam-remake/fog-of-war-model.md), [fog-of-war-player](../research/kam-remake/fog-of-war-player.md),
[ai-mission-settings](../research/kam-remake/ai-mission-settings.md), [ai-army-behaviour](../research/kam-remake/ai-army-behaviour.md),
[campaign-scripts-difficulty](../research/kam-remake/campaign-scripts-difficulty.md)), the code map
[fog-recon/code-map.md](../design/fog-recon/code-map.md), the design note [fog-of-war.md](../design/fog-of-war.md), its
review [fog-of-war-review.md](../design/reviews/fog-of-war-review.md), and deviations #12 rewritten with the owner's
decisions.

**Owner decisions (session 140).** Fog mode is a match setting, dynamic (default) or classic (Remake); campaign
defaults to classic. Dynamic has two layers: permanent explored and current visible, explored-not-visible drawn subtly
grey. Completed houses always see, with or without a worker. Enemy houses and the map are drawn as last seen. Orders
must not probe what is under fog. Reveal animation: variants switchable live in a temporary debug panel; the owner
picks one combination and the panel is removed.

**Review verdict: request changes.** Before the ADR the note must take: a saved source table instead of rebuilding
`viewers` from positions on load (blocker, F1); one fog state per fog-sharing group (F2); sparse last-seen tile memory
(F3); a bounded nearest-reachable search for walk orders to unreachable tiles (F5); house sight from every footprint
cell, values from `houses.dat`, market sight in `market.json` (F6); re-cut slices, F4 before F3, mode selector UI and
scenario default mode (F7); minor F8-F14.

**Open, for the owner.** Review F4: on grey tiles plan marks and walk arrows read live terrain and reveal changes.
Recommendation: house, road and field plans only on currently visible tiles (taken if no answer), then a line in #12.
Campaign difficulty: all 34 TSK/TPR missions ship Normal only; Remake's Easy/Hard script branches are dead. Import
Normal only, or turn the dead data into new levels (a deviation)?

**Next.** 1) Apply the review to the fog note, write ADR-0029 (fog of war), put its slice list in the roadmap.
2) AI (#10) design note, review, ADR and slices from the existing research. 3) Mission events and difficulty, same
pipeline. Session notes older than 7 days were not archived.
