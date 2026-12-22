#include "archive_helpers.hpp"

#include <kr/sim/pool.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using kr::core::BinaryWriter;
using kr::core::ReadError;
using kr::sim::EntityId;
using kr::sim::Pool;
using kr::sim::SlotState;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    struct Unit {
        Unit() = default;
        explicit Unit(std::int32_t hitPoints) : hp(hitPoints) {}

        std::int32_t hp = 0;
        EntityId<Unit> target;

        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.hp);
            EntityId<Unit>::visit(ar, self.target);
        }
    };

    using UnitPool = Pool<Unit>;
    using UnitId = EntityId<Unit>;

    std::vector<std::uint32_t> slotsOf(const UnitPool& pool, bool aliveOnly) {
        std::vector<std::uint32_t> slots;
        const auto collect = [&slots](UnitId id, const Unit&) { slots.push_back(id.slot); };
        if (aliveOnly) {
            pool.forEachAlive(collect);
        } else {
            pool.forEach(collect);
        }
        return slots;
    }

    // Slots 0..4 created, 1 and 3 freed (3 last, so it is reused first), 4 dying.
    UnitPool poolWithHoles(std::vector<UnitId>& ids) {
        UnitPool pool(16);
        for (std::int32_t hp = 10; hp < 15; ++hp) {
            ids.push_back(pool.create(Unit{hp}));
        }
        pool.get(ids[0])->target = ids[2];
        pool.kill(ids[1]);
        pool.kill(ids[3]);
        pool.sweep();
        pool.kill(ids[4]);
        return pool;
    }

    // A hand-written pool stream: `slots` as (generation, state, hp) with an empty target, then the
    // free-list.
    struct RawSlot {
        std::uint32_t generation;
        std::uint8_t state;
        std::int32_t hp;
    };
    std::vector<std::byte> rawPool(const std::vector<RawSlot>& slots,
                                   const std::vector<std::uint32_t>& freeList) {
        BinaryWriter writer;
        writer.writeMarker("pool");
        writer.writeU32(static_cast<std::uint32_t>(slots.size()));
        for (const RawSlot& slot : slots) {
            writer.writeU32(slot.generation);
            writer.writeU8(slot.state);
            if (slot.state != 0) {
                writer.writeI32(slot.hp);
                writer.writeU32(0);
                writer.writeU32(0);
            }
        }
        writer.writeU32(static_cast<std::uint32_t>(freeList.size()));
        for (const std::uint32_t index : freeList) {
            writer.writeU32(index);
        }
        return writer.takeBuffer();
    }

}

TEST_CASE("EntityId{} is empty and ids compare by slot and generation", "[sim][pool]") {
    CHECK(UnitId{}.empty());
    CHECK_FALSE((UnitId{0, 1}).empty());
    CHECK(UnitId{2, 3} == UnitId{2, 3});
    CHECK(UnitId{2, 3} != UnitId{2, 4});
    CHECK(UnitId{2, 3} != UnitId{1, 3});
}

TEST_CASE("EntityId load accepts only one encoding of the empty id", "[sim][pool][archive]") {
    const auto rawId = [](std::uint32_t slot, std::uint32_t generation) {
        BinaryWriter writer;
        writer.writeU32(slot);
        writer.writeU32(generation);
        return writer.takeBuffer();
    };
    UnitId id{3, 4};
    CHECK(loadState(rawId(0, 0), id) == ReadError::None);
    CHECK(id.empty());
    CHECK(loadState(rawId(5, 0), id) == ReadError::InvalidValue);
    CHECK(loadState(rawId(5, 7), id) == ReadError::None);
    CHECK(id == UnitId{5, 7});
}

TEST_CASE("Pool creates slots in order and resolves ids", "[sim][pool]") {
    UnitPool pool(8);
    const UnitId a = pool.create(Unit{1});
    const UnitId b = pool.create(Unit{2});
    CHECK(a == UnitId{0, 1});
    CHECK(b == UnitId{1, 1});
    CHECK(pool.get(b)->hp == 2);
    CHECK(pool.isAlive(a));
    CHECK(pool.size() == 2);
    CHECK(pool.get(UnitId{}) == nullptr);
    CHECK(pool.get(UnitId{5, 1}) == nullptr);
}

TEST_CASE("Dying entities resolve through get but are not alive", "[sim][pool]") {
    UnitPool pool(8);
    const UnitId a = pool.create(Unit{7});
    CHECK(pool.kill(a));
    CHECK_FALSE(pool.kill(a));
    REQUIRE(pool.get(a) != nullptr);
    CHECK(pool.get(a)->hp == 7);
    CHECK_FALSE(pool.isAlive(a));
    CHECK(pool.size() == 0);

    pool.sweep();
    CHECK(pool.get(a) == nullptr);
    CHECK(pool.slotCount() == 1);
}

TEST_CASE("Freed slots are reused LIFO with a new generation", "[sim][pool]") {
    std::vector<UnitId> ids;
    UnitPool pool = poolWithHoles(ids);
    CHECK(slotsOf(pool, false) == std::vector<std::uint32_t>{0, 2, 4});
    CHECK(slotsOf(pool, true) == std::vector<std::uint32_t>{0, 2});
    CHECK(pool.size() == 2);

    const UnitId first = pool.create(Unit{20});
    const UnitId second = pool.create(Unit{21});
    CHECK(first == UnitId{3, 2});
    CHECK(second == UnitId{1, 2});
    // The old id of a reused slot no longer resolves; the new one does.
    CHECK(pool.get(ids[3]) == nullptr);
    CHECK_FALSE(pool.isAlive(ids[3]));
    CHECK_FALSE(pool.kill(ids[3]));
    CHECK(pool.get(first)->hp == 20);

    pool.sweep(); // frees slot 4, which is the next one handed out
    CHECK(pool.create(Unit{22}) == UnitId{4, 2});
    CHECK(pool.create(Unit{23}) == UnitId{5, 1});
}

TEST_CASE("Pool erase frees one living slot and leaves dying ones", "[sim][pool]") {
    UnitPool pool(8);
    const UnitId a = pool.create(Unit{1});
    const UnitId b = pool.create(Unit{2});
    CHECK(pool.kill(b));
    CHECK_FALSE(pool.erase(b));
    CHECK(pool.erase(a));
    CHECK_FALSE(pool.erase(a));
    CHECK(pool.get(a) == nullptr);
    CHECK(pool.get(b) != nullptr);
    CHECK(pool.size() == 0);
    CHECK(pool.create(Unit{3}) == UnitId{0, 2});
}

TEST_CASE("Pool stops creating at its slot limit", "[sim][pool]") {
    UnitPool pool(2);
    pool.create(Unit{1});
    const UnitId b = pool.create(Unit{2});
    CHECK(pool.create(Unit{3}).empty());
    pool.kill(b);
    CHECK(pool.create(Unit{3}).empty()); // a dying slot is not free yet
    pool.sweep();
    CHECK(pool.create(Unit{3}) == UnitId{1, 2});
}

TEST_CASE("Pool save, load and save give the same bytes and hash", "[sim][pool][archive]") {
    std::vector<UnitId> ids;
    const UnitPool original = poolWithHoles(ids);
    const auto bytes = saveState(original);

    UnitPool loaded(16);
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(saveState(loaded) == bytes);
    CHECK(hashOfState(loaded) == hashOfState(original));
    CHECK(loaded.size() == 2);
    CHECK(loaded.get(ids[0])->target == ids[2]);
    CHECK(loaded.get(ids[4]) != nullptr);
    CHECK_FALSE(loaded.isAlive(ids[4]));

    // Holes and the free-list order survive: reuse continues exactly as in the original.
    UnitPool continued = original;
    CHECK(loaded.create({}) == continued.create({}));
    CHECK(loaded.create({}) == continued.create({}));
}

TEST_CASE("Pool hash follows the state", "[sim][pool][archive]") {
    UnitPool a(8);
    UnitPool b(8);
    a.create(Unit{1});
    b.create(Unit{1});
    CHECK(hashOfState(a) == hashOfState(b));
    b.get(UnitId{0, 1})->hp = 2;
    CHECK(hashOfState(a) != hashOfState(b));
}

TEST_CASE("Pool load rejects corrupt streams and keeps the pool unchanged", "[sim][pool][archive]") {
    UnitPool pool(4);
    const UnitId kept = pool.create(Unit{99});
    const auto reject = [&pool](const std::vector<std::byte>& bytes) { return loadState(bytes, pool); };

    // Baseline: the raw format is the real one.
    {
        UnitPool scratch(4);
        CHECK(loadState(rawPool({{1, 1, 5}, {2, 0, 0}}, {1}), scratch) == ReadError::None);
    }
    SECTION("unknown slot state") {
        CHECK(reject(rawPool({{1, 3, 5}}, {})) == ReadError::InvalidValue);
    }
    SECTION("generation 0") {
        CHECK(reject(rawPool({{0, 1, 5}}, {})) == ReadError::InvalidValue);
    }
    SECTION("free-list names a live slot") {
        CHECK(reject(rawPool({{1, 1, 5}, {2, 0, 0}}, {0})) == ReadError::InvalidValue);
    }
    SECTION("free-list repeats a slot") {
        CHECK(reject(rawPool({{2, 0, 0}, {2, 0, 0}}, {1, 1})) == ReadError::InvalidValue);
    }
    SECTION("free-list misses a free slot") {
        CHECK(reject(rawPool({{1, 1, 5}, {2, 0, 0}}, {})) == ReadError::InvalidValue);
    }
    SECTION("free-list index out of range") {
        CHECK(reject(rawPool({{2, 0, 0}}, {1})) == ReadError::InvalidValue);
    }
    SECTION("more slots than the limit") {
        CHECK(reject(rawPool({{1, 1, 1}, {1, 1, 2}, {1, 1, 3}, {1, 1, 4}, {1, 1, 5}}, {})) ==
              ReadError::InvalidValue);
    }
    SECTION("truncated stream") {
        auto bytes = rawPool({{1, 1, 5}, {2, 0, 0}}, {1});
        bytes.pop_back();
        CHECK(reject(bytes) == ReadError::Underflow);
    }
    SECTION("wrong marker") {
        auto bytes = rawPool({}, {});
        bytes[4] = std::byte{'P'};
        CHECK(reject(bytes) == ReadError::MarkerMismatch);
    }
    CHECK(pool.size() == 1);
    CHECK(pool.get(kept)->hp == 99);
}
