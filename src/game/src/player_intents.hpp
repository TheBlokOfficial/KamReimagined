#pragma once

#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstdint>
#include <vector>

namespace kr::game {

    // The local player's unacknowledged intents in issue order, outside the world and its hash.
    class PlayerIntents {
    public:
        // Assigns the next client sequence and keeps the intent pending even if the link is down.
        void send(net::Transport& link, net::PeerId host, std::uint8_t hand, const sim::Command& command) {
            const Sent& sent = m_pending.emplace_back(m_nextSeq++, sim::IssuedCommand{hand, command});
            sendIntent(link, host, sent);
        }

        // Removes an intent after consuming the turn that acknowledges it. Repeated acks are harmless.
        void acknowledge(std::uint32_t clientSeq) {
            std::erase_if(m_pending, [clientSeq](const Sent& sent) { return sent.clientSeq == clientSeq; });
        }

        // Adds the still-pending commands in issue order for presentation.
        void appendPending(std::vector<sim::IssuedCommand>& commands) const {
            for (const Sent& sent : m_pending) {
                commands.push_back(sent.issued);
            }
        }

        // Resends the unreceived suffix before any new intent and reports `ticksRun`, the world's tick
        // count, as a TickDone. Both the received prefix and this suffix stay pending until their turns
        // acknowledge them.
        void resume(net::Transport& link, net::PeerId host, std::uint32_t lastIntentSeq,
                    std::uint64_t ticksRun) const {
            for (const Sent& sent : m_pending) {
                if (lastIntentSeq == net::kNoSeq || sent.clientSeq > lastIntentSeq) {
                    sendIntent(link, host, sent);
                }
            }
            // Turns already buffered when Rejoin was sent may have run while its answer was in flight.
            static_cast<void>(link.send(host, net::encodeMessage(net::TickDone{.ticks = ticksRun})));
        }

    private:
        struct Sent {
            std::uint32_t clientSeq;
            sim::IssuedCommand issued;
        };

        static void sendIntent(net::Transport& link, net::PeerId host, const Sent& sent) {
            static_cast<void>(
                link.send(host, net::encodeMessage(net::Intent{.clientSeq = sent.clientSeq,
                                                               .command = sent.issued.command})));
        }

        std::vector<Sent> m_pending;
        std::uint32_t m_nextSeq = 0;
    };

}
