#pragma once

#include <kr/data/deposit_table.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::core {
    class StateHasher;
}

namespace kr::sim {

    // What lies on a tile's ground (KaM Remake TKMTileOverlay, tile-overlays.md): dig stages of a
    // construction site or a road. Values up to Road are the overlay byte of KaM Remake .map files.
    // WineSoil is the plowed soil a vineyard's builder lays at its init step (Remake changes the terrain
    // tile, which the sim does not store): drawn as the wine field's ground, otherwise like None.
    enum class TileOverlay : std::uint8_t {
        None = 0,
        Dig1 = 1,
        Dig2 = 2,
        Dig3 = 3,
        Dig4 = 4,
        Road = 5,
        WineSoil = 6,
    };

    inline constexpr std::uint8_t kTileOverlayMax = static_cast<std::uint8_t>(TileOverlay::WineSoil);

    // Terrain::roadOwnerAt of a road nobody is known to own. Any other value is a player number below
    // sim::kMaxPlayers.
    inline constexpr std::uint8_t kRoadOwnerNone = 0xFF;

    // What occupies a tile (KaM Remake TKMTileLock, ADR-0007 point 2, ADR-0018 point 5). Fenced, Digged and
    // House lie exactly on the footprints of houses in the build state that allows them (World's load check);
    // RoadWork and FieldWork mark a road or field under construction. Digged blocks units like House, the
    // others keep the tile's passability. A vertex may change height only while none of its 4 tiles is
    // House: that is derived from the locks, never stored.
    enum class TileLock : std::uint8_t {
        None = 0,
        House = 1,
        Fenced = 2,
        Digged = 3,
        RoadWork = 4,
        FieldWork = 5,
    };

    inline constexpr std::uint8_t kTileLockMax = static_cast<std::uint8_t>(TileLock::FieldWork);

    // Per-tile override of the base tile that passability otherwise derives from the corners (ADR-0004
    // points 3 and 8; sim::TileBase). kTileBaseNone, or kTileBaseSet | kTileBaseLayered when the original
    // tile has transition layers | the passability flags of its base tile (sim::KindFlags, low five bits).
    // The import sets it from the original tile id; a change of a corner kind clears it.
    inline constexpr std::uint8_t kTileBaseNone = 0;
    inline constexpr std::uint8_t kTileBaseSet = 0x80;
    inline constexpr std::uint8_t kTileBaseLayered = 0x40;
    inline constexpr std::uint8_t kTileBaseFlagsMask = 0x1F;

    [[nodiscard]] constexpr bool isValidTileBase(std::uint8_t raw) noexcept {
        return raw == kTileBaseNone || ((raw & kTileBaseSet) != 0 && (raw & 0x20U) == 0);
    }

    // Per-tile mine-site bits for mine placement (economy-g2-construction.md P8): the tile suits an iron or
    // a gold mine (KaM Remake TileGoodForIronMine / TileGoodForGoldMine, mountain-edge tiles). They are
    // independent of the deposit byte: mine placement never reads the deposit. The import computes them
    // from the original tile; sim only reads them, and a change of a corner kind clears them.
    inline constexpr std::uint8_t kMineSiteIron = 0x01;
    inline constexpr std::uint8_t kMineSiteGold = 0x02;
    inline constexpr std::uint8_t kMineSiteMask = kMineSiteIron | kMineSiteGold;

    // Per-tile resource deposit (economy-g3-production.md D1, ADR-0019 point 8): sim keeps no tile id, only
    // this byte; passability of a deposit tile comes from data::DepositTable, never from its corners, and a
    // change of a corner kind keeps it. kDepositNone, or stage (bits 0-2) | data::DepositResource << 3 |
    // kDepositExhausted. Only iron and gold have an exhausted state, with stage 0; spent stone and coal
    // leave no deposit.
    inline constexpr std::uint8_t kDepositNone = 0;
    inline constexpr std::uint8_t kDepositStageMask = 0x07;
    inline constexpr unsigned kDepositResourceShift = 3;
    inline constexpr std::uint8_t kDepositResourceMask = 0x18;
    inline constexpr std::uint8_t kDepositExhausted = 0x20;
    inline constexpr std::size_t kDepositByteLimit = 0x40; // every valid deposit byte is below it
    inline constexpr std::uint8_t kDepositMaxStage = 5;

    [[nodiscard]] constexpr bool isValidDeposit(std::uint8_t raw) noexcept {
        if (raw == kDepositNone) {
            return true;
        }
        if (raw >= kDepositByteLimit) {
            return false;
        }
        const auto stage = static_cast<std::uint8_t>(raw & kDepositStageMask);
        const auto resource =
            static_cast<data::DepositResource>((raw & kDepositResourceMask) >> kDepositResourceShift);
        if ((raw & kDepositExhausted) != 0) {
            return stage == 0 &&
                   (resource == data::DepositResource::Iron || resource == data::DepositResource::Gold);
        }
        return stage >= 1 && stage <= kDepositMaxStage;
    }

    // The byte of `deposit`; an exhausted one ignores its stage. Not checked: see isValidDeposit.
    [[nodiscard]] constexpr std::uint8_t encodeDeposit(const data::Deposit& deposit) noexcept {
        const auto resource = static_cast<unsigned>(deposit.resource) << kDepositResourceShift;
        return static_cast<std::uint8_t>(
            (deposit.exhausted ? kDepositExhausted : (deposit.stage & kDepositStageMask)) |
            (resource & kDepositResourceMask));
    }

    // nullopt for kDepositNone and for invalid bytes.
    [[nodiscard]] constexpr std::optional<data::Deposit> decodeDeposit(std::uint8_t raw) noexcept {
        if (raw == kDepositNone || !isValidDeposit(raw)) {
            return std::nullopt;
        }
        return data::Deposit{
            static_cast<data::DepositResource>((raw & kDepositResourceMask) >> kDepositResourceShift),
            static_cast<std::uint8_t>(raw & kDepositStageMask), (raw & kDepositExhausted) != 0};
    }

    // Read-only snapshot of the terrain for render and game code; valid until the owning Terrain is resized
    // or destroyed (tick() never resizes). Vertex arrays are row-major, (width + 1) * (height + 1) entries;
    // tile arrays are row-major, width * height entries.
    struct TerrainView {
        std::int32_t width = 0;                   // in tiles
        std::int32_t height = 0;                  // in tiles
        std::span<const std::uint8_t> heights;    // 0..Terrain::kMaxHeight
        std::span<const std::uint8_t> kinds;      // TerrainKind values
        std::span<const std::uint8_t> objects;    // per tile: map object id or Terrain::kNoObject
        std::span<const std::uint8_t> overlays;   // per tile: TileOverlay values
        std::span<const std::uint8_t> locks;      // per tile: TileLock values
        std::span<const std::uint8_t> tileBases;  // per tile: kTileBaseNone or a base override
        std::span<const std::uint8_t> deposits;   // per tile: kDepositNone or an encoded deposit
        std::span<const std::uint8_t> ground;     // TerrainKind under a mountain or deposit, per vertex
        std::span<const std::uint8_t> roadOwners; // per tile: player number or kRoadOwnerNone

        [[nodiscard]] constexpr std::int32_t vertexWidth() const noexcept { return width + 1; }
        [[nodiscard]] constexpr std::int32_t vertexHeight() const noexcept { return height + 1; }

        // Precondition: 0 <= x <= width, 0 <= y <= height.
        [[nodiscard]] constexpr std::size_t vertexIndex(std::int32_t x, std::int32_t y) const noexcept {
            assert(x >= 0 && x <= width && y >= 0 && y <= height);
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(vertexWidth()) +
                   static_cast<std::size_t>(x);
        }

        // Precondition: 0 <= x < width, 0 <= y < height.
        [[nodiscard]] constexpr std::size_t tileIndex(std::int32_t x, std::int32_t y) const noexcept {
            assert(x >= 0 && x < width && y >= 0 && y < height);
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                   static_cast<std::size_t>(x);
        }
    };

    // Vertex terrain state per ADR-0004: W x H tiles, (W + 1) x (H + 1) vertices, each with a kind and a
    // height, plus one map object and one overlay per tile. Stored as structure-of-arrays, row-major, sized
    // at runtime. Lighting is derived by render, never stored here.
    //
    // Kind and height are the visible surface. Each vertex also has the ground under it: `ground`, the kind,
    // and `target`, the height, below a mountain or deposit. Where nothing lies on the ground they equal
    // kind and height when the terrain is made (resetGround()); no write of kind or height maintains them.
    // They are deterministic state: saved and hashed.
    class Terrain {
    public:
        // Map objects are KaM Remake object ids (mapelem.dat records); the simulation does not interpret them
        // yet. 255 is KaM Remake's "no object".
        static constexpr std::uint8_t kNoObject = 255;
        // Vertex heights use the whole byte (ADR-0004, point 10): height H lifts a vertex H * 3 / 170 tiles,
        // so 255 is 4.5 tiles, KaM's full relief at a finer step. KaM Remake heights (0..100) scale by 17
        // / 10.
        static constexpr std::uint8_t kMaxHeight = 255;
        static constexpr std::int32_t kMaxEdge =
            1024; // largest supported map edge in tiles (ADR-0004, point 12)

        // Flat terrain: height 0, kind Grass, the same ground, no objects, overlays, locks, base overrides or
        // deposits.
        // Precondition: 1 <= width, height <= kMaxEdge (asserts; release clamps).
        Terrain(std::int32_t width, std::int32_t height);

        [[nodiscard]] std::int32_t width() const noexcept { return m_width; }
        [[nodiscard]] std::int32_t height() const noexcept { return m_height; }
        [[nodiscard]] std::int32_t vertexWidth() const noexcept { return m_width + 1; }
        [[nodiscard]] std::int32_t vertexHeight() const noexcept { return m_height + 1; }

        [[nodiscard]] bool containsVertex(std::int32_t x, std::int32_t y) const noexcept {
            return x >= 0 && x <= m_width && y >= 0 && y <= m_height;
        }

        // Precondition: containsVertex(x, y).
        [[nodiscard]] std::size_t vertexIndex(std::int32_t x, std::int32_t y) const noexcept {
            assert(containsVertex(x, y));
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(vertexWidth()) +
                   static_cast<std::size_t>(x);
        }

        [[nodiscard]] bool containsTile(std::int32_t x, std::int32_t y) const noexcept {
            return x >= 0 && x < m_width && y >= 0 && y < m_height;
        }

        // Precondition: containsTile(x, y).
        [[nodiscard]] std::size_t tileIndex(std::int32_t x, std::int32_t y) const noexcept {
            assert(containsTile(x, y));
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) +
                   static_cast<std::size_t>(x);
        }

        // Vertex accessors share the vertexIndex precondition, tile accessors the tileIndex one.
        [[nodiscard]] std::uint8_t heightAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_heights[vertexIndex(x, y)];
        }
        [[nodiscard]] TerrainKind kindAt(std::int32_t x, std::int32_t y) const noexcept {
            return static_cast<TerrainKind>(m_kinds[vertexIndex(x, y)]);
        }
        [[nodiscard]] TerrainKind groundAt(std::int32_t x, std::int32_t y) const noexcept {
            return static_cast<TerrainKind>(m_ground[vertexIndex(x, y)]);
        }
        [[nodiscard]] std::uint8_t targetAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_target[vertexIndex(x, y)];
        }
        [[nodiscard]] std::uint8_t objectAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_objects[tileIndex(x, y)];
        }
        [[nodiscard]] TileOverlay overlayAt(std::int32_t x, std::int32_t y) const noexcept {
            return static_cast<TileOverlay>(m_overlays[tileIndex(x, y)]);
        }
        [[nodiscard]] TileLock lockAt(std::int32_t x, std::int32_t y) const noexcept {
            return static_cast<TileLock>(m_locks[tileIndex(x, y)]);
        }
        [[nodiscard]] std::uint8_t tileBaseAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_tileBases[tileIndex(x, y)];
        }
        [[nodiscard]] std::uint8_t mineSiteAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_mineSites[tileIndex(x, y)];
        }
        [[nodiscard]] std::uint8_t depositAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_deposits[tileIndex(x, y)];
        }

        // Who laid the road of the tile; meaningful only where the overlay is a road, and kept when the
        // overlay changes. It decides nothing but the road's colour.
        [[nodiscard]] std::uint8_t roadOwnerAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_roadOwners[tileIndex(x, y)];
        }
        // Precondition: a player number or kRoadOwnerNone (asserts; release stores kRoadOwnerNone). In no
        // journal: the fog memory keeps no owners.
        void setRoadOwner(std::int32_t x, std::int32_t y, std::uint8_t owner) noexcept;

        // Every byte value is a valid height (0..kMaxHeight).
        void setVertexHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept;
        // A different kind clears the base override and the mine-site bits of the (up to) 4 tiles sharing the
        // vertex; their deposits stay.
        void setVertexKind(std::int32_t x, std::int32_t y, TerrainKind kind) noexcept;
        // Ground writes change nothing else and are in no journal: the player never sees the ground.
        void setVertexGround(std::int32_t x, std::int32_t y, TerrainKind ground) noexcept;
        // Every byte value is a valid height.
        void setVertexTarget(std::int32_t x, std::int32_t y, std::uint8_t target) noexcept;
        // Sets ground to the kinds and target to the heights of the whole map.
        void resetGround() noexcept;
        // Every byte value is accepted; kNoObject clears the tile.
        void setTileObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept;
        // Precondition: a TileOverlay enumerator (asserts; release stores None).
        void setTileOverlay(std::int32_t x, std::int32_t y, TileOverlay overlay) noexcept;
        // Precondition: a TileLock enumerator (asserts; release stores None).
        void setTileLock(std::int32_t x, std::int32_t y, TileLock lock) noexcept;
        // Precondition: isValidTileBase(base) (asserts; release stores kTileBaseNone).
        void setTileBase(std::int32_t x, std::int32_t y, std::uint8_t base) noexcept;
        // Precondition: only kMineSite* bits (asserts; release drops the others).
        void setMineSite(std::int32_t x, std::int32_t y, std::uint8_t site) noexcept;
        // Precondition: isValidDeposit(deposit) (asserts; release stores kDepositNone).
        void setDeposit(std::int32_t x, std::int32_t y, std::uint8_t deposit) noexcept;

        [[nodiscard]] std::span<const std::uint8_t> heights() const noexcept { return m_heights; }
        [[nodiscard]] std::span<const std::uint8_t> kinds() const noexcept { return m_kinds; }
        [[nodiscard]] std::span<const std::uint8_t> ground() const noexcept { return m_ground; }
        [[nodiscard]] std::span<const std::uint8_t> target() const noexcept { return m_target; }
        [[nodiscard]] std::span<const std::uint8_t> objects() const noexcept { return m_objects; }
        [[nodiscard]] std::span<const std::uint8_t> overlays() const noexcept { return m_overlays; }
        [[nodiscard]] std::span<const std::uint8_t> roadOwners() const noexcept { return m_roadOwners; }
        [[nodiscard]] std::span<const std::uint8_t> locks() const noexcept { return m_locks; }
        [[nodiscard]] std::span<const std::uint8_t> tileBases() const noexcept { return m_tileBases; }
        [[nodiscard]] std::span<const std::uint8_t> mineSites() const noexcept { return m_mineSites; }
        [[nodiscard]] std::span<const std::uint8_t> deposits() const noexcept { return m_deposits; }

        [[nodiscard]] TerrainView view() const noexcept {
            return {m_width, m_height,    m_heights,  m_kinds,  m_objects,   m_overlays,
                    m_locks, m_tileBases, m_deposits, m_ground, m_roadOwners};
        }

        // A tile's object, overlay, lock and deposit before a write that changed one of them.
        struct TileWrite {
            std::uint32_t tile = 0;
            std::uint8_t object = kNoObject;
            std::uint8_t overlay = 0;
            std::uint8_t lock = 0;
            std::uint8_t deposit = kDepositNone;
        };
        // The change journal of the fog memory (ADR-0029 seenTiles): one row per changing write of an object,
        // overlay, lock or deposit since the last clear, in write order, so the first row of a tile holds its
        // state before them all. Not saved or hashed: its owner drains and clears it within a tick.
        [[nodiscard]] std::span<const TileWrite> tileWrites() const noexcept { return m_tileWrites; }
        void clearTileWrites() noexcept { m_tileWrites.clear(); }

        // A vertex's height and kind before a write that changed one of them.
        struct VertexWrite {
            std::uint32_t vertex = 0;
            std::uint8_t height = 0;
            std::uint8_t kind = 0;
        };
        // The vertex journal of the fog memory (ADR-0029, seen vertices), kept like tileWrites().
        [[nodiscard]] std::span<const VertexWrite> vertexWrites() const noexcept { return m_vertexWrites; }
        void clearVertexWrites() noexcept { m_vertexWrites.clear(); }

        // Archive description (core/archive.hpp), instantiated in terrain.cpp for SaveArchive, LoadArchive,
        // HashArchive and SchemaArchive. A load is rejected unless the edges are in 1..kMaxEdge, the arrays
        // match them and every kind, ground, overlay, road owner, lock, base override, mine-site and deposit
        // byte is valid; a failed load leaves `self` unchanged.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self);

        // Same as visit() with a HashArchive.
        void hashState(core::StateHasher& hasher) const noexcept;

    private:
        template <class Ar, class Self> static void visitFields(Ar& ar, Self& self);
        void noteTileWrite(std::size_t tile);
        void noteVertexWrite(std::size_t vertex);

        std::int32_t m_width = 0;
        std::int32_t m_height = 0;
        std::vector<std::uint8_t> m_heights;
        std::vector<std::uint8_t> m_kinds;
        std::vector<std::uint8_t> m_ground;     // per vertex: TerrainKind under a mountain or deposit
        std::vector<std::uint8_t> m_target;     // per vertex: height under a mountain
        std::vector<std::uint8_t> m_objects;    // per tile
        std::vector<std::uint8_t> m_overlays;   // per tile
        std::vector<std::uint8_t> m_roadOwners; // per tile: player number or kRoadOwnerNone
        std::vector<std::uint8_t> m_locks;      // per tile
        std::vector<std::uint8_t> m_tileBases;  // per tile
        std::vector<std::uint8_t> m_mineSites;  // per tile: kMineSite* bits
        std::vector<std::uint8_t> m_deposits;   // per tile: kDepositNone or a deposit byte
        std::vector<TileWrite> m_tileWrites;
        std::vector<VertexWrite> m_vertexWrites;
    };

}
