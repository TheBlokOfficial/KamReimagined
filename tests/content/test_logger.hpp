#pragma once

#include <kr/core/logger.hpp>

#include <memory>
#include <vector>

namespace kr::content::testing {

    // A logger without sinks, for tests that only need somewhere to send the warnings of the code under
    // test.
    inline kr::core::Logger& testLogger() {
        static kr::core::Logger logger(kr::core::LogLevel::Debug, {});
        return logger;
    }

}
