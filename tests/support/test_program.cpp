// What every test executable needs in place of the shipped programs' own parts.

#include <kr/core/version.hpp>

namespace kr::core {

    // The commit is left out on purpose: a test that read it would have to be relinked after every commit.
    const char* versionLabel() noexcept {
        return "test build";
    }

}
