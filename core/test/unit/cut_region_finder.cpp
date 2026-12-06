#include <memory>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/cut_region_finder.hpp"

namespace {

// A body f(g(p0, h()), p1, r) over nodes: 1 = p0, 2 = h(), 3 = g(1, 2), 4 = p1, 5 = reference, 6 = f(3, 4, 5).
struct CutRegionFinderTest : public ::testing::Test {
    cut_region_finder sut;
    std::shared_ptr<const function_definition> named =
        std::make_shared<const function_definition>(function_definition{.name = "f", .function_type = nullptr,
                                                                        .callable = {}});
    body syntax{{nullptr, nullptr}};

    void SetUp() override {
        syntax.insert_node(1, node{.content = node::param{.index = 0}});
        syntax.insert_node(2, node{.content = node::call{.definition = named, .children = {}}});
        syntax.insert_node(3, node{.content = node::call{.definition = named, .children = {1, 2}}});
        syntax.insert_node(4, node{.content = node::param{.index = 1}});
        syntax.insert_node(5, node{.content = node::reference{.definition = named}});
        syntax.insert_node(6, node{.content = node::call{.definition = named, .children = {3, 4, 5}}});
        syntax.set_root(6);
    }
};

}

TEST_F(CutRegionFinderTest, WithNoFrontierTheInteriorIsTheWholeSubtreeParentsFirst) {
    const cut_region region = sut.find_region(cut{.body = &syntax, .root = 6, .frontier = {}});
    EXPECT_EQ(region.interior, (std::vector<node_id>{6, 3, 1, 2, 4, 5}));
    EXPECT_TRUE(region.edges.empty());
    EXPECT_TRUE(region.reads_arguments);
}

TEST_F(CutRegionFinderTest, TheWalkStopsAtTheFrontierWhichStaysOutside) {
    const cut_region region = sut.find_region(cut{.body = &syntax, .root = 6, .frontier = {3}});
    EXPECT_EQ(region.interior, (std::vector<node_id>{6, 4, 5}));
    EXPECT_EQ(region.edges, (std::vector<node_id>{3}));
}

TEST_F(CutRegionFinderTest, EdgesAreInTreeOrderWhateverTheFrontiersOrder) {
    const cut_region region = sut.find_region(cut{.body = &syntax, .root = 6, .frontier = {5, 4, 3}});
    EXPECT_EQ(region.edges, (std::vector<node_id>{3, 4, 5}));
    EXPECT_EQ(region.interior, (std::vector<node_id>{6}));
}

TEST_F(CutRegionFinderTest, ACutWithEveryLeafOutsideDoesNotReadArguments) {
    EXPECT_FALSE(sut.find_region(cut{.body = &syntax, .root = 6, .frontier = {3, 4, 5}}).reads_arguments);
    EXPECT_FALSE(sut.find_region(cut{.body = &syntax, .root = 3, .frontier = {1, 2}}).reads_arguments);
}

TEST_F(CutRegionFinderTest, AParamAConstantOrAReferenceInsideReadsArguments) {
    EXPECT_TRUE(sut.find_region(cut{.body = &syntax, .root = 6, .frontier = {3, 5}}).reads_arguments);
    EXPECT_TRUE(sut.find_region(cut{.body = &syntax, .root = 3, .frontier = {1}}).reads_arguments);
    EXPECT_TRUE(sut.find_region(cut{.body = &syntax, .root = 6, .frontier = {3, 4}}).reads_arguments);
}

TEST_F(CutRegionFinderTest, ACutCanBeOneLeaf) {
    const cut_region region = sut.find_region(cut{.body = &syntax, .root = 4, .frontier = {}});
    EXPECT_EQ(region.interior, (std::vector<node_id>{4}));
    EXPECT_TRUE(region.reads_arguments);
}

TEST_F(CutRegionFinderTest, AFrontierNodeOutsideTheSubtreeThrowsInDebug) {
    EXPECT_THROW(sut.find_region(cut{.body = &syntax, .root = 3, .frontier = {4}}), std::logic_error);
}

TEST_F(CutRegionFinderTest, ARootOnTheFrontierThrowsInDebug) {
    EXPECT_THROW(sut.find_region(cut{.body = &syntax, .root = 3, .frontier = {3}}), std::logic_error);
}
