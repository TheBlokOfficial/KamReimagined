#pragma once

#include <kr/mapdoc/stroke.hpp>

namespace kr::mapdoc {

    // The teams the map's alliances amount to: players linked by alliances held both ways share a number,
    // counted from 1 in the order of each team's first player. A player linked to nobody has none.
    [[nodiscard]] TeamNumbers teamsOfAlliances(const content::MapDocument& document);

}
