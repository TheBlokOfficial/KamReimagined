#include <kr/core/version.hpp>

#include <kr/core/build_info.hpp>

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
