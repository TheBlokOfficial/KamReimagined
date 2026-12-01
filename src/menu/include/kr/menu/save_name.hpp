#pragma once

#include <string_view>

namespace kr::menu {

    // Whether a name may be given to a hand-made save: not empty, no leading or trailing space, none of the
    // characters Windows refuses in a file name (and no control character or char 176), no trailing dot, not
    // a reserved device name (CON, PRN, AUX, NUL, COM1-9, LPT1-9) and not an autosave stem (`autosave`,
    // `autosaveNN`), because the autosave rotation renames and deletes those files.
    [[nodiscard]] bool isValidSaveName(std::string_view name) noexcept;

}
