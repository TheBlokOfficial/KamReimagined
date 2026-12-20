#include <kr/host/return_vote.hpp>

#include <algorithm>

namespace kr::host {

    namespace {

        bool contains(std::span<const std::uint8_t> hands, std::uint8_t hand) {
            return std::ranges::find(hands, hand) != hands.end();
        }

    }

    std::size_t ReturnVote::needMore(std::span<const std::uint8_t> electorate) const noexcept {
        const std::size_t needed = electorate.size() / 2 + 1;
        const auto yes = static_cast<std::size_t>(
            std::ranges::count_if(m_votes, [&](std::uint8_t hand) { return contains(electorate, hand); }));
        return needed > yes ? needed - yes : 0;
    }

    std::optional<net::VoteState>
    ReturnVote::cast(std::uint8_t hand, std::span<const std::uint8_t> electorate, std::uint64_t nowMs) {
        if (!contains(electorate, hand) || std::ranges::find(m_votes, hand) != m_votes.end()) {
            return std::nullopt;
        }
        m_votes.push_back(hand);
        m_deadlineMs = nowMs + kReturnVoteWindowMs;
        m_needMore = static_cast<std::uint8_t>(needMore(electorate));
        const net::VoteState state{.hand = hand,
                                   .needMore = m_needMore,
                                   .outcome =
                                       m_needMore == 0 ? net::VoteOutcome::Passed : net::VoteOutcome::Open};
        if (m_needMore == 0) {
            m_votes.clear();
        }
        return state;
    }

    std::optional<net::VoteState> ReturnVote::recount(std::span<const std::uint8_t> electorate) {
        if (m_votes.empty()) {
            return std::nullopt;
        }
        m_needMore = static_cast<std::uint8_t>(needMore(electorate));
        if (m_needMore != 0) {
            return std::nullopt;
        }
        m_votes.clear();
        return net::VoteState{.hand = sim::kNoHand, .needMore = 0, .outcome = net::VoteOutcome::Passed};
    }

    std::optional<net::VoteState> ReturnVote::update(std::uint64_t nowMs) {
        if (m_votes.empty() || nowMs < m_deadlineMs) {
            return std::nullopt;
        }
        m_votes.clear();
        return net::VoteState{
            .hand = sim::kNoHand, .needMore = m_needMore, .outcome = net::VoteOutcome::Failed};
    }

}
