#pragma once

#include <filesystem>

namespace tool {

    // Composes layouts for a fixed set of settings and writes their contact sheets into `out`:
    // layout-forms-cases.png, three seeds of each size and player count, and layout-forms-24.png, 24
    // small thumbnails of one setting. Prints each layout's time and failures. False when a sheet could
    // not be written.
    bool writeLayoutSheets(const std::filesystem::path& out);

}
