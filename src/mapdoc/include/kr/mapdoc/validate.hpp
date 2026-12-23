#pragma once

#include <kr/content/map_document.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace kr::mapdoc {

    // What can be wrong with a map, in the order checkMap() lists it. NoHumanPlayer is an error, under
    // which the map cannot be played; the rest are warnings.
    enum class ProblemKind : std::uint8_t {
        NoHumanPlayer, // no location a human may take
        NoStart,       // a location a human may take has no start
        NothingOwned,  // such a location owns no house, unit or group
        CutOff,        // no house or man of the player can walk to those of any other player
        House, // a house on ground nobody can walk over or with water, lava or abyss, a mine off its ore
        Road,  // a road where nobody can walk
        Field, // a corn or wine field off soil
        Tree,  // a tree on water, lava or abyss
        Unit   // a unit or group member where its kind cannot go
    };

    [[nodiscard]] constexpr bool isError(ProblemKind kind) noexcept {
        return kind == ProblemKind::NoHumanPlayer;
    }

    struct Problem {
        ProblemKind kind = ProblemKind::NoHumanPlayer;
        std::optional<std::uint8_t> player{}; // whom it is about, where it is about one
        std::optional<sim::TilePos> tile{};   // where to look, where it has a place
        // Road, Field, Tree and Unit: the tiles of one connected patch (8 neighbours); else 1.
        std::int32_t count = 1;

        friend bool operator==(const Problem&, const Problem&) = default;
    };

    // Every problem of `document`, errors first. `display` must show this document and be settled: its
    // passability decides where units stand and who can walk to whom. Linear in the map's tiles and
    // entities.
    [[nodiscard]] std::vector<Problem> checkMap(const content::MapDocument& document,
                                                const sim::World& display);

}
