# Mission matrix: index of the 34 TSK and TPR missions

Parts: [tsk-01-10](tsk-01-10.md), [tsk-11-20](tsk-11-20.md), [tpr-01-07](tpr-01-07.md), [tpr-08-14](tpr-08-14.md). Slices: E1-E8 from ADR-0031 and the AI slices of ADR-0030 as they stood before its 2026-12-04 rewrite; in the rewritten ADR, the matrix's S1a+S1b correspond to S0a-S1b and its S3 to S3f+S3, the rest keep their names. Attack `TYPE 0` = repeating, `1` = once; delays are `COUNTER` (ticks), positions `POSITION`. **Every TPR attack is TYPE 0 = repeating** (grep: no `TYPE` other than 0 in TPR01-14), and TSK mostly too.

**Reading the table.** "Min" = slices for meaningful play; "Full" = Min plus these. Per `ai-no-build.md` a NO_BUILD hand still trains in its schools (S8t), orders weapons (S9) and equips (S4), so S8t, S9 and S4 sit in Full wherever an AI hand has a school, smithy or workshop, or stocked barracks, whatever the part says. E1 is needed only for messages or non-Normal difficulty; the human unlock chain is not E8. E7 (start hunger) is cosmetic, so Full everywhere. E8 here is unitBlock, ware distribution and ware blocks. Shorthand: E123 = E1-E3, E5 = E5a/b, t = target.

| Mission | AI hands | Min | Full adds | Note |
|---|---|---|---|---|
| TSK01 | 4 | S1a S1b S3 E123 E5 | S2 S4 S9 E7 E8 | p2 repeat 18@18000, 20@45000; unitBlock only matters with S4 |
| TSK02 | 1 | S1a S1b S3 E123 E4 | S2 S4 S8t S9 E7 E8 | once 30@54000 t3, repeat 50@72000 |
| TSK03 | 1 | S1a S1b S3 | S2 S5 | no houses; once 19/26/18, repeat 1 |
| TSK04 | 2 | S1a S1b S3 S4 E123 | S2 S5 S6 S8t S9 E7 E8 | repeat 40 and 30 without COUNTER |
| TSK05 | 5 (p3 ally) | S1a S1b S3 S4 E123 | S2 S5 S6 S8t S9 E7 E8 | script has no SetupAI: E7/E8 unsure |
| TSK06 | 3 (p2 ally) | S1a S1b S3 | S2 S5 | no houses |
| TSK07 | 5 (p4 ally) | S1a S1b S3 S4 E123 E6 | S2 S5 S6 S8t S9 E7 E8 | fog share p0-p4 off; ally town |
| TSK08 | 3 | S1a S1b S3 S4 E123 E4 | S2 S6 S8t S9 E7 E8 | repeat 36/48 waves, no COUNTER |
| TSK09 | 3 | S1a S1b S3 S4 E123 | S2 S6 S8t S9 E7 E8 | repeat waves 99000-210000 |
| TSK10 | 3 | S1a S1b S3 E123 | S5 | no houses |
| TSK11 | 3 | S1a S1b S3 S4 E123 | S2 S8t S9 E7 E8 | repeat 30-man waves t2 |
| TSK12 | 3 | S1a S1b S3 S4 E123 | S2 S8t S9 E7 E8 | COUNTER gate 36000-51000 |
| TSK13 | 4 | S1a S1b S3 | none | 1-man raids with positions |
| TSK14 | 3 (p3 ally) | S1a S1b S3 S4 E123 E6 | S2 S8t S9 E8 | ally AI must filter by alliance |
| TSK15 | 4 | S1a S1b S3 S4 | S2 S8t S9 E6 E8 | p4 builds: S10 optional |
| TSK16 | 4 | S1a S1b S3 S4 | S2 S8t S9 E8 | largest armament demand |
| TSK17 | 6 | S1a S1b S3 | none | no houses |
| TSK18 | 1 | S1a S1b S3 S4 E123 | S2 S8t S9 E8 | 70-man wave @68000 |
| TSK19 | 4 | S1a S1b S3 E123 E4 | S8t (p2 school) | scripted knight rush @150 |
| TSK20 | 7 (p1 ally) | S1a S1b S3 S4 E123 E6 | S2 S8t S9 E7 E8 | p5 70-man waves |
| TPR01 | 8 | S1a S1b S3 E123 E6 | S2 E7 | tactic; p5 not NO_BUILD: open |
| TPR02 | 3 | S1b S3 E6 | S2 | tactic, no town |
| TPR03 | 2 (p1 ally) | S1a S1b S2 S6 E123 | S5 S8t S9 | no attacks; 40 positions, workshops |
| TPR04 | 5 | S1a S1b S2 S3 E123 | S4 S5 S6 S8t S9 E7 | attack 36 > standing 24 (p3) |
| TPR05 | 5 | S1b S3 E6 | E7 | no barracks; schools not read |
| TPR06 | 6 | S1a S1b S2 S3 E123 E4 | S4 S8t S9 S10-S12 E7 | p4 builds |
| TPR07 | 5 | S1a S1b S2 S3 E123 E4 | S4 S8t S9 E7 | p1 attack 48 > 42 men |
| TPR08 | 2 | S1b S3 E4 | none | walk orders are the mission |
| TPR09 | 4 | S1a S1b S2 S3 S4 E123 | S8t S9 E7 | p4 barracks 1000 horses |
| TPR10 | 6 (p1 ally) | S1a S1b S2 S3 S4 E123 E4 | S8t S9 E7 | P6 walk @450 |
| TPR11 | 6 | S1b | S2 | groups only |
| TPR12 | 4 | S1a S1b S2 S3 S4 E123 | S8t S9 E7 | barracks 750 per ware |
| TPR13 | 5 | S1a S1b S2 | S8t? S9? | composition not read |
| TPR14 | 5 | S1a S1b S2 S3 S4 E123 | S8t S9 E7 | barracks 750 per ware |

## Playable after (minimal set met, cumulative of 34)

S1a 0, S1b 1, S2 2, S3 6, E1-E3 8, S4 19, E4 26, E5 27, S8t 27, S9 27, E6 33, E7 33, E8 33, S5-S7 34 (TPR03 needs S6), S10-S12 34. Full sets are met only after S8t-S12 for the town missions.

## Open items

- `tsk-11-20.md` not re-verified against raw TYPE lines; its E6 lines for TSK15/16 (hostile hand 3) are harmless.
- The importer parses neither `ADD_WEAPON` nor barracks stock (`mission_terrain.cpp:321-323` skips non-store `ADD_WARE_TO_LAST`): S4 needs it.
- TPR01 p5 has no `SET_AI_NO_BUILD` (builds?); TPR05 and TPR13 hand towns unread; TSK01 school unread; TSK11-12, 14-16, 18, 20 house types not itemised (S8t/S9 assumed from "production hub").
- S7 (fog) not assessed in any part. Ware ids in `tpr-08-14.md` unverified. `RECRUT_COUNT` meaning unverified.
- TPR attacks are repeating, so S3 re-firing and S4 refills apply to every TPR hand with attacks, not only the "S4" rows above.
