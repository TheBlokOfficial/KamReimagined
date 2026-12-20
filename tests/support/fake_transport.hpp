#pragma once

#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace kr::testing {

    // A transport the test feeds by hand; it records what was sent and every disconnect.
    class FakeTransport final : public net::Transport {
    public:
        bool send(net::PeerId to, std::vector<std::byte> bytes, net::Lane) override {
            const auto decoded = net::decodeMessage(bytes);
            REQUIRE(decoded.has_value());
            sent.emplace_back(to, *decoded);
            return true;
        }
        std::vector<net::Received> poll() override { return std::exchange(queued, {}); }
        void disconnect(net::PeerId to, std::uint32_t data) override { disconnected.emplace_back(to, data); }
        void setPeerTimeout(net::PeerId to, std::uint32_t minimumMs, std::uint32_t maximumMs) override {
            timeouts.emplace_back(to, minimumMs, maximumMs);
        }
        std::uint32_t roundTripMs(net::PeerId) const override { return 0; }

        void feed(net::PeerId from, net::ReceivedKind kind, std::vector<std::byte> bytes = {},
                  net::DisconnectReason reason = net::DisconnectReason::Closed, std::uint8_t version = 0) {
            queued.push_back({.from = from,
                              .bytes = std::move(bytes),
                              .kind = kind,
                              .reason = reason,
                              .remoteVersion = version});
        }
        void feedMessage(net::PeerId from, const net::Message& message) {
            feed(from, net::ReceivedKind::Data, net::encodeMessage(message));
        }

        template <class T> [[nodiscard]] std::vector<T> sentOf() const {
            std::vector<T> result;
            for (const auto& [to, message] : sent) {
                if (const auto* found = std::get_if<T>(&message)) {
                    result.push_back(*found);
                }
            }
            return result;
        }

        std::vector<net::Received> queued;
        std::vector<std::pair<net::PeerId, net::Message>> sent;
        std::vector<std::pair<net::PeerId, std::uint32_t>> disconnected;
        std::vector<std::tuple<net::PeerId, std::uint32_t, std::uint32_t>> timeouts;
    };

}
