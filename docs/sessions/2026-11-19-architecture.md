# 2026-11-19: session 112, architecture

## Decisions (owner)

- **Deviations register** restructured: index, categories, short entries, withdrawn at the end; product-directions.md
  merged into it (new entries #42–#50). It stays Polish like the roadmap (CLAUDE.md updated). The #7 camera rules moved
  to [camera.md](../design/camera.md).
- **Code review** replaced by a risk audit at the end of each phase (contract updated). The first audit runs before
  phase 4 on `c45fb84..main` (~27.8k lines in `src`).
- **Mission scripts**: no PascalScript port. Building locks and unlock order, goals, difficulty and AI setup are map,
  mission and save properties; the TSK and TPR events go to a small declarative trigger format imported at build
  time. Other Remake campaigns and fan maps are not supported. Gameplay is built around procedurally generated maps
  (deviations #48, #49).
- **Phases** reordered: 4 game loop (menu, goals, end screen, save and load from UI, unlock tree), 5 opponent (AI,
  triggers, difficulty, fog), 6 campaign TSK and TPR, then map format, editor and multiplayer.
- **Army** returns to Remake r16397 behaviour for now (#50).

## Findings

- [sim-differences.md](../design/army-fidelity-recon/sim-differences.md): B1–B17. The only active alternative-mode
  element is the slot trade (#28, B1); lanes, shieldLeader and rowDepart are dormant code. #20 is accepted but not
  implemented. B15 (pushed member not re-sent by the order check) is undocumented. `storm-collision.md:36` is outdated.
- [ui-gaps.md](../design/army-fidelity-recon/ui-gaps.md): split and join are drawn but always disabled and have no
  `sim` command; the panel scroll click does not centre the camera. Six slices proposed.

## Open

- Audio: phase 4 stage or later (needs a new dependency and consent).
- Which B1–B17 differences to revert.

## Next steps

1. Risk audit session.
2. Army session: chosen reverts, then scroll click, split and join.
3. Phase 4 research, design note, ADR.
