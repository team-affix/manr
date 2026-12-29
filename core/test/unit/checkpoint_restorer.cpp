#include <memory>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/checkpoint_restorer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockClear {
    MOCK_METHOD(void, clear, ());
};
struct MockCopyModel {
    MOCK_METHOD(std::shared_ptr<const function_definition>, copy_model, (const function_definition&));
};
struct MockTraceModel {
    MOCK_METHOD(bool, trace_model, (const function_definition&, const std::vector<sample>&, size_t));
};
struct MockIndexModel {
    MOCK_METHOD(void, index_model, (expression&));
};

using restorer_t = checkpoint_restorer<NiceMock<MockClear>, NiceMock<MockClear>, NiceMock<MockClear>,
                                       NiceMock<MockCopyModel>, NiceMock<MockTraceModel>, NiceMock<MockIndexModel>>;

// The model has searched its way to its second param; the checkpoint kept is its first param, and is copied as a
// definition of the same expression. One sample, a budget of 50 steps.
struct CheckpointRestorerTest : public ::testing::Test {
    NiceMock<MockClear> clear_reach;
    NiceMock<MockClear> clear_columns;
    NiceMock<MockClear> clear_cuts;
    NiceMock<MockCopyModel> copy_model;
    NiceMock<MockTraceModel> trace_model;
    NiceMock<MockIndexModel> index_model;
    std::vector<sample> samples{sample{.inputs = {true, false}, .outputs = {true}}};
    restorer_t sut{clear_reach, clear_columns, clear_cuts, copy_model, trace_model, index_model, samples, 50};

    expression kept_expression{.parameter_count = 2,
                               .roots = {4},
                               .nodes = {{4, node{.content = node::param{.index = 0}}}}};
    function_definition kept{.name = "kept", .parameter_count = 2, .callable = {},
                             .expression = std::make_shared<expression>(kept_expression)};
    std::shared_ptr<const function_definition> copied = std::make_shared<const function_definition>(
        function_definition{.name = "copied", .parameter_count = 2, .callable = {},
                            .expression = std::make_shared<expression>(kept_expression)});
    function_definition model{
        .name = "model", .parameter_count = 2, .callable = {},
        .expression = std::make_shared<expression>(expression{
            .parameter_count = 2, .roots = {9}, .nodes = {{9, node{.content = node::param{.index = 1}}}}})};

    void SetUp() override {
        ON_CALL(copy_model, copy_model(Ref(kept))).WillByDefault(Return(copied));
        ON_CALL(trace_model, trace_model(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(CheckpointRestorerTest, TheModelsExpressionBecomesTheCheckpointsInPlace) {
    const std::shared_ptr<expression> held = model.expression;
    sut.restore_checkpoint(model, kept);
    EXPECT_EQ(model.expression, held);
    EXPECT_EQ(*model.expression, kept_expression);
}

TEST_F(CheckpointRestorerTest, TheCheckpointIsLeftAsItIs) {
    sut.restore_checkpoint(model, kept);
    EXPECT_EQ(*kept.expression, kept_expression);
    EXPECT_NE(model.expression, kept.expression);
}

TEST_F(CheckpointRestorerTest, EverythingKeptIsClearedThenTheCopyIsTracedThenListed) {
    InSequence order;
    EXPECT_CALL(clear_reach, clear());
    EXPECT_CALL(clear_columns, clear());
    EXPECT_CALL(clear_cuts, clear());
    EXPECT_CALL(copy_model, copy_model(Ref(kept))).WillOnce(Return(copied));
    EXPECT_CALL(trace_model, trace_model(Ref(model), samples, 50)).WillOnce(Return(true));
    EXPECT_CALL(index_model, index_model(Ref(*model.expression)));
    sut.restore_checkpoint(model, kept);
}

#ifdef DEBUG
TEST_F(CheckpointRestorerTest, ACheckpointThatNoLongerTracesWithinTheBudgetIsRejected) {
    ON_CALL(trace_model, trace_model(_, _, _)).WillByDefault(Return(false));
    EXPECT_THROW(sut.restore_checkpoint(model, kept), std::logic_error);
}
#endif
