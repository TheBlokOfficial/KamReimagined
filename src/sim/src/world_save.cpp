#include <kr/core/archive.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/projectile.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>

namespace kr::sim {

    std::vector<std::byte> saveWorld(const World& world) {
        core::BinaryWriter writer;
        writer.writeHeader(kWorldSaveMagic, kWorldSaveVersion);
        core::SaveArchive archive(writer);
        World::visit(archive, world);
        return writer.takeBuffer();
    }

    core::ReadError loadWorld(std::span<const std::byte> bytes, World& world) {
        core::BinaryReader reader(bytes);
        // readHeader() accepts every version up to the given one; older ones have no loader yet.
        if (reader.readHeader(kWorldSaveMagic, kWorldSaveVersion) != kWorldSaveVersion) {
            reader.fail(core::ReadError::UnsupportedVersion);
            return reader.error();
        }
        // World::visit commits as soon as the world itself loads; trailing bytes are found only after that,
        // so it loads into a world that keeps `world`'s definitions (and none of its terrain or pools).
        World loaded(Terrain(1, 1), world.seed(), world.houseTypes(), world.unitDefinitions(),
                     world.passabilityRules(), world.treeRules(), world.houseEconomy(), world.fieldStages(),
                     world.wares(), world.marketRatios(), world.wareDistribution());
        core::LoadArchive archive(reader);
        World::visit(archive, loaded);
        if (reader.ok() && reader.remaining() != 0) {
            reader.fail(core::ReadError::InvalidValue);
        }
        if (reader.ok()) {
            world = std::move(loaded);
        }
        return reader.error();
    }

    namespace {

        template <std::size_t I, class Variant>
        void visitAlternative(core::SchemaArchive& archive, Variant Unit::* member) {
            using Alternative = std::variant_alternative_t<I, Variant>;
            // An alternative with an empty visit names itself, so that reordering those changes the layout.
            if constexpr (requires { Alternative::kSchemaName; }) {
                archive.marker(Alternative::kSchemaName);
            }
            Unit unit;
            (unit.*member).template emplace<I>();
            Unit::visit(archive, std::as_const(unit));
        }

        template <class Variant, std::size_t... I>
        void visitAlternatives(core::SchemaArchive& archive, Variant Unit::* member,
                               std::index_sequence<I...> /*all*/) {
            (visitAlternative<I>(archive, member), ...);
        }

    }

    std::uint64_t worldSchemaFingerprint(const World& world) {
        core::StateHasher hasher;
        core::SchemaArchive archive(hasher);
        World::visit(archive, world);
        // What `world` holds of the unit action and task alternatives, free slots and the like depends on
        // how far the simulation ran, so the layout of those is fingerprinted from fixed states instead.
        visitAlternatives(archive, &Unit::action,
                          std::make_index_sequence<std::variant_size_v<UnitAction>>{});
        visitAlternatives(archive, &Unit::task, std::make_index_sequence<std::variant_size_v<UnitTask>>{});
        Pool<Unit> units(2);
        const EntityId<Unit> freed = units.create(Unit{});
        static_cast<void>(units.create(Unit{}));
        static_cast<void>(units.kill(freed));
        units.sweep();
        Pool<Unit>::visit(archive, std::as_const(units));
        Pool<Projectile> shots(1);
        static_cast<void>(shots.create(Projectile{}));
        Pool<Projectile>::visit(archive, std::as_const(shots));
        return archive.fingerprint();
    }

}
