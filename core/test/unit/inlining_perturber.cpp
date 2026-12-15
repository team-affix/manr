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
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The store lists two calls of helpers, in `listed`: node 2 of the model and node 7 of a helper's expression. Only
// the store is read, so the expressions hold no nodes. By default the first call is drawn and inlining succeeds.
struct InliningPerturberTest : public ::testing::Test {
    NiceMock<MockGetCallCount> get_call_count;
    NiceMock<MockGetCall> get_call;
    NiceMock<MockTryInlineCall> try_inline_call;
    NiceMock<MockDraw> draw;
    inlining_perturber<NiceMock<MockGetCallCount>, NiceMock<MockGetCall>, NiceMock<MockTryInlineCall>,
                       NiceMock<MockDraw>>
        sut{get_call_count, get_call, try_inline_call, draw};

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};
    std::vector<std::pair<expression*, node_id>> listed{{&model, 2}, {&helper, 7}};

    void SetUp() override {
        ON_CALL(get_call_count, get_call_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_call, get_call(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(draw, draw(_)).WillByDefault(Return(0));
        ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(InliningPerturberTest, OneCallIsDrawnUniformlyOutOfEveryListedCall) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(get_call, get_call(1)).WillOnce(Return(std::pair<expression*, node_id>{&helper, 7}));
    sut.perturb_inlining(model);
}

TEST_F(InliningPerturberTest, ACallOfTheModelIsInlinedInTheModel) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 2)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ACallInAHelperIsInlinedInThatHelper) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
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
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(get_call, get_call(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.perturb_inlining(model));
}
