# 2026-11-22: session 122, ADR-0023 slice 6

## Done

- **ADR-0023 slice 6.** Load validation pairs a delivery's source and target through the mode-free
  `pairPossible(sourceKind, targetKind)` in `ware_slot.hpp` (an exhaustive `switch`; a barracks source reaches
  anything but a slot house, every other source reaches anything, store to store included). The recount sites in
  `world_check.cpp` and the stock rights in `world_commands.cpp` read `deliveryKind`. Results unchanged: hash dump
  byte-identical to `build/hash/base-0e11c4a.txt`, quick suite 1078/1078. Production +72/−36.
- **F2 pin.** `world_save_test.cpp` loads a barracks-to-store evacuation record whose barracks went back to Delivery.
  It already passed on the old restated rule, so it pins behaviour rather than fixing a bug. `barracksWorld` moved
  to the file's anonymous namespace to share it.
- Code map: [slice6-map.md](../archive/recon/code-quality-recon/slice6-map.md) (pinned to 058f6ac).

## Decisions (orchestrator)

- `refusableWares` not added: it would remove nothing. House validation keeps its type test (ignoring build state),
  since `deliveryKind` would make it stricter for unfinished houses.
- The cleanup program is closed with this slice.

## Next

1. Army 1:1 with Remake r16397 (roadmap, "Najbliższe sesje" item 1), in its own session.
