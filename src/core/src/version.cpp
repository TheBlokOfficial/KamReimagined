#include <kr/core/build_info.hpp>
#include <kr/core/version.hpp>

namespace kr::core {

    Version engineVersion() noexcept {
        return {build::kVersionMajor, build::kVersionMinor, build::kVersionPatch};
    }

    std::string_view engineName() noexcept {
        return "KaM Reimagined";
    }

    const char* versionLabel() noexcept {
        return build::kVersionLabel;
    }

}
