# ADR-0032: Minimap

- **Status:** Superseded in part by [ADR-0037](0037-dynamic-view.md) (camera bound, minimap frame, classic option)
- **Date:** 2026-12-04
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions), after the
  design review (session 149); the cropped frame, neutral roads and fog behaviour are the owner's decision in
  [#66](../design/deviations.md#d66), the margin and minimum are tuned by the owner in game

## Context
Phase 5 needs the in-game minimap. Remake draws the whole map, one pixel per tile, in a 176×176 panel refreshed every
10 ticks ([research](../research/kam-remake/minimap.md)). The owner chose a frame cropped to the explored area with
smooth per-tile detail (#66). Our UI had no dynamic image path and no per-tile terrain colour
(code map).

## Decision
As in [the design note](../design/minimap.md), which holds the details. Slices and their status: [status.md](../status.md).
- the minimap is presentation only (`game` builds, `ui` places, `render` draws); nothing enters `sim`, saves or hashes;
- `game` rasterises an RGBA image at the panel's physical size on the CPU every 10 ticks and on frame, hand, mode or
  scale changes, each tile a flat square in the mean colour of its seen tile sprite (session 150 replaced the bilinear
  vertex sampling, which the owner found blurry); `render` shows it as a dynamic texture
  through a new UI draw command; the view rectangle is a per-frame overlay;
- the frame is the explored bounding box, rescanned from the explored plane at each rebuild, with a margin and a
  minimum from a data file, growing only when the box leaves it and never shrinking; classic mode shows the whole map;
- terrain colours are the mean RGB of the base-tile sprites computed at load; light and fog darkening come from one C++
  header shared with the terrain shaders;
- objects follow Remake's priority (house over unit over road, animals under roads), filtered by what the main view
  shows under fog.

## Alternatives considered
- GPU mesh of the frame with vertex colours → more `render` code for the same picture; the CPU image costs a fixed
  ~31k-280k pixels per refresh regardless of map size.
- One pixel per tile like Remake, then scaled → blocky when the frame is small, against #66.
- Explored box kept incrementally from per-tick fog changes → misses tiles under catch-up and needs separate load and
  hand-change paths; a rescan of ~128 KB of bits per refresh is cheaper to get right.
- Explored box in `sim` → new saved state for presentation only.
- Copying another game's margin rule → no shipped game documents one; values live in data and are tuned in game.

## Consequences
New: a dynamic-texture UI draw command, a read-only explored-plane accessor on `FogState`, a shared light and fog
header for the shaders and the minimap, a held-pointer state in the panel, minimap colours and frame values in a data
file, a `minimapClassic` gameplay setting. Alerts, beacons, the ally/enemy colour mode and squad markers stay in the
backlog.
