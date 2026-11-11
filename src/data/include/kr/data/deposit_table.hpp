#pragma once

#include <kr/data/json.hpp>
#include <kr/data/terrain_kinds.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace kr::data {

    // Resource deposits on the map (assets_src/terrain/deposits.json): stone, coal, iron and gold, each in
    // stages 5 (full) to 1 (last piece). Iron and gold end in an "exhausted" mountain look; stone and coal
    // just become plain ground. One table serves import (original tile id -> deposit), render (deposit ->
    // tile variants) and sim passability (deposit -> flags), so sim keeps a deposit byte and no tile id.
    //
    // File format:
    //   {"deposits": [
    //     {"resource": "stone", "stage": 5, "tiles": [132, 137], "flags": {}},
    //     {"resource": "stone", "stage": 1, "ground": "tkCoastSand", "tiles": [266, 267], "flags": {}},
    //     {"resource": "gold", "exhausted": true, "tiles": [157, 158, 159], "flags": {}}]}
    // `resource` is stone, coal, iron or gold. `stage` is 1..5 and is absent when `exhausted` (iron and gold
    // only) is true. `ground` (optional, a terrain kind name) marks a look chosen by the ground under the
    // tile; an entry without it is the default look. `tiles` lists the interchangeable variants (0-based
    // tile ids); a tile id belongs to one entry. `flags` holds the optional booleans walkable, water, sand,
    // soil and roadable (default false). Every resource has all stages 1..5 with a default entry, and iron
    // and gold have an exhausted entry, so every deposit state has a next one.

    enum class DepositResource : std::uint8_t { Stone, Coal, Iron, Gold };

    struct Deposit {
        DepositResource resource = DepositResource::Stone;
        std::uint8_t stage = 0; // 1..5; 0 when exhausted
        bool exhausted = false;

        friend bool operator==(const Deposit&, const Deposit&) = default;
    };

    // The passability flags of a deposit tile (the KindFlags booleans of sim).
    struct DepositFlags {
        bool walkable = false;
        bool water = false;
        bool sand = false;
        bool soil = false;
        bool roadable = false;

        friend bool operator==(const DepositFlags&, const DepositFlags&) = default;
    };

    struct DepositEntry {
        Deposit deposit;
        std::optional<std::uint8_t> ground; // terrain kind number; nullopt = default look
        std::vector<std::uint16_t> tiles;
        DepositFlags flags;
    };

    struct DepositTable {
        std::vector<DepositEntry> entries; // file order

        // The deposit a tile id shows; nullopt for any other tile.
        [[nodiscard]] std::optional<Deposit> fromTile(std::uint16_t tileId) const noexcept;

        // Variant tile ids of a deposit; the entry of `ground` when there is one, else the default look.
        // Empty when the table has no such deposit.
        [[nodiscard]] std::span<const std::uint16_t>
        tiles(const Deposit& deposit, std::optional<std::uint8_t> ground = std::nullopt) const noexcept;

        // Passability flags of a deposit (all false when the table has no such deposit).
        [[nodiscard]] DepositFlags flags(const Deposit& deposit) const noexcept;
    };

    struct DepositsResult {
        DepositTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // `kinds` resolves the `ground` names.
    [[nodiscard]] DepositsResult parseDeposits(std::string_view json, const TerrainKindTable& kinds);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] DepositsResult readDeposits(const std::filesystem::path& path,
                                              const TerrainKindTable& kinds);

}
