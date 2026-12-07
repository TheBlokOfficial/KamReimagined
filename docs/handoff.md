# Session 165 handover: new direction, competitive play

**In flight.** `feat/events-e7a-random-condition`: E7a stopped mid-work, one unbuilt WIP commit, paused with the
mission-events stage; delete the branch if the stage is dropped.

**Traps.** Implementers without `isolation: worktree` share the main checkout and switch each other's branches; every
parallel implementer needs its own worktree. The S4c map in `recon/ai-recon/s4-mapping.md` was wrong on three points;
`recon/ai-recon/S4c-handover.md` holds the corrected facts.

**Open decisions.** The owner wants competitive play first: a stable match loop, multiplayer, an advanced relational
multi-layer map generator so every match differs, and a strong autonomous AI; single-player missions, story missions,
campaigns and their scripts come later. Starts need not be from zero. Proposed shape, awaiting the owner's yes:
- Pillar 0, match loop: lobby (players, teams, AI slots, generator parameters, start presets: from zero, developed
  economy, armies only), match, victory, results, rematch; same loop for solo vs AI and multiplayer.
- Pillar 1, lockstep multiplayer: commands over the network, state-hash desync detection, replays from seed plus
  commands; LAN/IP first, relay server later.
- Pillar 2, generator: a graph of regions and relations (start zones, contested middle, passes, choke points, fairness
  constraints) with layers on top (relief, water and mountains, biome and tileset, deposits, objects, start setup),
  validated for pathing and balance; seed plus parameters reproduce the map.
- Pillar 3, autonomous AI through `PlayerView` and the player's commands: strategic, operational and tactical levels;
  headless AI-vs-AI tournaments on generated maps as benchmark and regression test.
Proposed order: match loop on existing maps, lockstep skeleton on LAN early, generator v1 then layers, AI alongside the
generator; each pillar starts with research, design note and ADR. Questions with recommendations:
1. Order as above? Recommend yes.
2. Multiplayer reach and player cap? Recommend LAN/IP first with a relay in the design; cap as Remake (12) unless the
   owner wants fewer.
3. AI fair only, or cheating difficulty levels too? Recommend fair by default, cheats only as an optional handicap.
4. May the generator later get new graphics, or only the existing tileset? Recommend existing tileset first (CLAUDE.md
   Never rule).
After the answers: rewrite the phases in `status.md`, add the direction to `design/deviations.md`, record it in an ADR.

Documentation first (owner, session 165): wrong guesses about mechanics (e.g. "warriors walk to the inn"; serfs carry
their food) must not reach designs. Proposed, owner liked it: D3–D8 open with the player-visible rules (who, what,
when, numbers) gathered from `research/` and `recon/`, then the code; order D5, D6, D8, D4, then D3 and D7 briefly;
rule for briefs and designs: a mechanics claim is checked in the subsystem document, missing facts go to research, and
new findings are added to that document in the same slice. Put the rule into `documents.md` and the contract.

D3 is a review, not only a description: does the code keep ADR-0030's split (general library vs classic campaign
controller), and two leaks of the classic AI into `sim` the owner flagged against the symmetric player/AI interface:
the S3f fog-knowledge flag in `FogState`, and S4c-1's feed that keeps offenders when the hand's controller is an AI
(same command, behaviour by issuer). Recommend: an explicit command flag usable by both, or one behaviour. Status
restructure proposed to the owner (close phase 5 with paused rows to the backlog, risk audit, new phases 6 knowledge
and audit, 7 match loop, 8 multiplayer, 9 generator, 10 autonomous AI); apply on the owner's yes.

**Start with.** Ask the four questions above; meanwhile the documentation slices D5, D6, D8 (no decision needed).
