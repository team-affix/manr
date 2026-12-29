#include <memory>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_restorer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockClear {
    MOCK_METHOD(void, clear, ());
};
struct MockGetRoot {
    MOCK_METHOD(const expression&, get_root, (), (const));
};
struct MockFindHelperCall {
    MOCK_METHOD(const node::call*, find_helper_call, (const expression&, node_id), (const));
};
struct MockGetRootNextId {
    MOCK_METHOD(node_id, get_root_next_id, (), (const));
};
struct MockSetNextId {
    MOCK_METHOD(void, set_next_id, (node_id));
};
struct MockTraceModel {
    MOCK_METHOD(bool, trace_model, (const function_definition&, const std::vector<sample>&, size_t));
};
struct MockIndexModel {
    MOCK_METHOD(void, index_model, (expression&));
};

using restorer_t = model_restorer<NiceMock<MockClear>, NiceMock<MockClear>, NiceMock<MockClear>,
                                  NiceMock<MockGetRoot>, NiceMock<MockFindHelperCall>, NiceMock<MockGetRootNextId>,
                                  NiceMock<MockSetNextId>, NiceMock<MockTraceModel>, NiceMock<MockIndexModel>>;

// The model has searched its way to one param; the root is a call of the primitive `f` on both params, and node IDs
// were made from 40 on after it. One sample, a budget of 50 steps.
struct ModelRestorerTest : public ::testing::Test {
    NiceMock<MockClear> clear_reach;
    NiceMock<MockClear> clear_columns;
    NiceMock<MockClear> clear_cuts;
    NiceMock<MockGetRoot> get_root;
    NiceMock<MockFindHelperCall> find_helper_call;
    NiceMock<MockGetRootNextId> get_root_next_id;
    NiceMock<MockSetNextId> set_next_id;
    NiceMock<MockTraceModel> trace_model;
    NiceMock<MockIndexModel> index_model;
    std::vector<sample> samples{sample{.inputs = {true, false}, .outputs = {true}}};
    restorer_t sut{clear_reach,      clear_columns, clear_cuts,  get_root,    find_helper_call,
                   get_root_next_id, set_next_id,   trace_model, index_model, samples,
                   50};

    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression root{.parameter_count = 2,
                    .roots = {3},
                    .nodes = {{1, node{.content = node::param{.index = 0}}},
                              {2, node{.content = node::param{.index = 1}}},
                              {3, node{.content = node::call{.definition = f, .children = {1, 2}}}}}};
    function_definition model{
        .name = "model", .parameter_count = 2, .callable = {},
        .expression = std::make_shared<expression>(expression{
            .parameter_count = 2, .roots = {9}, .nodes = {{9, node{.content = node::param{.index = 0}}}}})};

    void SetUp() override {
        ON_CALL(get_root, get_root()).WillByDefault(ReturnRef(root));
        ON_CALL(get_root_next_id, get_root_next_id()).WillByDefault(Return(40));
        ON_CALL(trace_model, trace_model(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(ModelRestorerTest, TheModelsExpressionBecomesTheRootsInPlace) {
    expression* const kept = model.expression.get();
    sut.restore_model(model);
    EXPECT_EQ(model.expression.get(), kept);
    EXPECT_EQ(*model.expression, root);
}

TEST_F(ModelRestorerTest, EverythingKeptIsClearedThenIdsAreMadeFromTheRootsNextThenTheRootIsTracedThenListed) {
    InSequence order;
    EXPECT_CALL(clear_reach, clear());
    EXPECT_CALL(clear_columns, clear());
    EXPECT_CALL(clear_cuts, clear());
    EXPECT_CALL(set_next_id, set_next_id(40));
    EXPECT_CALL(trace_model, trace_model(Ref(model), Ref(samples), 50)).WillOnce([this](const function_definition&,
                                                                                        const std::vector<sample>&,
                                                                                        size_t) {
        EXPECT_EQ(*model.expression, root);
        return true;
    });
    EXPECT_CALL(index_model, index_model(Ref(*model.expression)));
    sut.restore_model(model);
}

#ifdef DEBUG
TEST_F(ModelRestorerTest, ARootThatCallsAHelperIsRejected) {
    ON_CALL(find_helper_call, find_helper_call(Ref(root), 3))
        .WillByDefault(Return(&std::get<node::call>(root.nodes.at(3).content)));
    EXPECT_THROW(sut.restore_model(model), std::logic_error);
}

TEST_F(ModelRestorerTest, ARootThatNoLongerTracesWithinTheBudgetIsRejected) {
    ON_CALL(trace_model, trace_model(_, _, _)).WillByDefault(Return(false));
    EXPECT_THROW(sut.restore_model(model), std::logic_error);
}
#endif
