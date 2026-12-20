# Session 203 handover: MP saves and match chat

**Traps.** Two game copies from one install share `SavesMP`: on a vote return the guest's `paused` overwrites the
host's and the host's Start from it fails, so test 8.9g/8.9h on two machines (or two installs). The deciding vote shows
799 alone, not 796 plus 799. `PeerRouter::endMatch(KeepPeers, notice)` sends `ReturnToLobby` itself; 8.9i passes the
save name and tick the same way. A guest's save holds no AI controller state. `ReturnVote` recount emits only when it
passes the vote; an Away voter's yes counts again if the hand returns.

On Windows the sandboxed compiler cache can stall: run `tools/check.ps1` with escalation. Set `KR_TEST_LAN_IPV4` to the
active LAN address for the optional test. Slot implementers must be told to use absolute paths inside their slot: one
wrote into the main checkout by mistake. Merging from a slot checks `main` out there; detach the slot afterwards so the
main checkout can take `main` again. Up to three implementers in parallel, in slots, when their files are disjoint.

**Start with.** 8.9i (dedicated server) and, in parallel in slots, 8.10a and 8.10c1; 8.10b2 after 8.10a. Before 8.9j
do the review in `status.md` §Audyt.

Resume phrase: `8.9i serwer dedykowany i czat 8.10a`
