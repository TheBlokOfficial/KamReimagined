#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/sim/tree_growth.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

// Kinds and tree types from economy-trees.md §1.5 / KM_Terrain.pas:2966-2996.
TEST_CASE("TreeRules gives the type of the first corner pair sharing a tree type", "[sim][trees]") {
    const std::vector<kr::data::TreeSpecies> species(13);
    const std::vector<kr::data::SaplingSet> saplings{{.kinds = {1, 2, 3, 5, 8, 15}, .species = {0, 1, 2}},
                                                     {.kinds = {6, 7}, .species = {6, 7}},
                                                     {.kinds = {9, 10, 11, 16, 23}, .species = {8, 9}}};
    const std::array<kr::data::MapElement, kr::data::kMapElementCount> elements{};
    const kr::sim::TreeRules rules(species, kr::data::TreeAges{}, saplings, elements);
    constexpr kr::sim::TreeType kGrass = 1;
    constexpr kr::sim::TreeType kYellowGrass = 2;
    constexpr kr::sim::TreeType kDirt = 3;

    CHECK(rules.treeTypeOf({1, 2, 4, 27}) == kGrass); // grass + moss, coast sand and water give none
    CHECK(rules.treeTypeOf({27, 7, 13, 6}) == kYellowGrass);
    CHECK(rules.treeTypeOf({9, 1, 8, 10}) == kDirt);                 // pair (0,3) comes before pair (1,2)
    CHECK(rules.treeTypeOf({1, 9, 6, 4}) == kr::sim::kNoTreeType);   // three types, no pair
    CHECK(rules.treeTypeOf({4, 4, 13, 19}) == kr::sim::kNoTreeType); // a pair of a kind without a type
}
