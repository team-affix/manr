#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_cut_replacer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockReadInputs {
    MOCK_METHOD(std::vector<dag_input>, read_inputs, (const expression&, const cut_region&), (const));
};
struct MockWriteBody {
    MOCK_METHOD(dag_written_body, write_body, (const expression&, expression&, const std::vector<dag_input>&));
};
struct MockRedirectUsages {
    MOCK_METHOD(std::vector<node_id>, redirect_usages, (expression&, const std::vector<dag_usage>&, node_id));
};
struct MockWarmNeighbourhood {
    MOCK_METHOD(void, warm_neighbourhood, (const expression&, node_id));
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

// A cut rooted at 7 in the model, whose one input is p0; the candidate's body becomes node 30, creating 30 from its
// node 3, and the write frees 7 and 6. In the one row, the body's node 3 took 4 steps, the freed records take 1 step
// each, and the trace record had 20.
struct DagCutReplacerTest : public ::testing::Test {
    NiceMock<MockReadInputs> read_inputs;
    NiceMock<MockWriteBody> write_body;
    NiceMock<MockRedirectUsages> redirect_usages;
    NiceMock<MockWarmNeighbourhood> warm_neighbourhood;
    NiceMock<MockReplaceRecords> replace_records;
    NiceMock<MockCountSteps> count_steps;
    NiceMock<MockGetSteps> get_steps;
    NiceMock<MockSetSteps> set_steps;
    NiceMock<MockUnindexColumns> unindex_columns;
    NiceMock<MockIndexColumns> index_columns;
    dag_cut_replacer<NiceMock<MockReadInputs>, NiceMock<MockWriteBody>, NiceMock<MockRedirectUsages>,
                     NiceMock<MockWarmNeighbourhood>, NiceMock<MockReplaceRecords>, NiceMock<MockCountSteps>,
                     NiceMock<MockGetSteps>, NiceMock<MockSetSteps>, NiceMock<MockUnindexColumns>,
                     NiceMock<MockIndexColumns>>
        sut{read_inputs, write_body, redirect_usages, warm_neighbourhood, replace_records, count_steps,
            get_steps,   set_steps,   unindex_columns, index_columns};
    expression model{.parameter_count = 1, .roots = {7}, .nodes = {}};
    std::shared_ptr<expression> body =
        std::make_shared<expression>(expression{.parameter_count = 1, .roots = {3}, .nodes = {}});
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .parameter_count = 1, .callable = {}, .expression = body});
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record trace_record{.outputs = {}, .steps = 0, .evaluations = {}};
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    std::vector<dag_input> inputs{dag_input{.source = node::param{.index = 0}}};

    replacement make_replacement() {
        record call{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}};
        call.evaluations.push_back(std::make_unique<evaluation>(
            evaluation{.expression = body, .arguments = {}, .records = {}, .owners = {}}));
        call.evaluations.front()->records.emplace(3, record{.outputs = bit_column::pack({true}), .steps = 4, .evaluations = {}});
        replacement made{.cut = cut{.expression = &model, .root = 7, .frontier = {}},
                         .region = cut_region{.interior = {7, 6}, .edges = {}, .reads_arguments = true},
                         .candidate = candidate,
                         .rows = {}};
        made.rows.push_back(
            replacement_row{.evaluation = &evaluated, .trace_record = &trace_record, .call = std::move(call)});
        return made;
    }
    void SetUp() override {
        ON_CALL(read_inputs, read_inputs(_, _)).WillByDefault(Return(inputs));
        ON_CALL(write_body, write_body(_, _, _))
            .WillByDefault(Return(dag_written_body{.root = 30, .created = {{3, 30}}}));
        ON_CALL(redirect_usages, redirect_usages(_, _, _)).WillByDefault(Return(std::vector<node_id>{7, 6}));
        ON_CALL(replace_records, replace_records(_, _, _, _)).WillByDefault([](auto&&...) {
            std::vector<record> taken;
            taken.push_back(record{.outputs = {}, .steps = 1, .evaluations = {}});
            taken.push_back(record{.outputs = {}, .steps = 1, .evaluations = {}});
            return taken;
        });
        ON_CALL(count_steps, count_steps(_)).WillByDefault([](const record& counted) { return counted.steps; });
        ON_CALL(get_steps, get_steps(_)).WillByDefault(Return(20));
    }
};

}

TEST_F(DagCutReplacerTest, TheBodyIsWrittenOnTheCutsInputsThenTheUsagesAreRedirectedThenWarmed) {
    InSequence ordered;
    EXPECT_CALL(read_inputs, read_inputs(Ref(model), _)).WillOnce(Return(inputs));
    EXPECT_CALL(write_body, write_body(Ref(*body), Ref(model), inputs))
        .WillOnce(Return(dag_written_body{.root = 30, .created = {{3, 30}}}));
    EXPECT_CALL(redirect_usages, redirect_usages(Ref(model), usages, 30))
        .WillOnce(Return(std::vector<node_id>{7, 6}));
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(Ref(model), 30));
    sut.replace_cut(make_replacement(), usages);
}

TEST_F(DagCutReplacerTest, EachRowsRecordsAreReplacedAndItsTraceRecordTakesTheStepsComeLessThoseGone) {
    EXPECT_CALL(replace_records,
                replace_records(Ref(evaluated), std::vector<node_id>{7, 6},
                                std::vector<std::pair<node_id, node_id>>{{3, 30}}, _));
    EXPECT_CALL(set_steps, set_steps(Ref(trace_record), 22));
    sut.replace_cut(make_replacement(), usages);
}

TEST_F(DagCutReplacerTest, TheFreedNodesColumnsAreUnindexedBeforeTheRecordsGoAndTheCreatedOnesIndexedAfter) {
    InSequence ordered;
    EXPECT_CALL(unindex_columns, unindex_columns(Ref(model), std::vector<node_id>{7, 6}));
    EXPECT_CALL(replace_records, replace_records(_, _, _, _));
    EXPECT_CALL(index_columns,
                index_columns(Ref(model), std::vector<node_id>{30}, std::vector<evaluation*>{&evaluated}));
    sut.replace_cut(make_replacement(), usages);
}
