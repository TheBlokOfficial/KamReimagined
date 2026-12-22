#pragma once

#include <kr/content/original_map.hpp>

namespace kr::content {

    // A map as a file of the project's own format holds it (kr_map.hpp).
    struct MapDocument {
        // The struct buildWorld takes. The format stores its terrain (without tile locks) and saved look; a
        // document with anything else set in it cannot be written.
        OriginalMap map;
    };

}
