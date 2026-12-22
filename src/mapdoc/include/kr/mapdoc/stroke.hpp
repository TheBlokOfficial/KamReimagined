#pragma once

#include <kr/content/map_document.hpp>
#include <kr/mapdoc/edit_rules.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>

namespace kr::mapdoc {

    // The bytes of one tile of the document's terrain, as sim::Terrain stores them.
    struct TileState {
        std::uint8_t object = sim::Terrain::kNoObject;
        std::uint8_t overlay = 0; // sim::TileOverlay
        std::uint8_t lock = 0;    // sim::TileLock
        std::uint8_t tileBase = sim::kTileBaseNone;
        std::uint8_t mineSite = 0;
        std::uint8_t deposit = sim::kDepositNone;

        friend bool operator==(const TileState&, const TileState&) = default;
    };

    // The bytes of one vertex of the document's terrain, as sim::Terrain stores them.
    struct VertexState {
        std::uint8_t height = 0;
        std::uint8_t kind = 0;   // sim::TerrainKind
        std::uint8_t ground = 0; // sim::TerrainKind under the surface
        std::uint8_t target = 0; // height under a mountain

        friend bool operator==(const VertexState&, const VertexState&) = default;
    };

    // Whether a vertex of this kind is part of a mountain, which lies on ground of its own: rock, ore and
    // coal, plain or mountain kind.
    [[nodiscard]] constexpr bool isMountainKind(sim::TerrainKind kind) noexcept {
        switch (kind) {
        case sim::TerrainKind::Stone:
        case sim::TerrainKind::GoldMount:
        case sim::TerrainKind::IronMount:
        case sim::TerrainKind::Coal:
        case sim::TerrainKind::Gold:
        case sim::TerrainKind::Iron:
            return true;
        default:
            return false;
        }
    }

    // A vertex a stroke wrote, with its state before the stroke's first write and at its end.
    struct VertexChange {
        std::uint32_t vertex = 0; // row-major, (width + 1) per row
        VertexState before;
        VertexState after;
    };

    // A tile a stroke wrote, with its state before the stroke's first write and at its end.
    struct TileChange {
        std::uint32_t tile = 0; // row-major
        TileState before;
        TileState after;
    };

    // One undoable step: what one stroke changed, each vertex and tile once.
    struct Edit {
        std::vector<VertexChange> vertices;
        std::vector<TileChange> tiles;
        std::uint64_t state = 0; // names the map's content after this step; the history sets it
    };

    // One thing placed on a map.
    using Entity = std::variant<content::MissionHouse, content::MissionUnit, content::MissionGroup,
                                content::MissionField>;

    // What a consumer of the document must redo after an edit. An entity changed in place is in `removed` as
    // it was and in `added` as it is.
    struct Change {
        sim::TerrainDirty terrain;     // vertex rect and mask, not widened; a tile marks its top left vertex
        std::vector<Entity> removed{}; // values as the document held them
        std::vector<Entity> added{};   // values as it holds them now
        bool rebuild = false;          // more changed than these lists and the terrain say
    };

    // What the height brush carries from one sample of a stroke to the next.
    struct HeightProgress {
        std::int32_t pendingMs = 0;            // time reported and not yet applied
        std::optional<std::uint8_t> flattenTo; // the height a flattening stroke goes to
        // Per vertex index, the part of a height unit not yet applied, in the brush's own scale.
        std::unordered_map<std::uint32_t, std::int64_t> fraction;
    };

    // One press-to-release of editing, and the only way to write the document. Made by
    // EditorDocument::beginStroke().
    class Stroke {
    public:
        Stroke(const Stroke&) = delete;
        Stroke& operator=(const Stroke&) = delete;
        Stroke(Stroke&&) = default;
        Stroke& operator=(Stroke&&) = default;
        ~Stroke() = default;

        [[nodiscard]] const content::MapDocument& data() const noexcept { return *m_data; }
        [[nodiscard]] const EditRules& rules() const noexcept { return *m_rules; }
        // Precondition: (x, y) is a tile of the map.
        [[nodiscard]] TileState tile(std::int32_t x, std::int32_t y) const noexcept;
        // Writes the tile. Preconditions: (x, y) is a tile of the map and every byte is valid for the
        // sim::Terrain setter that takes it.
        void setTile(std::int32_t x, std::int32_t y, const TileState& state);
        // Writes the height of vertex (x, y). Where the vertex's kind is no mountain the target follows;
        // under a mountain it stays. Precondition: 0 <= x <= width, 0 <= y <= height.
        void setHeight(std::int32_t x, std::int32_t y, std::uint8_t height);
        // The height brush's state for this stroke.
        [[nodiscard]] HeightProgress& heightProgress() noexcept { return m_heightProgress; }
        // Writes the kind of vertex (x, y); the height stays. A kind that is no mountain becomes the
        // vertex's ground too, with the height as its target. A mountain kind keeps the ground and target of
        // a mountain already there, and otherwise takes them from what it covers. A changed kind clears the
        // tile base of the up to four tiles around the vertex and gives them the mine sites their corners
        // make. sim::TerrainKind::Custom is not written on a map without a saved look. Placement rules are
        // the caller's. Precondition: 0 <= x <= width, 0 <= y <= height.
        void setKind(std::int32_t x, std::int32_t y, sim::TerrainKind kind);
        // The changes since the last call. Also clears the document terrain's write journals.
        [[nodiscard]] Change takeChange();

    private:
        friend class EditorDocument;

        Stroke(content::MapDocument& data, const EditRules& rules) : m_data(&data), m_rules(&rules) {}

        [[nodiscard]] VertexState vertex(std::int32_t x, std::int32_t y) const noexcept;
        // Keep the state before the stroke's first write of a tile or vertex.
        void recordTile(std::int32_t x, std::int32_t y);
        void recordVertex(std::int32_t x, std::int32_t y);
        // Whether the stroke changed the kind of a corner of `tile`.
        [[nodiscard]] bool touchesNewKind(std::uint32_t tile) const noexcept;
        void write(std::int32_t x, std::int32_t y, const TileState& state);
        void writeVertex(std::int32_t x, std::int32_t y, const VertexState& state);
        // Writes every entry of `edit` as it was after the stroke (`redo`) or before it, recording nothing.
        void apply(const Edit& edit, bool redo);
        // What the stroke changed, without entries that ended as they began. Leaves the stroke without a
        // record.
        [[nodiscard]] Edit takeEdit();

        content::MapDocument* m_data;
        const EditRules* m_rules;
        Edit m_edit; // in order of first write; `after` is filled by takeEdit()
        std::unordered_map<std::uint32_t, std::size_t> m_tileIndex;   // tile -> place in m_edit.tiles
        std::unordered_map<std::uint32_t, std::size_t> m_vertexIndex; // vertex -> place in m_edit.vertices
        Change m_change;
        HeightProgress m_heightProgress;
    };

}
