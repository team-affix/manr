#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/gain_finder.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetCallers {
    MOCK_METHOD(size_t, get_callers, (const expression*), (const));
};

// The model is f(g(zero), x0, x0): node 10 is f(11, 12, 13), 11 is g(14), 14 is zero(), 12 and 13 read x0. The cut
// is rooted at 10 with frontier {11, 12}: its interior is {10, 13}, its edges 11 (a call, whose subtree is {11, 14})
// and 12 (a param), and it reads the arguments. A candidate takes (edge 11, edge 12, x0). A test may make node 13 or
// 14 call a helper instead. The helpers: `three` (3 nodes, calling primitives alone), `four` (4 nodes, the same) and
// `outer` (3 nodes, one of them a call of `four`). By default no expression has a caller.
struct GainFinderTest : public ::testing::Test {
    NiceMock<MockGetCallers> get_callers;
    gain_finder<NiceMock<MockGetCallers>> sut{get_callers};

    std::shared_ptr<const function_definition> f = make_definition("f", nullptr);
    std::shared_ptr<const function_definition> g = make_definition("g", nullptr);
    std::shared_ptr<const function_definition> h = make_definition("h", nullptr);
    std::shared_ptr<const function_definition> zero = make_definition("zero", nullptr);
    expression model{.parameter_count = 1,
                     .roots = {10},
                     .nodes = {{10, make_call(f, {11, 12, 13})},
                               {11, make_call(g, {14})},
                               {12, make_param(0)},
                               {13, make_param(0)},
                               {14, make_call(zero, {})}}};
    traced_cut traced{.cut = cut{.expression = &model, .root = 10, .frontier = {11, 12}},
                      .region = cut_region{.interior = {10, 13}, .edges = {11, 12}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 3},
                      .rows = {}};
    std::shared_ptr<const function_definition> three = make_definition(
        "three", std::make_shared<expression>(expression{.parameter_count = 0,
                                                         .roots = {30},
                                                         .nodes = {{30, make_call(f, {31, 32})},
                                                                   {31, make_call(zero, {})},
                                                                   {32, make_call(zero, {})}}}));
    std::shared_ptr<const function_definition> four = make_definition(
        "four", std::make_shared<expression>(expression{.parameter_count = 0,
                                                        .roots = {40},
                                                        .nodes = {{40, make_call(f, {41, 42, 43})},
                                                                  {41, make_call(zero, {})},
                                                                  {42, make_call(zero, {})},
                                                                  {43, make_call(zero, {})}}}));
    std::shared_ptr<const function_definition> outer = make_definition(
        "outer", std::make_shared<expression>(expression{.parameter_count = 0,
                                                         .roots = {50},
                                                         .nodes = {{50, make_call(f, {51, 52})},
                                                                   {51, make_call(zero, {})},
                                                                   {52, make_call(four, {})}}}));

    void SetUp() override {
        ON_CALL(get_callers, get_callers(_)).WillByDefault(Return(0));
    }
    static std::shared_ptr<const function_definition> make_definition(const char* name,
                                                                      std::shared_ptr<expression> defined) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 0, .callable = {}, .expression = defined});
    }
    static node make_call(std::shared_ptr<const function_definition> called, std::vector<node_id> children) {
        return node{.content = node::call{.definition = std::move(called), .children = std::move(children)}};
    }
    static node make_param(size_t index) {
        return node{.content = node::param{.index = index}};
    }
    // A candidate called(x<read>, ...) over (edge 11, edge 12, x0), its call node 100 and its params 101, 102, ...
    std::shared_ptr<const function_definition> make_candidate(std::shared_ptr<const function_definition> called,
                                                              std::vector<size_t> read) {
        std::map<node_id, node> nodes;
        std::vector<node_id> children;
        for (size_t index = 0; index < read.size(); ++index) {
            children.push_back(101 + index);
            nodes.emplace(101 + index, make_param(read[index]));
        }
        nodes.emplace(100, make_call(std::move(called), children));
        return make_definition("candidate", std::make_shared<expression>(expression{
                                                .parameter_count = 3,
                                                .roots = {100},
                                                .nodes = std::move(nodes)}));
    }
};

}

TEST_F(GainFinderTest, APrimitiveCandidateGivesNothing) {
    EXPECT_CALL(get_callers, get_callers(_)).Times(0);
    EXPECT_FALSE(sut.find_gain(traced, *zero, model).has_value());
}

TEST_F(GainFinderTest, TheInteriorGoesAndTheCandidatesNodesComeWithEachEdgeReadOnceInPlace) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1}), model), std::optional<long long>(2 - 1));
}

TEST_F(GainFinderTest, AnUnreadEdgesWholeSubtreeGoes) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {1}), model), std::optional<long long>(4 - 1));
}

TEST_F(GainFinderTest, AnUnreadParamEdgeGoesAlone) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0}), model), std::optional<long long>(3 - 1));
}

TEST_F(GainFinderTest, EachExtraReadOfAParamEdgeCostsOneCopyOfIt) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1, 1, 1}), model), std::optional<long long>(2 - 1 - 2));
}

TEST_F(GainFinderTest, AnExtraReadOfAnEdgeThatIsNotAParamGivesNothing) {
    EXPECT_CALL(get_callers, get_callers(_)).Times(0);
    EXPECT_FALSE(sut.find_gain(traced, *make_candidate(h, {0, 0, 1}), model).has_value());
}

TEST_F(GainFinderTest, EachReadOfAnArgumentCostsAParamNode) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1, 2}), model), std::optional<long long>(2 - 1 - 1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1, 2, 2}), model), std::optional<long long>(2 - 1 - 2));
}

TEST_F(GainFinderTest, AnUnreadArgumentCostsNothing) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1}), model), std::optional<long long>(1));
}

TEST_F(GainFinderTest, CallsOfPrimitivesAloneAskForNoCallers) {
    EXPECT_CALL(get_callers, get_callers(_)).Times(0);
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {1}), model), std::optional<long long>(4 - 1));
}

TEST_F(GainFinderTest, AHelperWhoseLastCallIsRemovedGoesWithItsNodes) {
    model.nodes.at(13) = make_call(three, {});
    EXPECT_CALL(get_callers, get_callers(three->expression.get())).WillRepeatedly(Return(1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1}), model), std::optional<long long>(1 + 3));
}

TEST_F(GainFinderTest, AHelperCalledUnderAnUnreadEdgeGoesWithTheEdgesSubtree) {
    model.nodes.at(14) = make_call(three, {});
    ON_CALL(get_callers, get_callers(three->expression.get())).WillByDefault(Return(1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {1}), model), std::optional<long long>(4 - 1 + 3));
}

TEST_F(GainFinderTest, AHelperStillCalledElsewhereCountsNothing) {
    model.nodes.at(13) = make_call(three, {});
    ON_CALL(get_callers, get_callers(three->expression.get())).WillByDefault(Return(2));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1}), model), std::optional<long long>(1));
}

TEST_F(GainFinderTest, AHelperCalledTwiceInTheRemovedPartAloneGoesOnce) {
    model.nodes.at(13) = make_call(three, {});
    model.nodes.at(14) = make_call(three, {});
    ON_CALL(get_callers, get_callers(three->expression.get())).WillByDefault(Return(2));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {1}), model), std::optional<long long>(4 - 1 + 3));
}

TEST_F(GainFinderTest, AHelperTheCandidateBringsCountsAsLoss) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(four, {0, 1}), model), std::optional<long long>(1 - 4));
}

TEST_F(GainFinderTest, AHelperTheCandidateCallsTwiceIsBroughtOnce) {
    const std::shared_ptr<const function_definition> candidate = make_definition(
        "candidate", std::make_shared<expression>(expression{.parameter_count = 3,
                                                             .roots = {100},
                                                             .nodes = {{100, make_call(h, {101, 102, 103, 104})},
                                                                       {101, make_param(0)},
                                                                       {102, make_param(1)},
                                                                       {103, make_call(four, {})},
                                                                       {104, make_call(four, {})}}}));
    EXPECT_EQ(sut.find_gain(traced, *candidate, model), std::optional<long long>(2 - 3 - 4));
}

TEST_F(GainFinderTest, AHelperTheModelAlreadyCallsCountsNothingWhenTheCandidateBringsIt) {
    ON_CALL(get_callers, get_callers(four->expression.get())).WillByDefault(Return(1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(four, {0, 1}), model), std::optional<long long>(1));
}

TEST_F(GainFinderTest, AHelperTheRemovedPartAloneCalledButTheCandidateBringsAgainNetsOut) {
    model.nodes.at(13) = make_call(four, {});
    ON_CALL(get_callers, get_callers(four->expression.get())).WillByDefault(Return(1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(four, {0, 1}), model), std::optional<long long>(1));
}

TEST_F(GainFinderTest, AHelperGoneTakesTheHelpersOnlyItCalledWithIt) {
    model.nodes.at(13) = make_call(outer, {});
    ON_CALL(get_callers, get_callers(outer->expression.get())).WillByDefault(Return(1));
    ON_CALL(get_callers, get_callers(four->expression.get())).WillByDefault(Return(1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1}), model), std::optional<long long>(1 + 3 + 4));
}

TEST_F(GainFinderTest, AHelperGoneLeavesAHelperItCalledThatIsCalledElsewhere) {
    model.nodes.at(13) = make_call(outer, {});
    ON_CALL(get_callers, get_callers(outer->expression.get())).WillByDefault(Return(1));
    ON_CALL(get_callers, get_callers(four->expression.get())).WillByDefault(Return(2));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(h, {0, 1}), model), std::optional<long long>(1 + 3));
}

TEST_F(GainFinderTest, AHelperBroughtBringsTheHelpersItCallsThatNothingReached) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(outer, {0, 1}), model), std::optional<long long>(1 - 3 - 4));
}

TEST_F(GainFinderTest, AHelperBroughtThatCallsAHelperTheModelReachesBringsItAlone) {
    ON_CALL(get_callers, get_callers(four->expression.get())).WillByDefault(Return(1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(outer, {0, 1}), model), std::optional<long long>(1 - 3));
}

TEST_F(GainFinderTest, AHelperBroughtKeepsAHelperItCallsThatTheRemovedPartCalledLast) {
    // The removed part's call of four was its last, but the brought outer calls four too.
    model.nodes.at(13) = make_call(four, {});
    ON_CALL(get_callers, get_callers(four->expression.get())).WillByDefault(Return(1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate(outer, {0, 1}), model), std::optional<long long>(1 - 3));
}

TEST_F(GainFinderTest, TheCandidatesOwnExpressionIsNeitherBroughtNorAskedFor) {
    const std::shared_ptr<const function_definition> candidate = make_candidate(h, {0, 1});
    EXPECT_CALL(get_callers, get_callers(candidate->expression.get())).Times(0);
    EXPECT_EQ(sut.find_gain(traced, *candidate, model), std::optional<long long>(1));
}
