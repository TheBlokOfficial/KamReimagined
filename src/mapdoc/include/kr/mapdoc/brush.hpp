#pragma once

#include <kr/data/object_groups.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/stroke.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace kr::mapdoc {

    enum class Shape : std::uint8_t { Circle, Square };

    inline constexpr std::int32_t kMaxBrushSize = 32;
    inline constexpr std::int32_t kMaxBrushRadius = 16;
    // The units of ore a painted deposit can hold.
    inline constexpr std::uint8_t kMinDepositAmount = 1;
    inline constexpr std::uint8_t kMaxDepositAmount = 5;
    // The steepest fall of a painted deposit's amount towards the rim of a KindBrush.
    inline constexpr std::uint8_t kMaxDepositSlope = 4;

    // The reach of a brush. `size` belongs to the brushes that work on tiles and `radius` to the height
    // brush, which works on vertices; each brush ignores the other.
    //  size: the side, or diameter, in tiles, 0..kMaxBrushSize. An odd one is centred on a tile, an even
    //  one on a vertex. 0 is a single vertex for a KindBrush and a single tile for the other tile brushes.
    //  radius: tiles around the centre vertex, 0..kMaxBrushRadius.
    struct BrushArea {
        Shape shape = Shape::Circle;
        std::int32_t size = 5;
        std::int32_t radius = 2;
    };

    // The stage a painted tree stands at. Mixed draws one of the species' stages for each tree. A species
    // with fewer stages gives its oldest one.
    enum class TreeStage : std::uint8_t { Young, Medium, Big, Full, Mixed };

    // The object a TreeBrush paints at `stage` for the species of `sapling`, its age1 object. `stage` must
    // not be Mixed.
    [[nodiscard]] std::uint8_t treeStageObject(const sim::TreeRules& trees, std::uint8_t sapling,
                                               TreeStage stage);

    // Whether a tree may stand on `pos`, a tile of the map: walkable soil with no object, overlay, deposit,
    // house or unit on it, no house or road on it or to its west, north and north west, and no tree or
    // stump next to it. Terrain is read from the stroke, houses, units and locks from `display`, which must
    // show the stroke's document. Fields are not judged: their tiles are the caller's to leave out.
    [[nodiscard]] bool treeFits(const Stroke& stroke, const sim::World& display, sim::TilePos pos);

    // What a KindBrush strews over the ground it paints. Each tile of the area (none with size 0) whose four
    // corners are the painted kind and that has no object, overlay, house, field or deposit takes, with
    // chance `densityPercent`, an object of the kind's mix (ObjectGroups::byKind, placeable ones), else with
    // the same chance a tree as a TreeBrush places it. Nothing is replaced. A tile's choice follows from the
    // tile and `seed` alone, so holding the brush with one seed adds nothing. A blocking object stays off
    // units and roads.
    struct KindScatter {
        const data::ObjectGroups* groups = nullptr; // must outlive the call; null scatters nothing
        std::uint8_t densityPercent = 10;           // 0..100
        TreeStage stage = TreeStage::Mixed;
        std::uint32_t seed = 0;
        std::optional<std::uint8_t> sapling = {}; // as TreeBrush::sapling
    };

    // A terrain kind on the vertices of brushVertices(). Every vertex is written, whatever stands on the
    // tiles around it: a house, road or field stays, also on ground where the game could not have placed
    // it. A deposit on a tile around a changed vertex is removed unless the new kind is its own: Stone,
    // Coal, Iron or IronMount, Gold or GoldMount.
    // Painting a mountain kind or Coal keeps the ground kind underneath; any other kind replaces it. Only a
    // mountain has a height above its ground, kept when one mountain kind is painted over another.
    // Stone, Coal, Iron and Gold also lay a deposit on each tile of the area (with size 0: around the
    // vertex) whose four corners are that kind and that has no house. The middle tiles get `amount`; with
    // `slope` at kMaxDepositSlope the amount falls in whole steps over the rings of tiles around them,
    // round or square as the brush is, down to 1 at the rim of a brush of `amount` rings or more, and by
    // at most 1 a ring in a smaller one. A lower slope takes slope / kMaxDepositSlope of that fall,
    // rounded to the nearest unit; 0 gives every tile `amount`. Size 0, 1 and 2 give every tile `amount`
    // at any slope. A tile given `amount` takes it whatever its ore of that
    // resource held; a tile given less is only raised, never lowered. An exhausted deposit and one of
    // another resource are replaced. A map object stays on its tile, with the deposit under it.
    // IronMount and GoldMount turn any deposit on such a tile into an exhausted one of their resource;
    // they lay none on a tile without one.
    // A tile whose deposit is laid, changed or removed loses its saved picture and base override.
    // With `scatter` set, a sample then strews objects over the painted ground.
    // With `mask` set, only vertices whose kind was `mask` before the stroke are painted, and only tiles
    // whose four corners were all of it before the stroke lose, get or change a deposit or take a
    // scattered object. What the stroke itself has painted does not count.
    // Every tile around a painted vertex whose lowest corner kind, in the order the kinds are drawn over
    // each other, is `kind` takes `style`, also when nothing else of it changes: the tiles of the kind
    // alone and the transitions it lies under, its shores with water.
    // Erasing changes nothing.
    struct KindBrush {
        sim::TerrainKind kind = sim::TerrainKind::Grass;
        std::uint8_t amount = kMaxDepositAmount; // clamped to the limits; only the four ore kinds use it
        std::optional<KindScatter> scatter = {};
        std::uint8_t slope = kMaxDepositSlope; // clamped to kMaxDepositSlope
        std::optional<sim::TerrainKind> mask = {};
        std::uint8_t style = 0; // data::makeTileStyle; 0: rotation by place and variants
    };

    // Trees at `stage`, of the species that suit the ground, or all of one species with `sapling` set; that
    // one also stands on soil no species suits. `densityPercent` of the tiles are chosen by tile and `seed`
    // alone, so holding the brush over a place with one seed adds nothing more; with `sapling` set, a brush
    // of BrushArea::size 0 or 1 takes its tile at any density. A tile
    // takes a tree only when it is walkable soil with no object, overlay, deposit, field, house or unit
    // on it, no house or road on it or to its west, north and north west, and no tree or stump next to
    // it. With `replace` a sample first removes every object of its area that is not a field's. Erasing
    // removes trees and stumps.
    struct TreeBrush {
        std::uint8_t densityPercent = 50; // 0..100
        std::uint32_t seed = 0;
        TreeStage stage = TreeStage::Full;
        bool replace = false;
        std::optional<std::uint8_t> sapling = {}; // the age1 object of the only species to place
    };

    // One map object on every tile of the area without a field or house; a blocking one not on a unit or
    // road either. Erasing, or sim::Terrain::kNoObject, removes whatever object a tile without a field has.
    struct ObjectBrush {
        std::uint8_t object = sim::Terrain::kNoObject;
    };

    // Objects strewn over `densityPercent` of the tiles of the area, chosen by tile and `seed` alone. A
    // chosen tile takes one of the placeable ids of `objects`, each entry equally likely, when its ground
    // suits and it has no object, overlay, deposit, field or house; a blocking object stays off units and
    // roads. `ground` is judged on the tile, and ObjectGround::Kinds by the kind of its top left vertex.
    // With `mixed` set, the list is instead `mixed->byKind` for that kind, and `objects`, `ground` and
    // `kinds` are not read. With `replace` a sample first removes every object of its area that is not a
    // field's. Erasing removes whatever object a tile without a field has.
    // With `object` set, only that one is strewn and `objects`, `ground` and `kinds` are not read. It takes
    // walkable ground and, with `mixed` set, also ground whose mix lists it. A brush of BrushArea::size 0
    // or 1 puts it on its tile at any density and on any ground.
    struct ScatterBrush {
        std::span<const std::uint8_t> objects = {}; // must outlive the call
        data::ObjectGround ground = data::ObjectGround::Walkable;
        std::span<const std::uint8_t> kinds = {}; // must outlive the call
        std::uint8_t densityPercent = 10;         // 0..100
        std::uint32_t seed = 0;
        bool replace = false;
        const data::ObjectGroups* mixed = nullptr; // must outlive the call
        std::optional<std::uint8_t> object = {};   // a placeable id
    };

    enum class HeightMode : std::uint8_t { Raise, Lower, Flatten, Smooth, Constant };

    inline constexpr std::int32_t kMinHeightSpeed = 1;
    // The largest height a second: the whole range of the terrain in one.
    inline constexpr std::int32_t kMaxHeightSpeed = sim::Terrain::kMaxHeight;
    inline constexpr std::int32_t kDefaultHeightSpeed = 40;
    inline constexpr std::int32_t kMinHeightSlope = 1;
    inline constexpr std::int32_t kMaxHeightSlope = 15;
    inline constexpr std::int32_t kDefaultHeightSlope = 5;

    // Heights of the vertices of brushHeightVertices(), in terrain height units, 0..255, those under a
    // house included; the house stays and follows the ground. On a mountain only the mountain moves;
    // elsewhere the ground under the surface goes with it.
    //  Raise, Lower: up or down; erasing swaps the two.
    //  Flatten: towards the height the centre had at the stroke's first Flatten sample, never past it.
    //  Erasing roughens instead: each vertex moves away from the height of its neighbour one vertex right
    //  and one up, so differences grow. A vertex level with that neighbour goes up or down, chosen by the
    //  vertex and `seed` alone, going down 2 to the power (slope + 1) / 6 times as fast as up, whatever its
    //  distance from the centre. The vertices on the map's border stay.
    //  Smooth: towards the mean of the four neighbours and the two along the mesh diagonal.
    //  Constant: `level` at once.
    // Erasing changes nothing in the last two.
    //
    // All modes but Constant move at `unitsPerSecond` at the centre, over the time the stroke's samples
    // report. The speed at a vertex d from the centre is that times (1 - d / (radius + 1)) to the power
    // (slope + 1) / 6, d being Euclidean for a circle and the larger axis distance for a square: slope 5 is
    // a cone, lower values a flat top with a steep rim, higher ones a narrow peak. The stroke keeps the
    // time and the fractions of a unit not yet applied, so the same total time over one place gives the
    // same heights however it is cut into samples.
    struct HeightBrush {
        HeightMode mode = HeightMode::Raise;
        std::int32_t unitsPerSecond = kDefaultHeightSpeed; // clamped to the speed limits above
        std::int32_t slope = kDefaultHeightSlope;          // clamped to the slope limits above
        std::uint8_t level = 0;                            // Constant only
        std::uint32_t seed = 0;                            // roughening only
    };

    // The weight of a vertex that moves at the brush's full speed.
    inline constexpr std::int32_t kFullHeightWeight = 1 << 16;

    // A vertex a HeightBrush sample changes, and its share of the full speed there, out of
    // kFullHeightWeight.
    struct HeightDab {
        sim::TilePos at;
        std::int32_t weight = kFullHeightWeight;
    };

    using Brush = std::variant<KindBrush, HeightBrush, TreeBrush, ObjectBrush, ScatterBrush>;

    // The ids the "mixed" choice of the object page offers one by one, ascending: the placeable objects
    // that are in no group, are no marker and are neither a stage of a tree nor a stump.
    [[nodiscard]] std::vector<std::uint8_t> mixedObjects(const data::ObjectGroups& groups,
                                                         const data::MapElements& elements,
                                                         const sim::TreeRules& trees);

    // The tiles of `area.size` around `centre` that lie on the map, row-major: what a sample paints. For an
    // odd size `centre` is the middle tile; for an even size above 0 it is the middle vertex, that of the
    // top left corner of the tile with the same coordinates. Size 0 is the tile `centre`. A circle keeps the
    // tiles whose middle is less than half the size from the middle of the area.
    [[nodiscard]] std::vector<sim::TilePos> brushTiles(const sim::TerrainView& terrain, BrushArea area,
                                                       sim::TilePos centre);

    // The vertices a KindBrush sample paints, row-major, as vertex coordinates: the corners of
    // brushTiles(), or with size 0 the one vertex `centre` (0 <= x <= width, 0 <= y <= height; none
    // outside that).
    [[nodiscard]] std::vector<sim::TilePos> brushVertices(const sim::TerrainView& terrain, BrushArea area,
                                                          sim::TilePos centre);

    // The vertices a HeightBrush sample paints, row-major, as vertex coordinates: those within
    // `area.radius` of the vertex `centre` that lie on the map (0 <= x <= width, 0 <= y <= height).
    [[nodiscard]] std::vector<sim::TilePos> brushHeightVertices(const sim::TerrainView& terrain,
                                                                BrushArea area, sim::TilePos centre);

    // The vertices a HeightBrush sample around the vertex `centre` changes, row-major: those of
    // brushHeightVertices(), when roughening without the map's border. Constant gives every one the full
    // weight.
    [[nodiscard]] std::vector<HeightDab> heightBrushDabs(const sim::Terrain& terrain,
                                                         const HeightBrush& brush, BrushArea area,
                                                         sim::TilePos centre, bool erase);

    // One sample of `brush` around `centre`. Houses, units and fields are read from `display`, which must
    // show the stroke's document; terrain bytes are read from the stroke. `centre` is a vertex for a
    // HeightBrush, for a KindBrush of size 0 and for any tile brush of an even size above 0, else a tile.
    // `elapsedMs` is the time this sample stands for; only a HeightBrush uses it, so a caller that paints
    // several places for one frame divides the time.
    void paint(Stroke& stroke, const sim::World& display, const Brush& brush, BrushArea area,
               sim::TilePos centre, std::int32_t elapsedMs, bool erase);

    // Calls `show` once with the terrain as one KindBrush sample around `centre` would leave it, with
    // what that sample wrote and the tile styles it would leave (data::SavedTerrainLook::styles), then takes
    // the sample back: the document, its history, revision and saved state stay as they were. `show` must not
    // keep the view or the styles or use the document. `display` as for paint(). Precondition: no stroke is
    // open.
    void previewPaint(EditorDocument& document, const sim::World& display, const KindBrush& brush,
                      BrushArea area, sim::TilePos centre,
                      const std::function<void(const sim::TerrainView&, const sim::TerrainDirty&,
                                               std::span<const std::uint8_t> styles)>& show);

}
