#include <kr/sim/unit.hpp>
#include <kr/sim/unit_kind.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>

namespace kr::sim {

    namespace {

        bool hasKind(const World& world, const Unit& unit, data::UnitKind kind) noexcept {
            const auto& types = world.unitDefinitions().types.types;
            const auto index = static_cast<std::size_t>(unit.type);
            return index < types.size() && types[index].kind == kind;
        }

    }

    bool isWarrior(const World& world, const Unit& unit) noexcept {
        return hasKind(world, unit, data::UnitKind::Warrior);
    }

    bool isCitizen(const World& world, const Unit& unit) noexcept {
        return hasKind(world, unit, data::UnitKind::Citizen);
    }

}
