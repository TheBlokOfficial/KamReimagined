#pragma once

#include <kr/content/match_request.hpp>
#include <kr/content/original_map.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/player_colors.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::content {

    enum class MissionMode : std::uint8_t { Build, Fight };

    // A match ready to hand to the game session.
    struct MatchSetup {
        sim::World world;
        data::SavedTerrainLook look;
        std::array<data::Rgb8, kMaxPlayers> playerColors{};
        std::uint8_t localHand = 0;
        // The tile the local hand's camera opens on (its mission's CENTER_SCREEN); empty = the map centre.
        std::optional<sim::TilePos> startTile;
        // Every hand's CENTER_SCREEN, by hand; empty = the map centre. What a start snapshot sends to peers.
        std::array<std::optional<sim::TilePos>, kMaxPlayers> startTiles{};
        std::string mapName; // the map file's name without extension; empty for a generated world
        std::string
            mapPath; // the map file as requested (the mission's texts sit beside it); empty when generated
        MissionMode mode = MissionMode::Build;
        // The computer hands of the match, each HandController::Ai in `world`; the local hand never has one.
        MissionAiSetups aiSetups{};
        std::vector<std::string> notes; // what the caller prints to stderr, one line each
    };

    struct AssembleResult {
        std::optional<MatchSetup> setup;
        std::string error; // empty on success

        [[nodiscard]] bool ok() const noexcept { return setup.has_value(); }
    };

    // player_colors.json's colours, for a world without a mission to set them; black past its list.
    [[nodiscard]] std::array<data::Rgb8, kMaxPlayers> defaultPlayerColors(const ImportData& importData);

    // The hand the player commands (ADR-0010 point 5): `requested` when a human controls it, else the first
    // hand a human controls, else 0. A mission's SET_AI_PLAYER hands are Ai; assembleMatch makes a requested
    // one Human first, so only other callers see a refusal. A refused request adds a line to `notes`.
    [[nodiscard]] std::uint8_t chooseLocalHand(const sim::World& world, std::optional<std::uint8_t> requested,
                                               std::vector<std::string>& notes);

    // The world, look, colours and local hand of `request`: the map file with its mission, or a generated
    // world. The same request always gives the same world. Problems the world build finds go to `log`.
    // With slots (a lobby start, KaM Remake's multiplayer rules): only the Human slots' locations and the
    // locations only a computer can take play; the others are laid without their mission block (animals
    // stay). Only those computer-only hands are Ai. Unless the map's .txt blocks team selection (or is coop),
    // the slot teams replace the script's alliances between Human slots, both ways. Default goals follow for
    // every map neither special nor coop, on troops for a fight map. The local hand is `hand` if it is a
    // Human slot, else the first Human slot. A slot off the map's locations, on one a human cannot take, a
    // location in two slots, no Human slot or no map is an error.
    [[nodiscard]] AssembleResult assembleMatch(const MatchRequest& request, const SimData& sim,
                                               const ImportData& importData, core::Logger& log);

}
