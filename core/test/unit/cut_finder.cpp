#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_finder.hpp"

namespace {

using ::testing::_;
using ::testing::IsEmpty;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindExpressions {
    MOCK_METHOD(std::vector<expression*>, find_expressions, (expression&, const std::vector<node_id>&), (const));
};

// The model is f(g(x0), x0): node 1 is f(2, 3), 2 is g(4), 3 and 4 read x0. The helper is h(x0): node 10 is h(11),
// 11 reads x0. The finder finds only the model unless a test says otherwise.
struct CutFinderTest : public ::testing::Test {
    NiceMock<MockFindExpressions> find_expressions;
    cut_finder<NiceMock<MockFindExpressions>> sut{find_expressions};

    std::shared_ptr<const function_definition> f = make_definition("f");
    std::shared_ptr<const function_definition> g = make_definition("g");
    std::shared_ptr<const function_definition> h = make_definition("h");
    expression model{.parameter_types = {nullptr},
                     .root = 1,
                     .nodes = {{1, make_call(f, {2, 3})},
                               {2, make_call(g, {4})},
                               {3, node{.content = node::param{.index = 0}}},
                               {4, node{.content = node::param{.index = 0}}}}};
    expression helper{.parameter_types = {nullptr},
                      .root = 10,
                      .nodes = {{10, make_call(h, {11})}, {11, node{.content = node::param{.index = 0}}}}};

    void SetUp() override {
        ON_CALL(find_expressions, find_expressions(_, _)).WillByDefault(Return(std::vector<expression*>{&model}));
    }
    static std::shared_ptr<const function_definition> make_definition(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    static node make_call(std::shared_ptr<const function_definition> called, std::vector<node_id> children) {
        return node{.content = node::call{.definition = std::move(called), .children = std::move(children)}};
    }
    cut make_cut(expression& in, node_id root, std::vector<node_id> frontier) {
        return cut{.expression = &in, .root = root, .frontier = std::move(frontier)};
    }
};

}

TEST_F(CutFinderTest, TheModelAndEveryExpressionItReachesAreSearched) {
    EXPECT_CALL(find_expressions, find_expressions(Ref(model), IsEmpty()))
        .WillOnce(Return(std::vector<expression*>{&model}));
    sut.find_cuts(model, 4, 16);
}

TEST_F(CutFinderTest, EachCallWithChildrenRootsItsWholeSubtreeThenItsSmallCuts) {
    EXPECT_EQ(sut.find_cuts(model, 4, 16),
              (std::vector<cut>{make_cut(model, 1, {}), make_cut(model, 1, {3, 2}), make_cut(model, 1, {3, 4}),
                                make_cut(model, 1, {3}), make_cut(model, 1, {2}), make_cut(model, 1, {4}),
                                make_cut(model, 2, {}), make_cut(model, 2, {4})}));
}

TEST_F(CutFinderTest, TheDefaultLimitsAreFourNodesAndSixteenCutsPerRoot) {
    EXPECT_EQ(sut.find_cuts(model), sut.find_cuts(model, 4, 16));
}

TEST_F(CutFinderTest, ASmallCutHoldsNoMoreNodesThanTheMaximumSize) {
    EXPECT_EQ(sut.find_cuts(model, 2, 16),
              (std::vector<cut>{make_cut(model, 1, {}), make_cut(model, 1, {3, 2}), make_cut(model, 1, {3, 4}),
                                make_cut(model, 1, {2}), make_cut(model, 2, {}), make_cut(model, 2, {4})}));
}

TEST_F(CutFinderTest, WithAMaximumSizeOfOneASmallCutIsItsRootAlone) {
    EXPECT_EQ(sut.find_cuts(model, 1, 16),
              (std::vector<cut>{make_cut(model, 1, {}), make_cut(model, 1, {3, 2}), make_cut(model, 2, {}),
                                make_cut(model, 2, {4})}));
}

TEST_F(CutFinderTest, EachRootHasAtMostTheMaximumSmallCutsBesidesItsWholeSubtree) {
    EXPECT_EQ(sut.find_cuts(model, 4, 2),
              (std::vector<cut>{make_cut(model, 1, {}), make_cut(model, 1, {3, 2}), make_cut(model, 1, {3, 4}),
                                make_cut(model, 2, {}), make_cut(model, 2, {4})}));
}

TEST_F(CutFinderTest, WithNoSmallCutsAllowedOnlyWholeSubtreesAreFound) {
    EXPECT_EQ(sut.find_cuts(model, 4, 0), (std::vector<cut>{make_cut(model, 1, {}), make_cut(model, 2, {})}));
}

TEST_F(CutFinderTest, CutsOfEveryReachedExpressionAreFoundInTheFindersOrder) {
    ON_CALL(find_expressions, find_expressions(_, _)).WillByDefault(Return(std::vector<expression*>{&helper, &model}));
    const std::vector<cut> found = sut.find_cuts(model, 4, 0);
    EXPECT_EQ(found,
              (std::vector<cut>{make_cut(helper, 10, {}), make_cut(model, 1, {}), make_cut(model, 2, {})}));
}

TEST_F(CutFinderTest, LeavesRootNoCut) {
    expression leaves{.parameter_types = {},
                      .root = 20,
                      .nodes = {{20, make_call(f, {})},
                                {21, node{.content = node::reference{.definition = g}}},
                                {22, node{.content = node::param{.index = 0}}}}};
    ON_CALL(find_expressions, find_expressions(_, _)).WillByDefault(Return(std::vector<expression*>{&leaves}));
    EXPECT_TRUE(sut.find_cuts(leaves, 4, 16).empty());
}
