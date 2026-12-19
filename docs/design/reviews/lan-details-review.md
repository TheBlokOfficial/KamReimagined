# Selected LAN details design review

**Approve with fixes** for variant B of [the proposal](../lan-details.md). Two major and two minor findings.
Use a follow-up ADR for the responder exception to ADR-0045 line 18. Passive discovery, join capacity, row
identity and the 81-byte announcement stay intact. The query fits one datagram each way
(20 + 256 + 2 + 12 × 72 = 1142 bytes maximum reply to 1200 bytes). Keep the reply budget and endpoint
checks. A reachable unlocked host makes its public projection available beyond the local subnet.

## Findings

1. **[major]** `docs/design/lan-details.md:46–51,81–84` — Specify the source of the lock decision.
   `src/server/src/lobby_server.cpp:135–144` hardcodes an unlocked beacon even though a remote owner can set
   a password (`src/host/src/lobby_room.cpp:403–408`). Using that flag would publish a locked roster.
   Replace the constant with `state().locked`. Have both responders check the current lobby lock before
   copying any fields. Extend `tests/server/lobby_server_test.cpp:337` with a password change between
   broadcasts. The next reply must be ping-only immediately and the next beacon must advertise the lock.
2. **[major]** `docs/design/lan-details.md:89–96` — Define single-line plain text at the receiving boundary.
   Valid UTF-8 can include pipes and colour tags. The label path ignores the edit markup setting and clips
   horizontally (`src/ui/src/widgets.cpp:1756–1769,785–788`). A player name with a pipe can draw over the
   next row (`src/ui/src/text_layout.cpp:77–95,106–107,127–132`). In the conversion to `GameInfo`, replace
   pipes with spaces and neutralise the opening bracket of colour and reset tags in names and map labels.
   Test the converted strings with both forms. Keep the existing widgets.
3. **[minor]** `docs/design/lan-details.md:90–96` — A joined name can contain invalid bytes.
   `src/net/src/message.cpp:64–72,158–168` limits length only. One such name could prevent the entire
   reply from encoding, losing ping for everyone browsing that room. Project an empty label for an invalid
   field before encoding. Keep strict packet rejection on receive. Test one invalid name beside a valid one.
4. **[minor]** `docs/design/lan-details.md:56–65,102–103` — A single poll can expire and reinsert the same
   endpoint (`src/net/src/beacon.cpp:52–82`). The final key alone cannot invalidate the previous request.
   Check the selected entry's previous last-heard time before polling or expose its removal. Test a reply
   still in flight when an identical beacon returns exactly 6000 ms after the previous announcement.

## Acceptance

**Observable.** Pin the request-to-reply interval, independent Join target, selected roster and team order.
Keep the existing 300, 600 and 1000 ms colour checks (`tests/menu/server_list_test.cpp:56–64`).
The one-second deadline excludes the last band for LAN. Unknown ping still displays zero under the proposal.
**Internal.** The extra ephemeral port avoids game peers. Verify a Windows round trip using the actual
broadcast source, a second simultaneous announcer and a subsequent broadcast. Loopback alone cannot
establish firewall reachability. No implementation or network tests were run for this review.
