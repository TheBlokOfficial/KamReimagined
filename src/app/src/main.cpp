#include <kr/core/version.hpp>

#include <cstdio>

int main()
{
    const auto version = kr::core::engineVersion();
    std::printf("%.*s %d.%d.%d\n", static_cast<int>(kr::core::engineName().size()),
                kr::core::engineName().data(), version.major, version.minor, version.patch);
    return 0;
}
