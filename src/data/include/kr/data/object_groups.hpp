#pragma once

#include <kr/data/json.hpp>
#include <kr/data/map_elements.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

// The groups of map objects the map editor offers and scatters (assets_src/objects/object_groups.json).
namespace kr::data {

    // Which tiles a group may be scattered on: those of a listed terrain kind, walkable ones, or those a
    // road may be laid on.
    enum class ObjectGround : std::uint8_t { Kinds, Walkable, Roadable };

    struct ObjectGroup {
        std::vector<std::uint8_t> objects; // object ids; an id listed twice is drawn twice as often
        ObjectGround ground = ObjectGround::Kinds;
        std::vector<std::uint8_t> kinds; // terrain kind numbers, for ObjectGround::Kinds only

        friend bool operator==(const ObjectGroup&, const ObjectGroup&) = default;
    };

    // Flowers, mushrooms, stumps, deadwood, stones, bushes, cactus, ruins, in this order.
    inline constexpr std::size_t kObjectGroupCount = 8;

    struct ObjectGroups {
        std::array<ObjectGroup, kObjectGroupCount> groups;
        // By terrain kind number: the mix of objects that suits it, weighted as ObjectGroup::objects.
        // Empty: nothing suits the kind.
        std::array<std::vector<std::uint8_t>, 256> byKind;
        // Object ids drawn as a red no-entry sign: markers rather than scenery, which nothing in the object
        // definitions tells apart. They are not offered among the objects that belong to no group.
        std::vector<std::uint8_t> markers;
    };

    struct ObjectGroupsResult {
        ObjectGroups groups; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // `terrainKindCount` bounds the terrain kind numbers the file may list.
    [[nodiscard]] ObjectGroupsResult parseObjectGroups(std::string_view json,
                                                       std::size_t terrainKindCount = 256);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] ObjectGroupsResult readObjectGroups(const std::filesystem::path& path,
                                                      std::size_t terrainKindCount = 256);

    // Whether a map maker may place the object: it is drawn, is no falling tree, no crop, and neither the
    // invisible wall nor the object that clears a tile. A group or a mix may list ids that are not.
    [[nodiscard]] bool isPlaceableObject(const MapElements& elements, std::uint8_t id) noexcept;

}
