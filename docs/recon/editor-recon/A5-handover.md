# A5 handover: remove the old terrain brush

The removal is complete and committed. Not yet verified after the last test fixes.

## State

- One full quick suite ran: 1856 tests, 4 failures, 1 skip (IPv4 literal test, unrelated to this slice).
- All 4 failures have an edit in the commit, none of them rebuilt or rerun: codec test indices
  (`tests/sim/command_codec_test.cpp`), world save row 98, save container 10 with its row (the command log bytes in
  the layout sample carry command indices), `tests/data/saves/terrain_setup_v98.bin` (v97 with the version field
  patched; the test comment asks to confirm it differs only by the format change).

## To do

1. `tools/kr.ps1 format`, then `tools/check.ps1` (full quick suite) in the slot; fix what fails.
2. Check that no `[slow]` test or `tools/` source still uses a removed name (`local/terrain_work` hashes are `[slow]`
   and were not run; they hash state with an empty command queue, so they are expected to stay).
