#include <kr/data/own_texts.hpp>
#include <kr/gizmo/registry.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

TEST_CASE("every title, name and legend word of the standard layers is an own text", "[gizmo]") {
    const auto texts =
        kr::data::readOwnTexts(std::filesystem::path(KR_TEXTS_ASSETS_DIR) / "ui_texts.json", {"eng"});
    REQUIRE(texts.ok());
    const kr::data::TextLibrary& library = texts.libraries[0];
    const kr::gizmo::Registry registry = kr::gizmo::makeStandardRegistry();
    for (const auto& layer : registry.layers()) {
        const kr::gizmo::LayerInfo& info = layer->info();
        INFO(info.id);
        CHECK(library.find(info.name) != nullptr);
        CHECK(library.find(info.group) != nullptr);
        for (const kr::gizmo::LegendEntry& entry : info.legend) {
            CHECK((entry.name == 0 || library.find(entry.name) != nullptr));
        }
    }
}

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
