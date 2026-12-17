# Cost of the sim state hash

Question: is comparing the state hash every 10 ticks (ADR-0041, as in Remake) cheap, and would every tick be affordable?

## Method

`kam_reimagined_server --bench-hash` runs the soak match through the host path and, on every tick, times `hashState` (a
full save visit into FNV-1a 64) and the tick without it, with `std::chrono::steady_clock`. At the end it logs the median
and maximum in microseconds over all ticks and over the last quarter ("late tick"). The timing is wall clock, so it
varies a little from run to run and is kept out of the sim.

Configuration: the `release` preset (`-O2 -g -DNDEBUG`, warnings as errors), the build that ships. The hash is a linear
walk over the state with a few integer operations per byte, so it is bound by memory and the optimiser; a Debug build
would be several times slower and says nothing about the player's machine. Numbers are from the dev machine (Windows,
MinGW GCC), one run of 20000 ticks per map, the tick budget being 100 ms (10 Hz).

The largest map by file size, MapsMP E-Day (1.5 MB), starts with no houses and 32 units, so it is not populated and
only gives the terrain-bound floor. The populated worst cases are the largest campaign missions, run for 20000 ticks.

## Numbers (microseconds, last quarter of the run)

| Map | Houses | Units | Hash median | Hash max | Tick median | Tick max |
|---|---|---|---|---|---|---|
| E-Day (30000 ticks, idle) | 0 | 32 | 599 | 1465 | 2 | 78 |
| TSK08 (30000 ticks) | 104 | 685 | 224 | 479 | 23 | 541 |
| VAS03 | 89 | 628 | 410 | 962 | 40 | 364 |
| THA07 | 561 | 2087 | 1083 | 3511 | 834 | 4077 |
| THA10 (most populated) | 635 | 3043 | 1132 | 1845 | 484 | 3631 |

The hash costs about 0.2 to 0.6 ms on an empty or small world (the terrain and fog arrays dominate) and about 1.1 ms on
the most populated mission. It is on the order of the tick itself, and on populated maps about twice the median tick.
The maxima (up to 3.5 ms; one 14 ms outlier over a whole THA07 run) coincide with the tick maxima and look like OS
scheduling noise, not a property of the hash.

## Verdict

Cadence 10 stays the default: the hash then costs about 0.1 ms per tick on average, about 0.1% of the 100 ms budget, and
on a single tick never more than a few milliseconds. Per tick would also fit (about 1.1 ms of 100 ms, about 1%), but it
gains only a faster detection (at most one second sooner), while putting the cost on slower guest machines and on the
dedicated server. The planning threshold of about 1 ms is crossed only on the heaviest missions, so the decision to keep
cadence 10 is confirmed; per-tick hashing is not needed and is not planned.
