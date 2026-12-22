#pragma once

#include <kr/content/world_assembly.hpp>

namespace kr::mapdoc {

    // The game rules an edit obeys. Borrowed: both outlive whatever holds this.
    struct EditRules {
        const content::SimData& sim;
        const content::ImportData& import;
    };

}
