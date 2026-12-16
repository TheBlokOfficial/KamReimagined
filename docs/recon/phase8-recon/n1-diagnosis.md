# N1: join by IPv4 address fails (diagnosis at 96c49d53)

## Symptom

Two instances on one PC. The host creates a server (local or internet) on a port. The guest uses "find server by IP"
with the PC's IPv4 or 127.0.0.1, the same port, and gets "connection failed". The host side is fine.

## Cause

`EnetTransport::connect` converts an IPv4 literal with `enet_address_set_host_ip`. In this ENet build
(`ENET_FEATURE_ADDRESS_MAPPING` is not defined, the dual-stack mode is on) that macro resolves to
`enet_address_set_host_ip_old`, which copies the four octets into the first four bytes of the IPv6 address
(`7f00:0001::`) instead of building `::ffff:127.0.0.1`. The call returns success, so the hostname fallback is never
tried, and the guest sends its handshake to an address nobody owns. No answer arrives, and the join gives up after
`kJoinTimeoutMs` (8 s). The comment at `enet_transport.cpp:147` ("comes back as an IPv4-mapped IPv6 address")
is wrong for this build. Hostnames (`localhost`) and IPv6 literals go through other calls and work.

## Evidence

- `src/net/src/enet_transport.cpp:149`: `enet_address_set_host_ip` is tried first, its non-zero return is the only
  trigger for the fallback.
- `build/debug/_deps/enet-src/include/enet.h:1011-1021`: without `ENET_FEATURE_ADDRESS_MAPPING` the macro is the
  `_old` function; nothing in the repo defines it (grep).
- `enet.h:6259-6281` (Windows, dual-stack): `memcpy(&address->host, vals, sizeof(enet_uint32))`, no `0xffff` prefix.
  `enet_address_set_host_old` (`enet.h:6283-6298`) does build the mapped form.
- Reproduction `tests/net/enet_ipv4_join_test.cpp` (host `listen(..., loopbackOnly=false)`, as the shell does in
  `shell.cpp:750`, OS-chosen port, guest connects in the same process): `127.0.0.1` fails; the machine's LAN IPv4
  (`192.168.0.67`, via `KR_TEST_LAN_IPV4`) fails. The same host reached via `::1` and via `::ffff:127.0.0.1` connects
  (checked in a temporary variant), so the host binding and the handshake are fine; only the guest's address is wrong.
  The test is tagged `[!shouldfail]` (and `[slow]`, so it is not in the quick suite); it turns red once the bug is
  fixed, then the tag is removed.
- Ruled out: the host binds `ENET_HOST_ANY` (dual-stack, `V6ONLY=0`) on the typed port for both "local" and
  "internet" (`shell.cpp:750`, `enet_transport.cpp:123`; the flag `HostRequest::internet` is not used for binding).
  Both port fields default to 56789 (`server_windows.cpp:80,93`, `server_port.hpp:10`), so a mismatch comes only
  from typing; the "room" field is only a room id. The owner also tried the same port, which fits this cause.
- Existing transport tests use only `::1` with `loopbackOnly=true`, which is why this was not caught.

## Text of the message

The failure is the join timeout (`join_flow.cpp:71`, `JoinFailure::TimedOut`, text 751 "Przekroczono limit czasu
połączenia"), shown through `showJoinFailure` into text 351 ("Połączenie nie powiodło się: %s"). The owner's wording
"brak połączenia sieciowego" is `kTextNoNetwork` (10012), the fallback used at `server_list_page.cpp:272` when text 351 is
absent from the loaded texts; that fallback has no `%s`, so the reason is lost. Not verified which of the two the
running build showed; either way the trigger is the timeout.

## Proposed fix

In `EnetTransport::connect` do not trust `enet_address_set_host_ip` for IPv4: resolve with `enet_address_set_host`
(its `_old` form uses `gethostbyname`, which accepts dotted literals and builds the mapped address), or map the
literal itself (`inet_pton(AF_INET)` then set bytes 10-11 to `0xff`, 12-15 to the octets); correct the comment; keep
the IPv6 literal path. Then remove `[!shouldfail]` from the new test. This removes the cause because the guest then
addresses `::ffff:a.b.c.d`, the form the dual-stack socket sends to as IPv4.

## What the owner's details would change

The port and firewall details do not matter for this cause: it fails on 127.0.0.1 too, before any packet leaves
the machine for a reachable address. After the fix, a remaining failure on the LAN address but not on 127.0.0.1
would point to the Windows firewall (inbound UDP for the game exe on the private profile) or to a second
network profile; a failure only with the internet option would be router port forwarding (UDP), not this bug.
Workaround until then: join by `localhost` or by the PC's name.
