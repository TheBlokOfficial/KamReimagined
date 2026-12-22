#include <kr/core/build_label.hpp>
#include <kr/core/version.hpp>

namespace kr::core {

    const char* versionLabel() noexcept {
        return build::kVersionLabel;
    }

}
