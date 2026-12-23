#pragma once

#include <kr/data/deposit_table.hpp>
#include <kr/sim/terrain_kind.hpp>

// Which terrain kinds carry which ore. A tile holds a deposit only when all four of its corners are of the
// deposit's ground.
namespace kr::mapdoc {

    // Whether ground of `kind` is where ore of `resource` lies.
    [[nodiscard]] inline bool isGroundOf(sim::TerrainKind kind, data::DepositResource resource) noexcept {
        switch (resource) {
        case data::DepositResource::Stone:
            return kind == sim::TerrainKind::Stone;
        case data::DepositResource::Coal:
            return kind == sim::TerrainKind::Coal;
        case data::DepositResource::Iron:
            return kind == sim::TerrainKind::Iron || kind == sim::TerrainKind::IronMount;
        case data::DepositResource::Gold:
            return kind == sim::TerrainKind::Gold || kind == sim::TerrainKind::GoldMount;
        }
        return false;
    }

    // Whether painting the kind lays ore to mine; the bare gold and iron mountain kinds hold none.
    [[nodiscard]] inline bool isOre(sim::TerrainKind kind) noexcept {
        return kind == sim::TerrainKind::Stone || kind == sim::TerrainKind::Coal ||
               kind == sim::TerrainKind::Iron || kind == sim::TerrainKind::Gold;
    }

    // The resource of the deposits that lie on `kind`; Stone for a kind that carries no ore.
    [[nodiscard]] inline data::DepositResource resourceOf(sim::TerrainKind kind) noexcept {
        switch (kind) {
        case sim::TerrainKind::Coal:
            return data::DepositResource::Coal;
        case sim::TerrainKind::Iron:
        case sim::TerrainKind::IronMount:
            return data::DepositResource::Iron;
        case sim::TerrainKind::Gold:
        case sim::TerrainKind::GoldMount:
            return data::DepositResource::Gold;
        default:
            return data::DepositResource::Stone;
        }
    }

}
