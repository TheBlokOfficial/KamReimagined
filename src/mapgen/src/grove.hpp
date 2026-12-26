#pragma once

#include "element.hpp"

#include <kr/mapdoc/stroke.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace kr::mapgen {

    // One dense wood of full-grown trees on a patch of forest floor near every player's storehouse, or near
    // their start when they have none. A player's wood counts 4/5 to 6/5 of GroveNumbers::startTrees, is
    // nearer to their entrance than to any other, is in their walk area and changes no walk area. Writes
    // vertex kinds, tile styles and tree objects only. `calm` is each player's calm ground as meadowCalm
    // gives it; a wood avoids it where it can. A player for whom no place serves gets no wood at all and one
    // line in `failures`.
    void layGrove(const ElementInput& in, std::span<const std::uint8_t> calm, mapdoc::Stroke& map,
                  std::vector<std::string>& failures);

}
