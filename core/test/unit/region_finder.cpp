#include <memory>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/region_finder.hpp"

namespace {

// An expression f(g(p0, h()), p1, r) over nodes: 1 = p0, 2 = h(), 3 = g(1, 2), 4 = p1, 6 = a reference, 5 = f(3, 4, 6).
struct RegionFinderTest : public ::testing::Test {
    region_finder sut;
    std::shared_ptr<const function_definition> named = std::make_shared<const function_definition>(
        function_definition{.name = "f", .function_type = nullptr, .callable = {}, .expression = nullptr});
    expression searched_expression{.parameter_types = {nullptr, nullptr}, .root = 5, .nodes = {}};

    void SetUp() override {
        searched_expression.nodes.emplace(1, node{.content = node::param{.index = 0}});
        searched_expression.nodes.emplace(2, node{.content = node::call{.definition = named, .children = {}}});
        searched_expression.nodes.emplace(3, node{.content = node::call{.definition = named, .children = {1, 2}}});
        searched_expression.nodes.emplace(4, node{.content = node::param{.index = 1}});
        searched_expression.nodes.emplace(5,
                                          node{.content = node::call{.definition = named, .children = {3, 4, 6}}});
        searched_expression.nodes.emplace(6, node{.content = node::reference{.definition = named}});
    }
    cut make_cut(node_id root, std::vector<node_id> frontier) {
        return cut{.expression = &searched_expression, .root = root, .frontier = frontier};
    }
};

}

TEST_F(RegionFinderTest, ACutWithNoLeafInsideHasItsRootAsInteriorAndItsFrontierAsEdges) {
    EXPECT_EQ(sut.find_region(make_cut(3, {1, 2})),
              (cut_region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false}));
}

TEST_F(RegionFinderTest, EdgesComeLeftToRightWhateverTheFrontiersOrder) {
    EXPECT_EQ(sut.find_region(make_cut(3, {2, 1})).edges, (std::vector<node_id>{1, 2}));
}

TEST_F(RegionFinderTest, TheInteriorListsEachNodeBeforeItsChildren) {
    EXPECT_EQ(sut.find_region(make_cut(5, {1, 2, 4, 6})).interior, (std::vector<node_id>{5, 3}));
}

TEST_F(RegionFinderTest, AParamInsideMakesTheCutReadTheArguments) {
    EXPECT_EQ(sut.find_region(make_cut(3, {2})),
              (cut_region{.interior = {3, 1}, .edges = {2}, .reads_arguments = true}));
}

TEST_F(RegionFinderTest, ACallWithNoChildrenInsideMakesTheCutReadTheArguments) {
    EXPECT_EQ(sut.find_region(make_cut(3, {1})),
              (cut_region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true}));
}

TEST_F(RegionFinderTest, AReferenceInsideMakesTheCutReadTheArguments) {
    EXPECT_EQ(sut.find_region(make_cut(5, {3, 4})),
              (cut_region{.interior = {5, 6}, .edges = {3, 4}, .reads_arguments = true}));
}

TEST_F(RegionFinderTest, ACutOfOneLeafReadsTheArgumentsAndHasNoEdges) {
    EXPECT_EQ(sut.find_region(make_cut(4, {})),
              (cut_region{.interior = {4}, .edges = {}, .reads_arguments = true}));
}

TEST_F(RegionFinderTest, ACutWithNoFrontierCoversEverythingUnderItsRoot) {
    EXPECT_EQ(sut.find_region(make_cut(5, {})),
              (cut_region{.interior = {5, 3, 1, 2, 4, 6}, .edges = {}, .reads_arguments = true}));
}

#ifdef DEBUG
TEST_F(RegionFinderTest, AFrontierHoldingTheRootIsRejected) {
    EXPECT_THROW(sut.find_region(make_cut(3, {3})), std::logic_error);
}

TEST_F(RegionFinderTest, AFrontierNodeNotUnderTheRootIsRejected) {
    EXPECT_THROW(sut.find_region(make_cut(3, {1, 4})), std::logic_error);
}
#endif
