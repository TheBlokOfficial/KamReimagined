#pragma once

#include <kr/content/kr_map.hpp>
#include <kr/data/json.hpp>

#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The sections of a .krmap file that describe what is on the map, and the checks of what they hold.
namespace kr::content::detail {

    // The top-level keys readSections() reads and writeSections() writes.
    [[nodiscard]] bool isSectionKey(std::string_view key) noexcept;

    // Writes every section into the writer's open root object. Precondition: checkContent() found nothing.
    void writeSections(data::JsonWriter& writer, const MapDocument& document, const KrMapRules& rules);

    // Fills `document` (all but terrain and look) from the root object. Checks shape, types, keys and list
    // lengths; whether the values fit the map is checkContent()'s. The first problem ends the read.
    [[nodiscard]] std::optional<MapIssue> readSections(const data::JsonValue& root, const KrMapRules& rules,
                                                       MapDocument& document);

    // Fills the texts, flags, fight flag, locations, player colours, cameras and alliances of `document`
    // from the root object, and checks the texts and the default location. The first problem ends the read.
    [[nodiscard]] std::optional<MapIssue> readSummarySections(const data::JsonValue& root,
                                                              std::span<const data::Rgb8> playerColors,
                                                              MapDocument& document);

    // Appends an issue for every value of `document`, terrain and look aside, that a file may not hold.
    void checkContent(const MapDocument& document, const KrMapRules& rules, std::vector<MapIssue>& issues);

}
