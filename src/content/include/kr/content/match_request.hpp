#pragma once

#include <kr/data/color.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace kr::content {

    // The generated world of a plain start: fixed, so every plain start shows the same map.
    inline constexpr std::int32_t kDefaultGeneratedEdge = 128;
    inline constexpr std::uint64_t kDefaultGeneratedSeed = 1;

    // What a lobby row holds (KaM Remake's lobby slot): a human player, or a location left empty, open to a
    // joiner or closed. Open and Closed build the same match: the location plays no hand.
    enum class SlotKind : std::uint8_t { Human, Open, Closed };

    // One lobby row: the map location (0-based hand) it takes and its team, 0 = none (free for all), the
    // lobby's teams 1..6 otherwise. Two hands on the same team other than 0 are allies.
    struct MatchSlot {
        SlotKind kind = SlotKind::Open;
        std::uint8_t location = 0;
        std::uint8_t team = 0;
        // The flag colour the player of this row chose; none = the map's own colour of the location.
        std::optional<data::Rgb8> color = std::nullopt;

        friend bool operator==(const MatchSlot&, const MatchSlot&) = default;
    };

    // What a match is built from. Free of simulation types, so the menu can fill one in.
    struct MatchRequest {
        std::filesystem::path mapPath; // a .map file with its mission; empty = a generated world
        // The generated world (no mapPath): its edges in tiles and its terrain seed.
        std::int32_t generatedWidth = kDefaultGeneratedEdge;
        std::int32_t generatedHeight = kDefaultGeneratedEdge;
        std::uint64_t generatedSeed = kDefaultGeneratedSeed;
        // The match seed behind every random stream of the simulation. Required: whoever starts the match
        // draws it or takes it from --seed; the menu leaves it 0 for the shell to fill.
        std::uint64_t seed = 0;
        // The hand the player asked for; none = the first hand a human controls.
        std::optional<std::uint8_t> hand;
        // The flag colour the player chose for that hand; none = the map's own colour.
        std::optional<data::Rgb8> color;
        // The map is a fight-mode one (its .dat has SET_TACTIC); the menu knows it from the catalogue.
        bool fightMode = false;
        // Dynamic fog of war (ADR-0029); false = classic, where an explored tile stays visible.
        bool dynamicFog = false;
        // A lobby start (multiplayer map): the rows in lobby order, at most one per location. Empty = a
        // mission, a single map or a campaign start, where the mission decides the computer hands.
        std::vector<MatchSlot> slots = {};
    };

}
