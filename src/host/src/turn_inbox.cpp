#include <kr/host/turn_inbox.hpp>

#include <utility>
#include <variant>

namespace kr::host {

    bool TurnInbox::push(net::TurnBundle bundle) {
        if (bundle.key < m_nextKey) {
            return false;
        }
        const std::uint64_t key = bundle.key;
        return m_kept.try_emplace(key, std::move(bundle)).second;
    }

    std::size_t TurnInbox::receive(net::Transport& transport) {
        std::size_t dropped = 0;
        for (const net::Received& received : transport.poll()) {
            std::optional<net::Message> message = net::decodeMessage(received.bytes);
            auto* bundle = message ? std::get_if<net::TurnBundle>(&*message) : nullptr;
            if (bundle == nullptr || !push(std::move(*bundle))) {
                ++dropped;
            }
        }
        return dropped;
    }

    bool TurnInbox::ready(std::uint64_t tick) const {
        return tick < m_nextKey || (tick == m_nextKey && m_kept.contains(tick));
    }

    std::optional<net::TurnBundle> TurnInbox::take(std::uint64_t tick) {
        if (tick != m_nextKey) {
            return std::nullopt;
        }
        auto found = m_kept.find(tick);
        if (found == m_kept.end()) {
            return std::nullopt;
        }
        net::TurnBundle bundle = std::move(found->second);
        m_kept.erase(found);
        ++m_nextKey;
        return bundle;
    }

}
