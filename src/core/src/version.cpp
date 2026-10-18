#include <kr/core/version.hpp>

namespace kr::core {

    Version engineVersion() noexcept {
        return {0, 0, 1};
    }

    std::string_view engineName() noexcept {
        return "KaM Reimagined";
    }

}
