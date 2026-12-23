#pragma once

#include <kr/content/map_document.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/mapdoc/edit_rules.hpp>
#include <kr/mapdoc/layers.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>

namespace kr::mapdoc {

    // The bytes of one tile of the document's terrain, as sim::Terrain stores them.
    struct TileState {
        std::uint8_t object = sim::Terrain::kNoObject;
        std::uint8_t overlay = 0; // sim::TileOverlay
        std::uint8_t roadOwner = sim::kRoadOwnerNone;
        std::uint8_t lock = 0; // sim::TileLock
        std::uint8_t tileBase = sim::kTileBaseNone;
        std::uint8_t mineSite = 0;
        std::uint8_t deposit = sim::kDepositNone;
        std::uint8_t style = 0; // data::makeTileStyle
        // The saved look; default and never written on a map without one.
        data::TileLook look{};

        friend bool operator==(const TileState&, const TileState&) = default;
    };

    // Drops the tile's saved picture and base override, so that the tile is drawn from what lies on it: an
    // imported picture would go on showing a field or ore that is gone, or hide ore that was added.
    inline void forgetLook(TileState& state) noexcept {
        state.look = data::TileLook{.baseTile = data::kNoSavedLook};
        state.tileBase = sim::kTileBaseNone;
    }

    // The bytes of one vertex of the document's terrain, as sim::Terrain stores them.
    struct VertexState {
        std::uint8_t height = 0;
        std::uint8_t kind = 0;   // sim::TerrainKind
        std::uint8_t ground = 0; // sim::TerrainKind under the surface
        std::uint8_t target = 0; // height under a mountain

        friend bool operator==(const VertexState&, const VertexState&) = default;
    };

    // Whether a vertex of this kind is part of a mountain, which has a height of its own above the ground:
    // rock and ore, plain or mountain kind.
    [[nodiscard]] constexpr bool isMountainKind(sim::TerrainKind kind) noexcept {
        switch (kind) {
        case sim::TerrainKind::Stone:
        case sim::TerrainKind::GoldMount:
        case sim::TerrainKind::IronMount:
        case sim::TerrainKind::Gold:
        case sim::TerrainKind::Iron:
            return true;
        default:
            return false;
        }
    }

    // Whether a vertex of this kind keeps a ground kind under it: a mountain, or coal, which lies flat on
    // the ground and uncovers it when mined out.
    [[nodiscard]] constexpr bool keepsGroundKind(sim::TerrainKind kind) noexcept {
        return isMountainKind(kind) || kind == sim::TerrainKind::Coal;
    }

    // The ground to lay under a mountain or coal, or to carry on beside one, when `ground` is what is
    // known to be there: Grass when `ground` is rock, coal or Custom, none of which is bare ground, else
    // `ground` itself.
    [[nodiscard]] constexpr sim::TerrainKind plainGround(sim::TerrainKind ground) noexcept {
        return keepsGroundKind(ground) || ground == sim::TerrainKind::Custom ? sim::TerrainKind::Grass
                                                                             : ground;
    }

    // A tile a stroke wrote, with its state before the stroke's first write and at its end.
    struct TileChange {
        std::uint32_t tile = 0; // row-major
        TileState before;
        TileState after;
    };

    // The most players a map can be given here. The file format and the simulation hold
    // content::kMaxPlayers, so an opened map may already have more.
    inline constexpr std::size_t kMaxMapPlayers = 24;
    static_assert(kMaxMapPlayers <= content::kMaxPlayers);

    // The radius of a disc uncovered from the start, in tiles: the most one can be given here, though an
    // opened map may hold a wider one, and what is offered first.
    inline constexpr std::int32_t kMaxRevealRadius = 64;
    inline constexpr std::int32_t kDefaultRevealRadius = 8;

    // Per player, the team number; 0 is no team.
    using TeamNumbers = std::array<std::uint8_t, content::kMaxPlayers>;

    // What the map says about one player.
    struct PlayerSettings {
        bool human = false; // a person may take the place
        bool ai = false;    // a computer may take the place
        data::Rgb8 color{};
        // Players with the same team above 0 are allies, at most kMaxMapPlayers. The file stores only the
        // alliances, so a team of one player is forgotten when the map is closed.
        std::uint8_t team = 0;
        std::optional<sim::TilePos> start; // the tile the player's camera opens on

        friend bool operator==(const PlayerSettings&, const PlayerSettings&) = default;
    };

    // Everything in a map that is not terrain. The lists keep their order, which is the order of
    // placement; a march order names its group by index.
    struct Entities {
        std::vector<content::MissionHouse> houses;
        std::vector<content::MissionUnit> units;
        std::vector<content::MissionGroup> groups;
        std::vector<content::MissionGroupOrder> groupOrders;
        std::vector<content::MissionField> fields;
        std::vector<content::MissionAlliance> alliances;
        std::vector<content::MissionHouseLock> houseLocks;
        std::vector<content::MissionUnlockRule> unlockRules;
        std::vector<content::MissionUnitLock> unitLocks;
        std::vector<content::MissionTradeLock> tradeLocks;
        std::vector<content::MissionGoal> goals;
        std::vector<content::MissionClearUp> clearUps;
        std::array<data::Rgb8, content::kMaxPlayers> playerColors{};
        std::array<std::optional<sim::TilePos>, content::kMaxPlayers> centerScreens{};
        content::MissionAiSetups aiSetups{};
        std::vector<content::MapLocationSetup> locations; // index = player
        std::uint8_t defaultHuman = 0;
        std::optional<content::MapFog> fog{};
        TeamNumbers teams{};
    };

    // One undoable step: what one stroke changed, or the whole map before and after a change of its size
    // or its replacement by another. The landscape is kept as layer stacks; the flat map of a stroke's
    // step is composed from them again.
    struct Edit {
        // Null when the stroke wrote no layer. Stacks share what they do not differ in.
        std::shared_ptr<const LayerStack> layersBefore{};
        std::shared_ptr<const LayerStack> layersAfter{};
        sim::VertexRect composed{}; // the vertices to compose again
        // The tiles whose bytes outside the layers changed: roads, dug earth, locks and a field's object
        // and picture.
        std::vector<TileChange> tiles;
        // Null when the stroke changed nothing but terrain. Neighbouring steps share them.
        std::shared_ptr<const Entities> before;
        std::shared_ptr<const Entities> after;
        bool rebuild = false;    // the entity change needs a display world built anew
        std::uint64_t state = 0; // names the map's content after this step; the history sets it
        // Both set by a step that swaps the whole map, which has no other entries; null for a stroke.
        std::shared_ptr<const content::MapDocument> mapBefore{};
        std::shared_ptr<const content::MapDocument> mapAfter{};
        // The players' teams with each of those maps. Kept because the alliances do not hold them all.
        TeamNumbers teamsBefore{};
        TeamNumbers teamsAfter{};
        bool replaced = false; // the maps are two different ones, not one map at two sizes
        sim::TilePos moved{};  // by how many tiles a change of size moved everything on the map
    };

    // One thing placed on a map.
    using Entity = std::variant<content::MissionHouse, content::MissionUnit, content::MissionGroup,
                                content::MissionField>;

    // The list an entity is in; in the order of Entity's alternatives.
    enum class EntityKind : std::uint8_t { House, Unit, Group, Field };

    // What a consumer of the document must redo after an edit. An entity changed in place is in `removed` as
    // it was and in `added` as it is.
    struct Change {
        sim::TerrainDirty terrain;     // vertex rect and mask, not widened; a tile marks its top left vertex
        std::vector<Entity> removed{}; // values as the document held them
        std::vector<Entity> added{};   // values as it holds them now
        bool rebuild = false;          // more changed than these lists and the terrain say
        bool players = false;          // the players' settings or their number may differ
        // The map has another size; everything that stayed on it is `moved` tiles from where it was.
        // `rebuild` is set too and the other lists are empty.
        bool resized = false;
        sim::TilePos moved{};
        // The map is another one, maybe of the same size, so nothing of what was shown can be kept.
        // `rebuild` is set too and the other lists are empty.
        bool replaced = false;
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
        // The writers below put the landscape into the top layer and compose the flat map at once, so that
        // the next read sees it. Roads, dug earth, locks and a field's object and picture go to the flat
        // map alone.
        //
        // Writes what differs from the tile as it is. Preconditions: (x, y) is a tile of the map and every
        // byte is valid for the sim::Terrain setter that takes it.
        void setTile(std::int32_t x, std::int32_t y, const TileState& state);
        // The layer takes the object, or the style, even where the map already shows it. No object shows
        // inside a house plan. Preconditions as setTile().
        void setObject(std::int32_t x, std::int32_t y, std::uint8_t object);
        void setStyle(std::int32_t x, std::int32_t y, std::uint8_t style);
        // Writes the height of vertex (x, y) where it differs. Where the vertex's kind is no mountain the
        // target follows; under a mountain it stays. Precondition: 0 <= x <= width, 0 <= y <= height.
        void setHeight(std::int32_t x, std::int32_t y, std::uint8_t height);
        // As setHeight(), but the layer holds the height itself and no difference from what lies below, also
        // where the map already has it.
        void setConstantHeight(std::int32_t x, std::int32_t y, std::uint8_t height);
        // The kind vertex (x, y) had before the stroke's first write. Precondition: 0 <= x <= width,
        // 0 <= y <= height.
        [[nodiscard]] sim::TerrainKind kindBefore(std::int32_t x, std::int32_t y) const noexcept;
        // The height brush's state for this stroke.
        [[nodiscard]] HeightProgress& heightProgress() noexcept { return m_heightProgress; }
        // Writes the kind of vertex (x, y); the height stays. A mountain kind or coal keeps the ground kind
        // under a mountain or coal already there, and otherwise takes what it covers; any other kind becomes
        // the vertex's ground too. A mountain kind over a mountain keeps the target; in every other case the
        // target is the height. A changed kind clears the tile base of the up to four tiles around the
        // vertex and gives them the mine sites their corners make. sim::TerrainKind::Custom is not written on
        // a map without a saved look. Placement rules are the caller's. Precondition: 0 <= x <= width, 0 <= y
        // <= height.
        void setKind(std::int32_t x, std::int32_t y, sim::TerrainKind kind);
        // The three entity writers change the lists only, not the terrain under an entity; placement rules
        // are the caller's.
        // Appends to the list of the entity's kind, except a field, which goes to its row-major place.
        // Precondition: no field stands on an added field's tile.
        void add(Entity entity);
        // `index` is the place in that kind's list. Removing a group drops its march orders and renumbers
        // the later groups in the others. Precondition: the list holds `index`.
        void remove(EntityKind kind, std::size_t index);
        // Puts `entity` in the place of the one at `index`. Preconditions: the list holds `index`, `entity`
        // is of that kind, and a field keeps its tile.
        void replace(EntityKind kind, std::size_t index, Entity entity);
        // Adds a player after the last one and returns their number: a person and a computer may take the
        // place, the colour is the first of the default ones no player has, no team, no start. Rules the
        // map already had under that number are dropped. Nothing and no value with kMaxMapPlayers or more.
        [[nodiscard]] std::optional<std::uint8_t> addPlayer();
        // Removes the player with their houses, units, groups and march orders, alliances, goals (theirs
        // and those about them), house, unit and trade locks, unlock rules, reveals, camera, colour and
        // computer settings. Every later player moves down by one, so the players stay numbered from 0
        // without a gap. Their roads stay without an owner; fields have none and stay. A removed default
        // human passes to the first player a person may take. False, changing nothing, when there is no such
        // player or it is the only one.
        bool removePlayer(std::uint8_t player);
        // Sets what the map says about the player. Only what differs from the present settings is
        // rewritten: `ai` sets both kinds of computer player, and turning it off drops the computer
        // settings; a new team rewrites the alliances of the player and of both teams concerned. When the
        // default human may no longer be taken by a person, or there was none who could, the default
        // passes to a player who can. False, changing nothing, when there is no such player, the team is
        // above kMaxMapPlayers or the start is not a tile of the map.
        bool setPlayer(std::uint8_t player, const PlayerSettings& settings);
        // False, changing nothing, unless a person may take the place of `player`.
        bool setDefaultHuman(std::uint8_t player);
        // Gives `player` a disc of `radius` tiles (1..kMaxRevealRadius) around `tile`, uncovered for them
        // from the start of a match, in place of any disc of theirs on that tile. False, changing nothing,
        // when there is no such player or tile or the radius is out of range.
        bool setReveal(std::uint8_t player, sim::TilePos tile, std::int32_t radius);
        // Removes the player's discs centred on `tile`; false when there is none.
        bool removeReveal(std::uint8_t player, sim::TilePos tile);
        // Whether the whole map is uncovered for `player` from the start; their discs stay. False,
        // changing nothing, when there is no such player.
        bool setRevealAll(std::uint8_t player, bool all);
        // Sets the start lock of house type `type` for `player`. The player's entries are rewritten as one
        // per type that is not Default, so a release of all houses becomes a grant of each type. False,
        // changing nothing, when there is no such player, type or mode.
        bool setHouseLock(std::uint8_t player, std::uint8_t type, sim::HouseLock mode);
        // Locks or allows the training and equipping of unit type `type` for `player`; allowing also drops a
        // town hall lock of the type. False, changing nothing, when there is no such player or the type is no
        // citizen or warrior.
        bool setUnitLock(std::uint8_t player, std::uint8_t type, bool locked);
        // Locks or allows trade in ware id `ware` for `player`. False, changing nothing, when there is no
        // such player or ware.
        bool setTradeLock(std::uint8_t player, std::uint8_t ware, bool locked);
        // Sets what the map says about the fog of war.
        void setMapFog(content::MapFog fog);
        // The changes since the last call. Also clears the document terrain's write journals.
        [[nodiscard]] Change takeChange();

    private:
        friend class EditorDocument;

        Stroke(content::MapDocument& data, LayerStack& layers, const EditRules& rules, TeamNumbers& teams,
               std::shared_ptr<const Entities>& snapshot)
            : m_data(&data), m_layers(&layers), m_layersBefore(layers), m_rules(&rules), m_teams(&teams),
              m_snapshot(&snapshot) {}

        [[nodiscard]] Entities entities() const;
        // Keeps the entities as they are before the stroke's first change of them; call before writing.
        void recordEntities();
        void writeEntities(const Entities& entities);
        // Enter an entity into the change not yet handed out.
        void noteAdded(Entity entity);
        void noteRemoved(Entity entity);
        // Notes what differs between the present lists and those of `target`.
        void noteDifference(const Entities& target);

        [[nodiscard]] VertexState vertex(std::int32_t x, std::int32_t y) const noexcept;
        // Keep the state before the stroke's first write of a tile or vertex.
        void recordTile(std::int32_t x, std::int32_t y);
        void recordVertex(std::int32_t x, std::int32_t y);
        [[nodiscard]] bool isSown(std::int32_t x, std::int32_t y) const noexcept;
        // Writes the bytes of the flat map alone.
        void write(std::int32_t x, std::int32_t y, const TileState& state);
        // The place of the written layer, the top one, and its content for writing.
        [[nodiscard]] std::size_t layerIndex() const noexcept { return m_layers->layers.size() - 1; }
        [[nodiscard]] LayerContent& layer() { return m_layers->editLayer(layerIndex()).content; }
        // What the layer takes for `value`: no value where it is `empty` and nothing below would show.
        using LayerByte = std::optional<std::uint8_t> (LayerContent::*)(std::int32_t,
                                                                        std::int32_t) const noexcept;
        [[nodiscard]] std::optional<std::uint8_t> layerByte(std::int32_t x, std::int32_t y,
                                                            std::uint8_t value, std::uint8_t empty,
                                                            LayerByte channel) const noexcept;
        void writeObject(std::int32_t x, std::int32_t y, std::uint8_t object);
        void writePicture(std::int32_t x, std::int32_t y, const TileState& state);
        // Puts the layer's surface height of a vertex into its ground height, the visible height staying.
        void foldSurface(std::int32_t x, std::int32_t y);
        void writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height, bool constant);
        void note(std::int32_t x, std::int32_t y, sim::TerrainDirtyMask mask);
        void composeVertexAt(std::int32_t x, std::int32_t y);
        void composeTileAt(std::int32_t x, std::int32_t y);
        // Gives back the layers, the entities and the bytes outside the layers as they were after the
        // stroke (`redo`) or before it, then composes, recording nothing.
        void apply(const Edit& edit, bool redo);
        // What the stroke changed. No value, the layers put back, when the map ended as it began.
        [[nodiscard]] std::optional<Edit> takeEdit();

        content::MapDocument* m_data;
        LayerStack* m_layers;
        LayerStack m_layersBefore;
        const EditRules* m_rules;
        TeamNumbers* m_teams;
        std::shared_ptr<const Entities>* m_snapshot; // the document's entities as of its last step, or null
        Edit m_edit; // tiles in order of first write; the `after` states are filled by takeEdit()
        std::unordered_map<std::uint32_t, std::size_t> m_tileIndex; // tile -> place in m_edit.tiles
        std::unordered_map<std::uint32_t, VertexState> m_vertices;  // as before the stroke's first write
        sim::TerrainDirty m_written;                                // everything the stroke wrote
        Change m_change;
        HeightProgress m_heightProgress;
    };

}
