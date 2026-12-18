# Session 196 handover: stage 8.6 LAN beacon

**Traps.** Opus slices in `host` and `server` ran far past their mapped size even after the contract's doubling: 8.5b1
(mapped 2000/650) used ~172k before its main code was written. Keep 8.6 opus slices to new code in one module, and
split at once if a slice must read much existing code. The owner's game locks `build/debug`: agents use
`-BuildDir build/slotN`, and slots are released after each merge. The quick suite sometimes skips the net
"IPv4 literal" test or a Remake-data test; neither is a failure.

**Open decisions.** None. Before 8.6c, ADR-0045 asks for a two-machine LAN run of the 8.6a loopback build (dual-stack
`V6ONLY=0` and the broadcast leaving through the right adapter, ideally on a PC with a VPN, Hyper-V or WSL adapter):
ask the owner to run it when 8.6b is merged.

**Start with.** 8.5e (sonnet): `tools/package.ps1` builds a second zip, `KamReimagined-Server-<version>-win64.zip`,
from the same commit as the game zip, in its own directory (server exe, MinGW DLLs, the data the simulation needs
without graphics and sound, `MapsMP`); the server finds data and maps relative to its exe instead of the baked
build-dir paths; README states that game and server must have the same version (owner, 18.12: like Minecraft, two
installs of one release). Also decided 18.12: the packaged exe is named `KamReimagined-Server.exe`, and started with
no arguments (double-click) it runs `serve` in its console window; the soak mode stays behind an explicit command.
Closing the console window is not handled (needs `platform` code); Ctrl+C is the documented stop. Then 8.6a (opus), from `docs/design/lan-beacon.md` and ADR-0045.

Resume phrase: `ruszaj z 8.5e`
