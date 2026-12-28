#include <memory>
#include <set>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_call_inliner.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockWriteBody {
    MOCK_METHOD(dag_written_body, write_body, (const expression&, expression&, const std::vector<dag_input>&));
};
struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockRedirectUsages {
    MOCK_METHOD(std::vector<node_id>, redirect_usages, (expression&, const std::vector<dag_usage>&, node_id));
};
struct MockWarmNeighbourhood {
    MOCK_METHOD(void, warm_neighbourhood, (const expression&, node_id));
};
struct MockListEvaluations {
    MOCK_METHOD((std::vector<std::pair<evaluation*, record*>>), list_evaluations, (const expression*), (const));
};
struct MockReplaceRecords {
    MOCK_METHOD(std::vector<record>, replace_records,
                (evaluation&, const std::vector<node_id>&, (const std::vector<std::pair<node_id, node_id>>&),
                 record),
                (const));
};
struct MockCountSteps {
    MOCK_METHOD(size_t, count_steps, (const record&), (const));
};
struct MockGetSteps {
    MOCK_METHOD(size_t, get_steps, (const record&), (const));
};
struct MockSetSteps {
    MOCK_METHOD(void, set_steps, (const record&, size_t));
};
struct MockUnindexColumns {
    MOCK_METHOD(void, unindex_columns, (const expression&, const std::vector<node_id>&));
};
struct MockIndexColumns {
    MOCK_METHOD(void, index_columns,
                (const expression&, const std::vector<node_id>&, const std::vector<evaluation*>&));
};

// The model over 1 = p0 and 5 = p1 reads 2 = h(1, 5), a call of the helper h(x, y) = g(x), whose nodes are 11 = p0,
// 13 = p1 and 12 = g(11). Its body is written as node 30, created from 12; the call's usages are pointed at 30, freeing
// the call and 5. In the one evaluation, under a trace record of 20 steps, the call's record owns the helper's
// evaluation and counts 7 steps with it; the body's 12 took 1 step; and 5's record, dropped, 3.
struct DagCallInlinerTest : public ::testing::Test {
    NiceMock<MockWriteBody> write_body;
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockRedirectUsages> redirect_usages;
    NiceMock<MockWarmNeighbourhood> warm_neighbourhood;
    NiceMock<MockListEvaluations> list_evaluations;
    NiceMock<MockReplaceRecords> replace_records;
    NiceMock<MockCountSteps> count_steps;
    NiceMock<MockGetSteps> get_steps;
    NiceMock<MockSetSteps> set_steps;
    NiceMock<MockUnindexColumns> unindex_columns;
    NiceMock<MockIndexColumns> index_columns;
    dag_call_inliner<NiceMock<MockWriteBody>, NiceMock<MockGetUsages>, NiceMock<MockRedirectUsages>,
                     NiceMock<MockWarmNeighbourhood>, NiceMock<MockListEvaluations>, NiceMock<MockReplaceRecords>,
                     NiceMock<MockCountSteps>, NiceMock<MockGetSteps>, NiceMock<MockSetSteps>,
                     NiceMock<MockUnindexColumns>, NiceMock<MockIndexColumns>>
        sut{write_body, get_usages, redirect_usages, warm_neighbourhood, list_evaluations, replace_records,
            count_steps, get_steps,  set_steps,       unindex_columns,    index_columns};
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> body =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {12}, .nodes = {}});
    std::shared_ptr<const function_definition> h = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 2, .callable = {}, .expression = body});
    expression model{.parameter_count = 2, .roots = {2}, .nodes = {}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {2}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    std::set<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    std::vector<dag_input> arguments{dag_input{.source = node_id{1}}, dag_input{.source = node_id{5}}};

    void SetUp() override {
        body->nodes.emplace(11, node{.content = node::param{.index = 0}});
        body->nodes.emplace(13, node{.content = node::param{.index = 1}});
        body->nodes.emplace(12, node{.content = node::call{.definition = g, .children = {11}}});
        model.nodes.emplace(1, node{.content = node::param{.index = 0}});
        model.nodes.emplace(5, node{.content = node::param{.index = 1}});
        model.nodes.emplace(2, node{.content = node::call{.definition = h, .children = {1, 5}}});
        record call{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}};
        call.evaluations.push_back(std::make_unique<evaluation>(
            evaluation{.expression = body, .arguments = {}, .records = {}, .owners = {}}));
        call.evaluations.front()->records.emplace(12, record{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}});
        evaluated.records.emplace(2, std::move(call));
        ON_CALL(list_evaluations, list_evaluations(_))
            .WillByDefault(Return(std::vector<std::pair<evaluation*, record*>>{{&evaluated, &root}}));
        ON_CALL(write_body, write_body(_, _, _))
            .WillByDefault(Return(dag_written_body{.root = 30, .created = {{12, 30}}}));
        ON_CALL(get_usages, get_usages(2)).WillByDefault(ReturnRef(usages));
        ON_CALL(redirect_usages, redirect_usages(_, _, _)).WillByDefault(Return(std::vector<node_id>{2, 5}));
        ON_CALL(replace_records, replace_records(_, _, _, _)).WillByDefault([](auto&&...) {
            std::vector<record> dropped;
            dropped.push_back(record{.outputs = {}, .steps = 3, .evaluations = {}});
            return dropped;
        });
        ON_CALL(count_steps, count_steps(_)).WillByDefault([](const record& counted) {
            return counted.evaluations.empty() ? counted.steps : size_t{7};
        });
        ON_CALL(get_steps, get_steps(_)).WillByDefault(Return(20));
    }
};

}

TEST_F(DagCallInlinerTest, TheBodyIsWrittenOnTheCallsChildrenThenTheCallsUsagesArePointedAtItThenWarmed) {
    InSequence ordered;
    EXPECT_CALL(list_evaluations, list_evaluations(&model))
        .WillOnce(Return(std::vector<std::pair<evaluation*, record*>>{{&evaluated, &root}}));
    EXPECT_CALL(write_body, write_body(Ref(*body), Ref(model), arguments))
        .WillOnce(Return(dag_written_body{.root = 30, .created = {{12, 30}}}));
    EXPECT_CALL(redirect_usages,
                redirect_usages(Ref(model), std::vector<dag_usage>(usages.begin(), usages.end()), 30))
        .WillOnce(Return(std::vector<node_id>{2, 5}));
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(Ref(model), 30));
    EXPECT_CALL(unindex_columns, unindex_columns(Ref(model), std::vector<node_id>{2, 5}));
    EXPECT_TRUE(sut.try_inline_call(model, 2));
}

TEST_F(DagCallInlinerTest, TheCallsRecordLeavesFirstAndTheOtherFreedRecordsGoAsTheCreatedTakeTheBodysRecords) {
    EXPECT_CALL(replace_records, replace_records(Ref(evaluated), std::vector<node_id>{5},
                                                 std::vector<std::pair<node_id, node_id>>{{12, 30}}, _))
        .WillOnce([this](evaluation& replaced, const std::vector<node_id>&,
                         const std::vector<std::pair<node_id, node_id>>&, record call) {
            EXPECT_FALSE(replaced.records.contains(2));
            EXPECT_FALSE(replaced.owners.contains(2));
            EXPECT_EQ(call.evaluations.front()->expression, body);
            return std::vector<record>{};
        });
    sut.try_inline_call(model, 2);
}

TEST_F(DagCallInlinerTest, TheTraceRecordTakesTheStepsComeLessTheCallsAndTheOtherRecordsGone) {
    EXPECT_CALL(set_steps, set_steps(Ref(root), 11));
    sut.try_inline_call(model, 2);
}

TEST_F(DagCallInlinerTest, TheCreatedNodesAreKeyedOverTheEvaluationsAfterTheRecords) {
    InSequence ordered;
    EXPECT_CALL(replace_records, replace_records(_, _, _, _));
    EXPECT_CALL(index_columns,
                index_columns(Ref(model), std::vector<node_id>{30}, std::vector<evaluation*>{&evaluated}));
    sut.try_inline_call(model, 2);
}

TEST_F(DagCallInlinerTest, ACallOfAPrimitiveIsNotInlinedAndNothingChanges) {
    model.nodes.emplace(3, node{.content = node::call{.definition = g, .children = {1}}});
    EXPECT_CALL(write_body, write_body(_, _, _)).Times(0);
    EXPECT_CALL(redirect_usages, redirect_usages(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_inline_call(model, 3));
}
