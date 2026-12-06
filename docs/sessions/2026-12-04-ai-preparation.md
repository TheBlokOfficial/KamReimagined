# Session 153: AI preparation

**Mission matrix.** Every TSK and TPR mission mapped for AI hands, defence positions, attacks, AI towns and script
events, with the slices after which it plays ([index](../research/kam-remake/mission-matrix/README.md)). Main facts:
nearly every AI hand has `SET_AI_NO_BUILD`, which stops only house, ware-flow and road planning while schools, repair,
weapon orders and barracks keep working ([ai-no-build.md](../research/kam-remake/ai-no-build.md)); attack `TYPE 0` is
repeating and almost every attack repeats; the importer does not read AI barracks stock (`ADD_WEAPON`). After S3, 6 of
34 missions play, after S4 with E1-E3 19, after E4 26.

**ADR-0030 rewritten and accepted.** AI as a player: a new `ai` module outside the sim, reading through a const
`PlayerView`, acting only through player commands; controllers run right after `tick()` in a single command loop
shared with scenario runs; controller state in its own save block, not hashed; host checkpoint designed for
multiplayer. The code facts are in [commands-map.md](../recon/enemy-ai-recon/commands-map.md) (no missing command); the
design review with F1-F12, all applied, in [the review](../design/reviews/0030-ai-as-player-review.md).

**Scope (owner).** The focus is the target skirmish AI built from scratch; the campaigns are a test ground. Only S0a-S4
are built now, as a general library that must not constrain the target AI; S5-S12 stay a behaviour reference and are
designed later as shared blocks. Campaign scripts E5-E8 only where a mission breaks without them. Recorded in
deviations #10 and the ADR.

**Next steps.** S0a (single command loop, command log and replay-without-AI in the scenario harness), then S0b (`ai`
module, `PlayerView`, save parts), each with a mapping slice first as the contract says. In parallel, in a separate
worktree, mission events E1-E3 (ADR-0031). Then S1a, S1b, S2 (adds `UnitAttacked`, which E5b reuses), S3f, S3, S4, with
E4 in parallel.
