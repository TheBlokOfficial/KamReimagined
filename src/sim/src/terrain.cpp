#include <kr/core/archive.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <utility>

namespace kr::sim {

    namespace {

        std::int32_t clampEdge(std::int32_t edge) noexcept {
            assert(edge >= 1 && edge <= Terrain::kMaxEdge && "Terrain: map edge out of range");
            return std::clamp(edge, std::int32_t{1}, Terrain::kMaxEdge);
        }

    }

    Terrain::Terrain(std::int32_t width, std::int32_t height)
        : m_width(clampEdge(width)), m_height(clampEdge(height)),
          m_heights(static_cast<std::size_t>(vertexWidth()) * static_cast<std::size_t>(vertexHeight()), 0),
          m_kinds(m_heights.size(), static_cast<std::uint8_t>(TerrainKind::Grass)),
          m_objects(static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height), kNoObject),
          m_overlays(m_objects.size(), static_cast<std::uint8_t>(TileOverlay::None)),
          m_locks(m_objects.size(), static_cast<std::uint8_t>(TileLock::None)),
          m_tileBases(m_objects.size(), kTileBaseNone), m_mineSites(m_objects.size(), 0),
          m_deposits(m_objects.size(), kDepositNone) {
    }

    void Terrain::setVertexHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept {
        static_assert(kMaxHeight == 255, "every uint8 height must be in range");
        m_heights[vertexIndex(x, y)] = height;
    }

    void Terrain::setVertexKind(std::int32_t x, std::int32_t y, TerrainKind kind) noexcept {
        const auto value = static_cast<std::uint8_t>(kind);
        if (m_kinds[vertexIndex(x, y)] == value) {
            return;
        }
        m_kinds[vertexIndex(x, y)] = value;
        // The override describes the original tile, whose corners no longer match (ADR-0004 point 8).
        for (std::int32_t ty = y - 1; ty <= y; ++ty) {
            for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                if (containsTile(tx, ty)) {
                    m_tileBases[tileIndex(tx, ty)] = kTileBaseNone;
                    m_mineSites[tileIndex(tx, ty)] = 0;
                }
            }
        }
    }

    void Terrain::setTileObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept {
        m_objects[tileIndex(x, y)] = object;
    }

    void Terrain::setTileOverlay(std::int32_t x, std::int32_t y, TileOverlay overlay) noexcept {
        const auto value = static_cast<std::uint8_t>(overlay);
        assert(value <= kTileOverlayMax && "Terrain: unknown tile overlay");
        m_overlays[tileIndex(x, y)] =
            value <= kTileOverlayMax ? value : static_cast<std::uint8_t>(TileOverlay::None);
    }

    void Terrain::setTileLock(std::int32_t x, std::int32_t y, TileLock lock) noexcept {
        const auto value = static_cast<std::uint8_t>(lock);
        assert(value <= kTileLockMax && "Terrain: unknown tile lock");
        m_locks[tileIndex(x, y)] = value <= kTileLockMax ? value : static_cast<std::uint8_t>(TileLock::None);
    }

    void Terrain::setTileBase(std::int32_t x, std::int32_t y, std::uint8_t base) noexcept {
        assert(isValidTileBase(base) && "Terrain: invalid tile base override");
        m_tileBases[tileIndex(x, y)] = isValidTileBase(base) ? base : kTileBaseNone;
    }

    void Terrain::setMineSite(std::int32_t x, std::int32_t y, std::uint8_t site) noexcept {
        assert((site & ~kMineSiteMask) == 0 && "Terrain: unknown mine-site bits");
        m_mineSites[tileIndex(x, y)] = static_cast<std::uint8_t>(site & kMineSiteMask);
    }

    void Terrain::setDeposit(std::int32_t x, std::int32_t y, std::uint8_t deposit) noexcept {
        assert(isValidDeposit(deposit) && "Terrain: invalid deposit");
        m_deposits[tileIndex(x, y)] = isValidDeposit(deposit) ? deposit : kDepositNone;
    }

    // Dimensions first: they size the arrays on load, and two maps with the same byte count but a different
    // shape never collide trivially in the hash.
    template <class Ar, class Self> void Terrain::visitFields(Ar& ar, Self& self) {
        ar.marker("terrain");
        ar.value(self.m_width);
        ar.value(self.m_height);
        ar.check(self.m_width >= 1 && self.m_width <= kMaxEdge && self.m_height >= 1 &&
                 self.m_height <= kMaxEdge);
        if (!ar.ok()) {
            return;
        }
        const std::size_t vertexCount =
            static_cast<std::size_t>(self.vertexWidth()) * static_cast<std::size_t>(self.vertexHeight());
        const std::size_t tileCount =
            static_cast<std::size_t>(self.m_width) * static_cast<std::size_t>(self.m_height);
        ar.bytes(self.m_heights, vertexCount);
        ar.bytes(self.m_kinds, vertexCount);
        ar.bytes(self.m_objects, tileCount);
        ar.bytes(self.m_overlays, tileCount);
        ar.bytes(self.m_locks, tileCount);
        ar.bytes(self.m_tileBases, tileCount);
        ar.bytes(self.m_mineSites, tileCount);
        ar.bytes(self.m_deposits, tileCount);
        ar.check(self.m_heights.size() == vertexCount && self.m_kinds.size() == vertexCount &&
                 self.m_objects.size() == tileCount && self.m_overlays.size() == tileCount &&
                 self.m_locks.size() == tileCount && self.m_tileBases.size() == tileCount &&
                 self.m_mineSites.size() == tileCount && self.m_deposits.size() == tileCount);
        // Heights and objects accept every byte value; the other arrays do not.
        if constexpr (Ar::kLoading) {
            ar.check(std::ranges::all_of(self.m_kinds, isValidTerrainKind));
            ar.check(
                std::ranges::all_of(self.m_overlays, [](std::uint8_t v) { return v <= kTileOverlayMax; }));
            ar.check(std::ranges::all_of(self.m_locks, [](std::uint8_t v) { return v <= kTileLockMax; }));
            ar.check(std::ranges::all_of(self.m_tileBases, isValidTileBase));
            ar.check(std::ranges::all_of(self.m_mineSites,
                                         [](std::uint8_t v) { return (v & ~kMineSiteMask) == 0; }));
            ar.check(std::ranges::all_of(self.m_deposits, isValidDeposit));
        }
    }

    template <class Ar, class Self> void Terrain::visit(Ar& ar, Self& self) {
        if constexpr (Ar::kLoading) {
            Terrain loaded(1, 1);
            visitFields(ar, loaded);
            if (ar.ok()) {
                self = std::move(loaded);
            }
        } else {
            visitFields(ar, self);
        }
    }

    template void Terrain::visit<core::SaveArchive, const Terrain>(core::SaveArchive&, const Terrain&);
    template void Terrain::visit<core::LoadArchive, Terrain>(core::LoadArchive&, Terrain&);
    template void Terrain::visit<core::HashArchive, const Terrain>(core::HashArchive&, const Terrain&);
    template void Terrain::visit<core::SchemaArchive, const Terrain>(core::SchemaArchive&, const Terrain&);

    void Terrain::hashState(core::StateHasher& hasher) const noexcept {
        core::HashArchive archive(hasher);
        visit(archive, *this);
    }

}
