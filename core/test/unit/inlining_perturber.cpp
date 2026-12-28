#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/inlining_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockGetCallCount {
    MOCK_METHOD(size_t, get_call_count, (), (const));
};
struct MockGetCall {
    MOCK_METHOD((std::pair<expression*, node_id>), get_call, (size_t), (const));
};
struct MockTryInlineCall {
    MOCK_METHOD(bool, try_inline_call, (expression&, node_id));
};
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

using perturber_t = inlining_perturber<NiceMock<MockGetCallCount>, NiceMock<MockGetCall>, NiceMock<MockTryInlineCall>,
                                       NiceMock<MockChoose>>;

// The store lists two calls of helpers, in `listed`: node 2 of the model, a call of `first_callee`, and node 7 of a
// helper's expression, a call of `second_callee`. By default the first call is drawn and inlining succeeds.
struct InliningPerturberTest : public ::testing::Test {
    NiceMock<MockGetCallCount> get_call_count;
    NiceMock<MockGetCall> get_call;
    NiceMock<MockTryInlineCall> try_inline_call;
    NiceMock<MockChoose> choose;
    perturber_t sut{get_call_count, get_call, try_inline_call, choose};

    std::shared_ptr<expression> first_callee_expression =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    std::shared_ptr<expression> second_callee_expression =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    std::shared_ptr<const function_definition> first_callee = std::make_shared<const function_definition>(
        function_definition{.name = "first", .parameter_count = 0, .callable = {}, .expression = first_callee_expression});
    std::shared_ptr<const function_definition> second_callee = std::make_shared<const function_definition>(
        function_definition{
            .name = "second", .parameter_count = 0, .callable = {}, .expression = second_callee_expression});
    expression model{.parameter_count = 1,
                     .roots = {2},
                     .nodes = {{2, node{.content = node::call{.definition = first_callee, .children = {}}}}}};
    expression helper{.parameter_count = 1,
                      .roots = {7},
                      .nodes = {{7, node{.content = node::call{.definition = second_callee, .children = {}}}}}};
    std::vector<std::pair<expression*, node_id>> listed{{&model, 2}, {&helper, 7}};

    void SetUp() override {
        ON_CALL(get_call_count, get_call_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_call, get_call(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(choose, choose(_)).WillByDefault(Return(0));
        ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(InliningPerturberTest, OneCallIsDrawnUniformlyOutOfEveryListedCall) {
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}})).WillOnce(Return(1));
    EXPECT_CALL(get_call, get_call(1)).WillOnce(Return(std::pair<expression*, node_id>{&helper, 7}));
    sut.perturb_inlining(model);
}

TEST_F(InliningPerturberTest, ACallOfTheModelIsInlinedInTheModel) {
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}})).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 2)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ACallInAHelperIsInlinedInThatHelper) {
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}})).WillOnce(Return(1));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(helper), 7)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, TheCallComesFromTheStoreWhateverExpressionIsPassed) {
    expression other{.parameter_count = 0, .roots = {}, .nodes = {}};
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 2)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(other));
}

TEST_F(InliningPerturberTest, ACallTheInlinerRefusesReturnsFalse) {
    ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, AnEmptyCallListReturnsFalseAndDrawsNothing) {
    listed.clear();
    EXPECT_CALL(choose, choose(_)).Times(0);
    EXPECT_CALL(get_call, get_call(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, TheDrawnCallIsInlinedWhetherItsHelperIsCalledOnceOrShared) {
    // Both listed calls are of `first_callee`, so it is shared; the drawn call is inlined all the same.
    model.nodes.emplace(3, node{.content = node::call{.definition = first_callee, .children = {}}});
    listed = {{&model, 2}, {&model, 3}};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}})).WillOnce(Return(1));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 3)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ExactlyOneCallIsInlinedPerPerturbation) {
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(1);
    sut.perturb_inlining(model);
}
