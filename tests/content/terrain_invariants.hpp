#pragma once

#include "scenario_support.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace kr::content::testing {

    // Two properties of every tick that the state hash does not hold, since neither is state:
    //  - the passability cache equals the one a load of the same state builds;
    //  - every changed vertex height or kind, tile overlay, deposit and field lies in that tick's
    //    lastTerrainDirty() and has its mask bit; a tile counts by its top-left vertex.
    // Keeps the first violation of each and reports them in check().
    class TerrainInvariants {
    public:
        // `mirror` is a world built with the same rules as `live`; the passability checks load into it, every
        // `passabilityEvery` ticks. Both must outlive this object.
        TerrainInvariants(const sim::World& live, sim::World& mirror, std::uint32_t passabilityEvery)
            : m_mirror(mirror), m_passabilityEvery(passabilityEvery) {
            snapshot(live, m_before);
        }

        // Call after every tick of `live`.
        void afterTick(const sim::World& live) {
            snapshot(live, m_after);
            const Snapshot& after = m_after;
            const std::int32_t width = live.terrain().width();
            const auto report = [&](const char* what, const std::vector<std::uint8_t>& before,
                                    const std::vector<std::uint8_t>& now, std::int32_t rowLength,
                                    sim::TerrainDirtyMask bit) {
                if (before == now) {
                    return;
                }
                const sim::TerrainDirty& dirty = live.lastTerrainDirty();
                for (std::size_t i = 0; i < now.size() && m_lostReport.empty(); ++i) {
                    if (before[i] == now[i]) {
                        continue;
                    }
                    const auto x = static_cast<std::int32_t>(i % static_cast<std::size_t>(rowLength));
                    const auto y = static_cast<std::int32_t>(i / static_cast<std::size_t>(rowLength));
                    const auto& rect = dirty.rect;
                    if (!sim::hasAny(dirty.mask, bit) || x < rect.x0 || x >= rect.x1 || y < rect.y0 ||
                        y >= rect.y1) {
                        m_lostReport = std::string(what) + " changed unreported at (" + std::to_string(x) +
                                       "," + std::to_string(y) + "), tick " +
                                       std::to_string(live.tickCount());
                    }
                }
            };
            report("height", m_before.heights, after.heights, width + 1, sim::TerrainDirtyMask::Height);
            report("kind", m_before.kinds, after.kinds, width + 1, sim::TerrainDirtyMask::Kind);
            report("overlay", m_before.overlays, after.overlays, width, sim::TerrainDirtyMask::Overlay);
            report("deposit", m_before.deposits, after.deposits, width, sim::TerrainDirtyMask::Deposit);
            report("field", m_before.fields, after.fields, width, sim::TerrainDirtyMask::Field);
            std::swap(m_before, m_after);
            if (live.tickCount() % m_passabilityEvery == 0 && m_stale.empty()) {
                comparePassability(live);
            }
        }

        void check() const {
            CHECK(m_stale == "");
            CHECK(m_lostReport == "");
        }

    private:
        struct Snapshot {
            std::vector<std::uint8_t> heights;
            std::vector<std::uint8_t> kinds;
            std::vector<std::uint8_t> overlays;
            std::vector<std::uint8_t> deposits;
            std::vector<std::uint8_t> fields; // per tile: 0 none, else from the kind and the stubble flag
        };

        // Fills `out` in place from plain pointer ranges: this runs every tick, and copying through span
        // iterators into new vectors in an unoptimised build slows a long run noticeably.
        static void snapshot(const sim::World& world, Snapshot& out) {
            const sim::Terrain& terrain = world.terrain();
            const auto copy = [](std::vector<std::uint8_t>& to, std::span<const std::uint8_t> from) {
                to.assign(from.data(), from.data() + from.size());
            };
            copy(out.heights, terrain.heights());
            copy(out.kinds, terrain.kinds());
            copy(out.overlays, terrain.overlays());
            copy(out.deposits, terrain.deposits());
            out.fields.assign(terrain.overlays().size(), 0);
            for (const sim::FieldEntry& field : world.fields()) {
                out.fields[field.tile] =
                    static_cast<std::uint8_t>(1 + 2 * static_cast<int>(field.kind) + (field.stubble ? 1 : 0));
            }
        }

        void comparePassability(const sim::World& live) {
            REQUIRE(sim::loadWorld(sim::saveWorld(live), m_mirror) == core::ReadError::None);
            const sim::PassabilityCache& now = live.passability();
            const sim::PassabilityCache& rebuilt = m_mirror.passability();
            for (std::int32_t y = 0; y < now.height(); ++y) {
                for (std::int32_t x = 0; x < now.width(); ++x) {
                    bool same = now.flagsAt(x, y) == rebuilt.flagsAt(x, y);
                    for (std::size_t p = 0; p < sim::kPassabilityCount; ++p) {
                        const auto passability = static_cast<sim::Passability>(p);
                        same = same && now.walkConnectAt(x, y, passability) ==
                                           rebuilt.walkConnectAt(x, y, passability);
                    }
                    for (const std::int32_t dx : {-1, 1}) {
                        if (x + dx >= 0 && x + dx < now.width() && y + 1 < now.height()) {
                            same = same && now.canStepDiagonal({x, y}, {x + dx, y + 1}) ==
                                               rebuilt.canStepDiagonal({x, y}, {x + dx, y + 1});
                        }
                    }
                    if (!same) {
                        m_stale = "stale passability at (" + std::to_string(x) + "," + std::to_string(y) +
                                  "), tick " + std::to_string(live.tickCount());
                        return;
                    }
                }
            }
        }

        sim::World& m_mirror;
        std::uint32_t m_passabilityEvery;
        Snapshot m_before;
        Snapshot m_after; // the buffers of the next tick
        std::string m_lostReport;
        std::string m_stale;
    };

}
