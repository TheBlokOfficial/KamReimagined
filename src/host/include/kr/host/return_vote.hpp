#pragma once

#include <kr/net/message.hpp>
#include <kr/sim/command.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::host {

    // How long, in milliseconds, a return vote stays open after its latest yes vote.
    inline constexpr std::uint64_t kReturnVoteWindowMs = 60000;

    // The count of the vote to end the match and return to the lobby (docs/design/mp-save-lobby.md). It keeps
    // no clock and knows no peers: the caller passes the wall time and the electorate, the hands that may
    // vote now, on every call. A vote passes when more than half of the electorate said yes; only yes votes
    // of hands still in the electorate count. Not simulation state.
    class ReturnVote {
    public:
        // Counts the yes vote of `hand`. Ignored (nullopt) when `hand` is not in `electorate` or voted
        // already in this vote. Otherwise the deadline moves to `nowMs` + kReturnVoteWindowMs and the result
        // is Passed, ending the vote, or Open with the votes still needed.
        std::optional<net::VoteState> cast(std::uint8_t hand, std::span<const std::uint8_t> electorate,
                                           std::uint64_t nowMs);

        // The electorate changed (a hand dropped, went away or returned): recounts over the new one without
        // moving the deadline, so it needs no clock. A yes of a hand outside the electorate stays recorded
        // but does not count until that hand is back. Passes the vote when the yes votes of the members now
        // suffice (hand kNoHand in the result); nullopt otherwise.
        std::optional<net::VoteState> recount(std::span<const std::uint8_t> electorate);

        // Fails and clears a vote whose deadline has passed (`nowMs` at or after it); nullopt otherwise.
        std::optional<net::VoteState> update(std::uint64_t nowMs);

        // True while a vote is open.
        [[nodiscard]] bool open() const noexcept { return !m_votes.empty(); }

    private:
        // The votes of hands in `electorate` and the votes still needed.
        [[nodiscard]] std::size_t needMore(std::span<const std::uint8_t> electorate) const noexcept;

        std::vector<std::uint8_t> m_votes; // hands that voted yes, in the order cast
        std::uint64_t m_deadlineMs = 0;
        std::uint8_t m_needMore = 0; // as of the last cast or recount
    };

}
