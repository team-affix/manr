#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/cut_overlap_detector.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"

namespace {

// `model` is 1 = g(2, 3), 2 = g(4, 5), 3 = g(5, 6), 4 = g(), 5 = param 0, 6 = g(7, 5), 7 = g(): node 5, a param, and
// the calls with no children are leaves. `helper` is another expression: 20 = g(21), 21 = param 0.
struct CutOverlapDetectorTest : public ::testing::Test {
    cut_overlap_detector sut;
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1,
                     .roots = {1},
                     .nodes = {{1, make_call({2, 3})},
                               {2, make_call({4, 5})},
                               {3, make_call({5, 6})},
                               {4, make_call({})},
                               {5, node{.content = node::param{.index = 0}}},
                               {6, make_call({7, 5})},
                               {7, make_call({})}}};
    expression helper{.parameter_count = 1,
                      .roots = {20},
                      .nodes = {{20, make_call({21})}, {21, node{.content = node::param{.index = 0}}}}};

    node make_call(std::vector<node_id> children) const {
        return node{.content = node::call{.definition = g, .children = std::move(children)}};
    }
    traced_cut make_traced(expression& e, node_id root, std::vector<node_id> interior,
                           std::vector<node_id> edges) const {
        return traced_cut{.cut = cut{.expression = &e, .root = root, .frontier = edges},
                          .region = cut_region{.interior = std::move(interior), .edges = edges, .reads_arguments = false},
                          .signature = function_signature{.parameter_count = edges.size()},
                          .rows = {}};
    }
};

}

TEST_F(CutOverlapDetectorTest, CutsThatShareNoNodeDoNotOverlap) {
    const traced_cut first = make_traced(model, 2, {2, 4}, {5});
    const traced_cut second = make_traced(model, 6, {6, 7}, {5});
    EXPECT_FALSE(sut.detect_overlap(first, second));
}

TEST_F(CutOverlapDetectorTest, CutsThatShareACallWithChildrenOverlap) {
    const traced_cut first = make_traced(model, 1, {1, 3}, {2, 5, 6});
    const traced_cut second = make_traced(model, 3, {3, 6}, {5, 7});
    EXPECT_TRUE(sut.detect_overlap(first, second));
    EXPECT_TRUE(sut.detect_overlap(second, first));
}

TEST_F(CutOverlapDetectorTest, CutsThatShareOnlyAParamDoNotOverlap) {
    const traced_cut first = make_traced(model, 2, {2, 4, 5}, {});
    const traced_cut second = make_traced(model, 6, {6, 7, 5}, {});
    EXPECT_FALSE(sut.detect_overlap(first, second));
}

TEST_F(CutOverlapDetectorTest, CutsThatShareOnlyACallWithNoChildrenDoNotOverlap) {
    const traced_cut first = make_traced(model, 6, {6, 7}, {5});
    const traced_cut second = make_traced(model, 7, {7}, {});
    EXPECT_FALSE(sut.detect_overlap(first, second));
}

TEST_F(CutOverlapDetectorTest, ACutWhoseRootIsTheOthersInputOverlapsItEitherWayRound) {
    const traced_cut above = make_traced(model, 3, {3}, {5, 6});
    const traced_cut below = make_traced(model, 6, {6, 7}, {5});
    EXPECT_TRUE(sut.detect_overlap(above, below));
    EXPECT_TRUE(sut.detect_overlap(below, above));
}

TEST_F(CutOverlapDetectorTest, CutsOfTwoExpressionsDoNotOverlap) {
    const traced_cut first = make_traced(model, 2, {2, 4}, {5});
    const traced_cut second = make_traced(helper, 20, {20}, {21});
    EXPECT_FALSE(sut.detect_overlap(first, second));
    EXPECT_FALSE(sut.detect_overlap(second, first));
}
