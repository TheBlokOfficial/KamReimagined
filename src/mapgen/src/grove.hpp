#pragma once

#include "element.hpp"

#include <kr/mapdoc/stroke.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace kr::mapgen {

    // One wood of full-grown trees near every player's storehouse, or near their start when they have
    // none: broadleaf or conifer, loose or dense, on grass or cleared earth. A player's wood counts 4/5 to
    // 6/5 of GroveNumbers::startTrees, is nearer to their entrance than to any other, is in their walk area
    // and changes no walk area. Writes vertex kinds, tile styles, tree and small objects only. `calm` is each
    // player's calm ground as meadowCalm gives it; a wood avoids it where it can. A player for whom no place
    // serves gets no wood at all and one line in `failures`.
    void layGrove(const ElementInput& in, std::span<const std::uint8_t> calm, mapdoc::Stroke& map,
                  std::vector<std::string>& failures);

}
