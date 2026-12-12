#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::net {

    // Names a remote endpoint to a Transport. The meaning of the value belongs to the transport's owner (the
    // host maps it to a player slot).
    using PeerId = std::uint32_t;

    struct Received {
        PeerId from = 0;
        std::vector<std::byte> bytes;
    };

    // Moves encoded messages between peers. Bytes, not objects, so the message codec runs the same way in
    // solo play over loopback as it will over a network. Delivery is reliable and in order per peer pair.
    // Not thread-safe; one thread drives an endpoint.
    class Transport {
    public:
        virtual ~Transport() = default;

        // Queues `bytes` for `to`. Returns false, sending nothing, when `to` is not reachable from here.
        virtual bool send(PeerId to, std::vector<std::byte> bytes) = 0;

        // Takes every message that arrived since the last call, in arrival order.
        [[nodiscard]] virtual std::vector<Received> poll() = 0;
    };

}
