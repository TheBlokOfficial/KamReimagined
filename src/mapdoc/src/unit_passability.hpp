#pragma once

#include <kr/data/unit_types.hpp>
#include <kr/sim/walk_connect.hpp>

namespace kr::mapdoc {

    [[nodiscard]] inline sim::Passability passabilityOf(data::UnitPassability passability) noexcept {
        switch (passability) {
        case data::UnitPassability::Walk:
            return sim::Passability::Walk;
        case data::UnitPassability::Wolf:
            return sim::Passability::Wolf;
        case data::UnitPassability::Fish:
            return sim::Passability::Fish;
        case data::UnitPassability::Crab:
            return sim::Passability::Crab;
        }
        return sim::Passability::Walk;
    }

}
