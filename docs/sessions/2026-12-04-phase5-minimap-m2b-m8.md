# Session 151: minimap M2b, M7, M8 and the fog edge fix; mission events next

The [minimap](../design/minimap.md) is finished. M2b (sharp per-tile pixels), M7 (classic mode setting, spectator
whole map), M8 (camera centre bound to the frame) and the fix for the grey band on the seen edge are merged on `main`.
The combined build passes 1215/1215. The code map is [m2b-m7-m8](../design/minimap-recon/m2b-m7-m8-map.md). The design
note's "Done in session 151" paragraph holds the rules the slices chose.

**Agent rule.** The contract now says `tools/check.ps1` runs in the foreground with a 600 s timeout and is never polled
with `Start-Sleep`, because a pause over 5 minutes lets an agent's prompt cache expire.

**Late changes.** Minimap roads are warm grey cobble, and the minimap draws warriors only, with no civilians
(#66). Owner-coloured roads are in the backlog. The owner wants three AI variants: campaign AI (ADR-0030), possibly
Remake's skirmish AI, and our own smart AI. Whether to build the Remake variant is open. The owner wants every AI slice
explained before work starts, because rework is costly.

**Next steps.** Mission events: a mapping slice for E1-E3 of [ADR-0031](../decisions/0031-mission-events.md), then the
slices (the first visible message is in TSK04). Before the AI slices comes the ADR-0030 review, as in the
[roadmap](../roadmap.md). Fixes from the owner's minimap checks go first if any arrive.
