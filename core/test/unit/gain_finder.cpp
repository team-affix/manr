#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/gain_finder.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Not;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindExpressions {
    MOCK_METHOD(std::vector<expression*>, find_expressions, (expression&, const std::vector<node_id>&), (const));
};

// The model is f(g(zero), x0, x0): node 10 is f(11, 12, 13), 11 is g(14), 14 is zero(), 12 and 13 read x0. The cut
// is rooted at 10 with frontier {11, 12}: its interior is {10, 13}, its edges 11 (a call, whose subtree is {11, 14})
// and 12 (a param), and it reads the arguments. A candidate takes (edge 11, edge 12, x0). By default every
// expression reaches only itself.
struct GainFinderTest : public ::testing::Test {
    NiceMock<MockFindExpressions> find_expressions;
    gain_finder<NiceMock<MockFindExpressions>> sut{find_expressions};

    std::shared_ptr<const function_definition> f = make_definition("f", nullptr);
    std::shared_ptr<const function_definition> g = make_definition("g", nullptr);
    std::shared_ptr<const function_definition> h = make_definition("h", nullptr);
    std::shared_ptr<const function_definition> zero = make_definition("zero", nullptr);
    expression model{.parameter_types = {nullptr},
                     .root = 10,
                     .nodes = {{10, make_call(f, {11, 12, 13})},
                               {11, make_call(g, {14})},
                               {12, make_param(0)},
                               {13, make_param(0)},
                               {14, make_call(zero, {})}}};
    traced_cut traced{.cut = cut{.expression = &model, .root = 10, .frontier = {11, 12}},
                      .region = cut_region{.interior = {10, 13}, .edges = {11, 12}, .reads_arguments = true},
                      .signature = function_signature{.parameter_types = {}, .return_type = nullptr},
                      .rows = {}};
    expression three_node_helper{.parameter_types = {},
                                 .root = 30,
                                 .nodes = {{30, make_call(f, {31, 32})},
                                           {31, make_call(zero, {})},
                                           {32, make_call(zero, {})}}};
    expression four_node_helper{.parameter_types = {},
                                .root = 40,
                                .nodes = {{40, make_call(f, {41, 42, 43})},
                                          {41, make_call(zero, {})},
                                          {42, make_call(zero, {})},
                                          {43, make_call(zero, {})}}};

    void SetUp() override {
        ON_CALL(find_expressions, find_expressions(_, _))
            .WillByDefault([](expression& from, const std::vector<node_id>&) { return std::vector<expression*>{&from}; });
    }
    static std::shared_ptr<const function_definition> make_definition(const char* name,
                                                                      std::shared_ptr<expression> defined) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = defined});
    }
    static node make_call(std::shared_ptr<const function_definition> called, std::vector<node_id> children) {
        return node{.content = node::call{.definition = std::move(called), .children = std::move(children)}};
    }
    static node make_param(size_t index) {
        return node{.content = node::param{.index = index}};
    }
    // A candidate h(x<read>, ...) over (edge 11, edge 12, x0), its call node 100 and its params 101, 102, ...
    std::shared_ptr<const function_definition> make_candidate(std::vector<size_t> read) {
        std::map<node_id, node> nodes;
        std::vector<node_id> children;
        for (size_t index = 0; index < read.size(); ++index) {
            children.push_back(101 + index);
            nodes.emplace(101 + index, make_param(read[index]));
        }
        nodes.emplace(100, make_call(h, children));
        return make_definition("candidate", std::make_shared<expression>(expression{
                                                .parameter_types = {nullptr, nullptr, nullptr},
                                                .root = 100,
                                                .nodes = std::move(nodes)}));
    }
};

}

TEST_F(GainFinderTest, APrimitiveCandidateGivesNothing) {
    EXPECT_CALL(find_expressions, find_expressions(_, _)).Times(0);
    EXPECT_FALSE(sut.find_gain(traced, *zero, model).has_value());
}

TEST_F(GainFinderTest, TheInteriorGoesAndTheCandidatesNodesComeWithEachEdgeReadOnceInPlace) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0, 1}), model), std::optional<long long>(2 - 1));
}

TEST_F(GainFinderTest, WithEveryEdgeReadOnlyTheInteriorIsPassedOverWhenFindingWhatStaysReached) {
    EXPECT_CALL(find_expressions, find_expressions(_, _)).Times(AnyNumber());
    EXPECT_CALL(find_expressions, find_expressions(Ref(model), ElementsAre(10, 13)))
        .WillOnce(Return(std::vector<expression*>{&model}));
    sut.find_gain(traced, *make_candidate({0, 1}), model);
}

TEST_F(GainFinderTest, AnUnreadEdgesWholeSubtreeGoes) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({1}), model), std::optional<long long>(4 - 1));
}

TEST_F(GainFinderTest, AnUnreadEdgesSubtreeIsPassedOverWhenFindingWhatStaysReached) {
    EXPECT_CALL(find_expressions, find_expressions(_, _)).Times(AnyNumber());
    EXPECT_CALL(find_expressions, find_expressions(Ref(model), ElementsAre(10, 13, 11, 14)))
        .WillOnce(Return(std::vector<expression*>{&model}));
    sut.find_gain(traced, *make_candidate({1}), model);
}

TEST_F(GainFinderTest, AnUnreadParamEdgeGoesAlone) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0}), model), std::optional<long long>(3 - 1));
}

TEST_F(GainFinderTest, EachExtraReadOfAParamEdgeCostsOneCopyOfIt) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0, 1, 1, 1}), model), std::optional<long long>(2 - 1 - 2));
}

TEST_F(GainFinderTest, AnExtraReadOfAnEdgeThatIsNotAParamGivesNothing) {
    EXPECT_CALL(find_expressions, find_expressions(_, _)).Times(0);
    EXPECT_FALSE(sut.find_gain(traced, *make_candidate({0, 0, 1}), model).has_value());
}

TEST_F(GainFinderTest, EachReadOfAnArgumentCostsAParamNode) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0, 1, 2}), model), std::optional<long long>(2 - 1 - 1));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0, 1, 2, 2}), model), std::optional<long long>(2 - 1 - 2));
}

TEST_F(GainFinderTest, AnUnreadArgumentCostsNothing) {
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0, 1}), model),
              sut.find_gain(traced, *make_candidate({0, 1}), model));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0, 1}), model), std::optional<long long>(1));
}

TEST_F(GainFinderTest, AHelperOnlyTheRemovedNodesReachedCountsAsGain) {
    ON_CALL(find_expressions, find_expressions(Ref(model), IsEmpty()))
        .WillByDefault(Return(std::vector<expression*>{&model, &three_node_helper}));
    ON_CALL(find_expressions, find_expressions(Ref(model), Not(IsEmpty())))
        .WillByDefault(Return(std::vector<expression*>{&model}));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0, 1}), model), std::optional<long long>(1 + 3));
}

TEST_F(GainFinderTest, AHelperTheModelStillReachesCountsNothing) {
    ON_CALL(find_expressions, find_expressions(Ref(model), _))
        .WillByDefault(Return(std::vector<expression*>{&model, &three_node_helper}));
    EXPECT_EQ(sut.find_gain(traced, *make_candidate({0, 1}), model), std::optional<long long>(1));
}

TEST_F(GainFinderTest, AHelperTheCandidateNewlyReachesCountsAsLoss) {
    const std::shared_ptr<const function_definition> candidate = make_candidate({0, 1});
    ON_CALL(find_expressions, find_expressions(Ref(*candidate->expression), _))
        .WillByDefault(Return(std::vector<expression*>{candidate->expression.get(), &four_node_helper}));
    EXPECT_EQ(sut.find_gain(traced, *candidate, model), std::optional<long long>(1 - 4));
}

TEST_F(GainFinderTest, AHelperTheCandidateReachesThatTheModelAlreadyReachedCountsNothing) {
    const std::shared_ptr<const function_definition> candidate = make_candidate({0, 1});
    ON_CALL(find_expressions, find_expressions(Ref(model), _))
        .WillByDefault(Return(std::vector<expression*>{&model, &four_node_helper}));
    ON_CALL(find_expressions, find_expressions(Ref(*candidate->expression), _))
        .WillByDefault(Return(std::vector<expression*>{candidate->expression.get(), &four_node_helper}));
    EXPECT_EQ(sut.find_gain(traced, *candidate, model), std::optional<long long>(1));
}

TEST_F(GainFinderTest, AHelperTheRemovedNodesReachedButTheCandidateReachesAgainCountsNothing) {
    const std::shared_ptr<const function_definition> candidate = make_candidate({0, 1});
    ON_CALL(find_expressions, find_expressions(Ref(model), IsEmpty()))
        .WillByDefault(Return(std::vector<expression*>{&model, &four_node_helper}));
    ON_CALL(find_expressions, find_expressions(Ref(model), Not(IsEmpty())))
        .WillByDefault(Return(std::vector<expression*>{&model}));
    ON_CALL(find_expressions, find_expressions(Ref(*candidate->expression), _))
        .WillByDefault(Return(std::vector<expression*>{candidate->expression.get(), &four_node_helper}));
    EXPECT_EQ(sut.find_gain(traced, *candidate, model), std::optional<long long>(1));
}

TEST_F(GainFinderTest, TheCandidatesOwnExpressionIsNotCountedAsAReachedHelper) {
    const std::shared_ptr<const function_definition> candidate = make_candidate({0, 1});
    EXPECT_CALL(find_expressions, find_expressions(_, _)).Times(AnyNumber());
    EXPECT_CALL(find_expressions, find_expressions(Ref(*candidate->expression), IsEmpty()))
        .WillOnce(Return(std::vector<expression*>{candidate->expression.get()}));
    EXPECT_EQ(sut.find_gain(traced, *candidate, model), std::optional<long long>(1));
}
