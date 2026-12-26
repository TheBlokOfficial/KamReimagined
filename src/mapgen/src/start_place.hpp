#pragma once

#include "element.hpp"

#include <kr/mapdoc/stroke.hpp>

namespace kr::mapgen {

    // Gives every player their start: a finished storehouse with the starting wares, its entrance on the
    // start or as near as it may stand, a straight road out of the entrance and the crew beside it. Draws
    // nothing at random. A player with no such place near their start is left without anything.
    void layStartPlace(const ElementInput& in, mapdoc::Stroke& map);

}
