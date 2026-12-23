# Generator slice 1: open points

## Run

```
tools/check.ps1 -Target mapgen -NoTests -Config release
build/release/tools/mapgen/mapgen.exe --sheet --seed 100 --out <dir>
build/release/tools/mapgen/mapgen.exe --seed 1..50 --players 4 --teams 2 [--size 192] [--stats] --out <dir>
```

Per seed: `.krmap` folder, `.txt` report, plan and terrain PNG; `--stats` prints the reports only.

## Open

1. Look (judged by the owner):
   - gold and iron massifs still read as domes on a straight foot;
   - crowded maps turn into an even scatter of deposits with barriers lost between them;
   - rivers break into short pieces (material is chosen per border, chains stop at the first dead end);
   - two-player maps on a large size have a wide empty middle;
   - water is 1 to 6 percent against 7.
2. Time: maps from 8 players up take over the 200 ms line for a worker thread, up to about 3 s when 8 are built.
3. The slow test does not run the extremes of the character ranges.
4. `docs/architecture/overview.md` needs the `mapgen` module.
