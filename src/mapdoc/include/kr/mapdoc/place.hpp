#pragma once

#include <kr/content/map_document.hpp>
#include <kr/mapdoc/stroke.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>

// Placing and erasing what stands on a map. `display` is DisplayWorld::world() of the edited document,
// brought up to date with the changes its strokes handed out; after a house is placed it must be brought up
// to date again before the next house is checked. A function that returns false has written nothing.
namespace kr::mapdoc {

    // Whether a unit of the document, on its own or in a group, stands on `tile`.
    [[nodiscard]] bool unitOn(const content::MapDocument& document, sim::TilePos tile);

    // Whether a finished house of `type` for `player` fits with its entrance on `entrance`: the match's
    // building rules with every house type released, and no unit or field on its plan.
    [[nodiscard]] bool canPlaceHouse(const content::MapDocument& document, const sim::World& display,
                                     std::uint8_t player, std::uint8_t type, sim::TilePos entrance);
    // Places the house, empty, when canPlaceHouse: the ground is flattened as a finished build leaves it,
    // the objects on the plan go and the entrance gets a road.
    bool placeHouse(Stroke& stroke, const sim::World& display, std::uint8_t player, std::uint8_t type,
                    sim::TilePos entrance);

    // Lays a road where the match would let `player` plan one and no unit stands. A field there is erased;
    // the ground is flattened and the objects a built road removes go.
    bool placeRoad(Stroke& stroke, const sim::World& display, std::uint8_t player, sim::TilePos tile);

    // Sows a field or vineyard of growth stage `stage`, an index into the kind's stages in the game data,
    // where the match would let `player` plan one and no unit stands. On a field of the same kind only the
    // stage changes, and the result is true also when it has that stage already. False for a stage out of
    // range.
    bool placeField(Stroke& stroke, const sim::World& display, std::uint8_t player, sim::TilePos tile,
                    sim::FieldKind kind, std::uint8_t stage);

    enum class EraseKind : std::uint8_t { Nothing, House, Field, Road };

    struct EraseTarget {
        EraseKind kind = EraseKind::Nothing;
        std::size_t index = 0; // of a house or field in the document's list
    };

    // What eraseAt() would take from `tile`: the house whose plan covers it, else its field, else its road.
    [[nodiscard]] EraseTarget eraseTargetAt(const content::MapDocument& document, const sim::World& display,
                                            sim::TilePos tile);
    // Erases that. A house leaves the flattened ground and its entrance road; a field leaves its overlay
    // and takes its object and saved picture with it. False when there is nothing to erase.
    bool eraseAt(Stroke& stroke, const sim::World& display, sim::TilePos tile);

}
