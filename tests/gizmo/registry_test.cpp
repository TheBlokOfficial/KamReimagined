#include <kr/gizmo/registry.hpp>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("the registry revision changes only when a layer is switched", "[gizmo]") {
    kr::gizmo::Registry registry = kr::gizmo::makeStandardRegistry();
    const std::uint32_t initial = registry.revision();
    CHECK_FALSE(registry.enabled("passability.walk"));

    CHECK_FALSE(registry.setEnabled("passability.unknown", true));
    CHECK(registry.setEnabled("passability.walk", false));
    CHECK(registry.revision() == initial);

    CHECK(registry.setEnabled("passability.walk", true));
    CHECK(registry.enabled("passability.walk"));
    CHECK(registry.revision() != initial);
}
