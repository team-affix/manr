#include <stdexcept>
#include <gtest/gtest.h>
#include "infrastructure/cut_input_finder.hpp"

namespace {

struct CutInputFinderTest : public ::testing::Test {
    cut_input_finder sut;
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition four{
        .name = "4",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition body{
        .name = "model",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = body_id{0},
    };

    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
    node literal{.content = node::call{.definition = &four, .children = {}}};
    node x_plus_y{.content = node::call{.definition = &add, .children = {&x, &y}}};
    node x_plus_4{.content = node::call{.definition = &add, .children = {&x, &literal}}};
    node top{.content = node::call{.definition = &add, .children = {&x_plus_y, &x_plus_4}}};
};

}

TEST_F(CutInputFinderTest, ACutWholeDownToTheLeavesReadsOnlyTheArguments) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &top, .frontier = {}});
    EXPECT_TRUE(found.edges.empty());
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ACutWhoseEdgesAreAllSeveredReadsNoArguments) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &top, .frontier = {&x_plus_y, &x_plus_4}});
    EXPECT_EQ(found.edges, (std::vector<const node*>{&x_plus_y, &x_plus_4}));
    EXPECT_FALSE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, AMixedCutReadsItsEdgesAndTheArguments) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &top, .frontier = {&x_plus_y}});
    EXPECT_EQ(found.edges, (std::vector<const node*>{&x_plus_y}));
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ALoneConstantIsALeafAndReadsTheArguments) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &literal, .frontier = {}});
    EXPECT_TRUE(found.edges.empty());
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ALoneParamIsALeafAndReadsTheArguments) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &y, .frontier = {}});
    EXPECT_TRUE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, SeveringTheEdgeToAParamMakesItAnExplicitInput) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &x_plus_y, .frontier = {&x, &y}});
    EXPECT_EQ(found.edges, (std::vector<const node*>{&x, &y}));
    EXPECT_FALSE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, EdgesAreOrderedByFirstReachLeftToRightNotByFrontierOrder) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &top, .frontier = {&literal, &y, &x}});
    EXPECT_EQ(found.edges, (std::vector<const node*>{&x, &y, &literal}));
}

TEST_F(CutInputFinderTest, AFrontierNodeReachedTwiceIsOneInput) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &top, .frontier = {&x, &y, &literal}});
    EXPECT_EQ(found.edges, (std::vector<const node*>{&x, &y, &literal}));
}

TEST_F(CutInputFinderTest, AFrontierNodeTheWalkNeverReachesIsNoInput) {
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &x_plus_y, .frontier = {&x, &y, &literal}});
    EXPECT_EQ(found.edges, (std::vector<const node*>{&x, &y}));
}

TEST_F(CutInputFinderTest, ACallToABodyWithChildrenIsWalkedThroughItsArgumentsOnly) {
    function_definition helper{
        .name = "helper",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = body_id{3},
    };
    const node call{.content = node::call{.definition = &helper, .children = {&x_plus_y}}};
    const cut_inputs found = sut.find_inputs(cut{.body = &body, .top = &call, .frontier = {&x_plus_y}});
    EXPECT_EQ(found.edges, (std::vector<const node*>{&x_plus_y}));
    EXPECT_FALSE(found.reads_arguments);
}

TEST_F(CutInputFinderTest, ATopOnItsOwnFrontierThrowsInDebug) {
    EXPECT_THROW(sut.find_inputs(cut{.body = &body, .top = &top, .frontier = {&top}}), std::logic_error);
}
