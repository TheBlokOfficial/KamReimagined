# Session 152: campaign K1-K4, every AI as a player

**Campaign.** Pulled forward from phase 6 so the owner can play TSK and TPR missions in order and test the AI on them.
Merged on `main`, 1220/1220 tests: K1 campaign data (`info.cmp` parser, `CampaignCatalog`, progress file in
`<saves>/Campaigns/<ID>.txt`, unlock rules, `--unlock-campaigns` testing switch; campaigns copied from the install at
configure time like maps), K2 Campaigns list page with the map image in the UI atlas, K3 campaign map page (flags,
path dots, briefing parchment, Start Mission), K4 the loop (win unlocks, results Continue to the map, briefing mp3 on
the music channel). A column list look fix and a fidelity pass followed from the lossless widget tables in
[campaign-ui-widgets.md](../research/kam-remake/campaign-ui-widgets.md). Research: campaign-data.md, campaign-ui.md;
code map: [campaign-recon](../design/campaign-recon/code-map.md). Leftovers are in the backlog.

**AI as a player.** The owner chose that every AI, the classic campaign one included, runs outside the tick where the
game authority is and sends player commands that go to the queue and the replay; its state is saveable and a local
host broadcasts checkpoints so a new host can resume it ([#10](../design/deviations.md#d10)). ADR-0030 is marked for
revision: the inside-the-tick model, outbox and hashed `AiState` go.

**Contract.** A `partial` return writes its findings or a handover file first and returns the path. UI research is
lossless (per widget: type, style, sprite, font, colour, alignment, anchors), and UI briefs carry that table.

**Open for the owner.** Menu buttons use the stone pinned to the page (#53); Remake windows it by screen position,
which differs only when the window is not 1024x768. The owner judges whether the button backgrounds now match.

**Next steps.** Fixes from the owner's campaign checks first. Then the session plan agreed with the owner, kept in the
[roadmap](../roadmap.md): a preparation session (ADR-0030 rewrite for the AI-as-player model with the player commands
the classic AI needs, controller state in the save and the host checkpoint; a "mission matrix" research of what each
TSK and TPR mission uses; the AI slice walk-through with the owner), then AI S1-S3, then S4 with events E1-E3 in
parallel worktrees, then the rest.
