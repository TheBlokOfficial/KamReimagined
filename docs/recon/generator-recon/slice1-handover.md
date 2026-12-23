# Generator slice 1: handover

State: `src/mapgen`, `tools/mapgen`, `assets_src/mapgen/generator.json` and `tests/mapgen` are in place; the release tool
and the `^mapgen\.` debug tests (3 of 3) build without warnings and pass. What is left is quality.

## Run

```
tools/check.ps1 -Target mapgen -NoTests -Config release
build/release/tools/mapgen/mapgen.exe --sheet --seed 100 --out <dir>
build/release/tools/mapgen/mapgen.exe --seed 1..50 --players 4 --teams 2 [--size 192] --out <dir>
```

Per seed: `.krmap` folder, `.txt` report, plan and terrain PNG. `--sheet` adds `sheet-terrain.png`, `sheet-plan.png`.

## Measured (release, sheet of seeds 100..119)

- 11 of 20 accepted, 4 at the first attempt. From 8 players up, 1 of 8 accepted.
- 256 tiles: about 100 ms for one map, about 900 ms when 5 are built. Up to 1.8 s at 232 with 12 players, over the
  design's 200 ms line for a worker thread.

## Steps not done

1. Acceptance rate. The failures left are a gold massif or stone blob that found no spot, and buildable or coal slightly
   under quota in crowded maps. Ideas: place massifs against ridges and let their bodies overlap them (`clear` rejects
   every rock vertex in the whole rectangle, although `massif` means to allow it outside the ore); count the buildable
   condition without the region limit; check the home radius against 12 players at 232.
2. Look, in order of weight (sheet of seed 100):
   - coal is two near-black round discs per player and dominates every picture; stone and gold read as stamps too
     (ragged, elongated shapes, one coal field, smaller `tiles * 1.6` spare);
   - gold and iron massifs are identical domes: vary foot side room, height and top outline;
   - crowded maps turn into an even scatter of stamps with barriers lost between them;
   - rivers break into short pieces (material is chosen per border, chains stop at the first dead end);
   - two-player maps on a large size have a wide empty middle;
   - walkable is 80 to 93 percent against about 75: widen barriers (`barrier` in `generator.json`), water is 1 to 6
     percent against 7.
3. `[slow]` test over player counts, sizes and character extremes: not written.
4. `^sim\.` terrain generator tests were not run after `ValueNoise` moved to `core` (same arithmetic and keys).
5. `docs/architecture/overview.md` needs the `mapgen` module (left to another agent by the brief).
