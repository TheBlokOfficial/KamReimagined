#pragma once

#include <kr/data/color.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>

namespace kr::content {

    // The generated world of a plain start: fixed, so every plain start shows the same map.
    inline constexpr std::int32_t kDefaultGeneratedEdge = 128;
    inline constexpr std::uint64_t kDefaultGeneratedSeed = 1;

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
    };

}
