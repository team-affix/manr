#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_cut_extractor.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&), (const));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&), (const));
};
struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockListEvaluations {
    MOCK_METHOD((std::vector<std::pair<evaluation*, record*>>), list_evaluations, (const expression*), (const));
};
struct MockCountSteps {
    MOCK_METHOD(size_t, count_steps, (const record&), (const));
};
struct MockFindSlack {
    MOCK_METHOD(size_t, find_slack, (const record&), (const));
};
struct MockCopyCut {
    MOCK_METHOD(copied_cut, copy_cut, (const cut&, const cut_region&, const function_signature&, std::string));
};
struct MockReadInputs {
    MOCK_METHOD(std::vector<dag_input>, read_inputs, (const expression&, const cut_region&), (const));
};
struct MockWriteNode {
    MOCK_METHOD(node_id, write_node, (expression&, const node&));
};
struct MockRedirectUsages {
    MOCK_METHOD(std::vector<node_id>, redirect_usages, (expression&, const std::vector<dag_usage>&, node_id));
};
struct MockWarmNeighbourhood {
    MOCK_METHOD(void, warm_neighbourhood, (const expression&, node_id));
};
struct MockUnindexColumns {
    MOCK_METHOD(void, unindex_columns, (const expression&, const std::vector<node_id>&));
};
struct MockGetSteps {
    MOCK_METHOD(size_t, get_steps, (const record&), (const));
};
struct MockSetSteps {
    MOCK_METHOD(void, set_steps, (const record&, size_t));
};
struct MockIndexColumns {
    MOCK_METHOD(void, index_columns,
                (const expression&, const std::vector<node_id>&, const std::vector<evaluation*>&));
};

// The model over 1 = p0 and 2 = p1 reads 3 = and(1, 2) under 4 = or(3, 1), its root, and 1 under 4 too. The cut of 3,
// with no frontier, has 3, 1 and 2 inside and reads both arguments; 1 is a param used outside it, so it stays and the
// helper copies it. The copy makes the helper's 13, 11 and 12 from 3, 1 and 2. The call reads the params 1 and 2 of
// the interior, so it makes 20 alone; pointing 3's usage at it frees 3. In the one row, x0 = 0 and x1 = 1, and the
// trace record has 20 steps and a slack of 10; `and` took 1 step.
struct DagCutExtractorTest : public ::testing::Test {
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockListEvaluations> list_evaluations;
    NiceMock<MockCountSteps> count_steps;
    NiceMock<MockFindSlack> find_slack;
    NiceMock<MockCopyCut> copy_cut;
    NiceMock<MockReadInputs> read_inputs;
    NiceMock<MockWriteNode> write_node;
    NiceMock<MockRedirectUsages> redirect_usages;
    NiceMock<MockWarmNeighbourhood> warm_neighbourhood;
    NiceMock<MockUnindexColumns> unindex_columns;
    NiceMock<MockGetSteps> get_steps;
    NiceMock<MockSetSteps> set_steps;
    NiceMock<MockIndexColumns> index_columns;
    dag_cut_extractor<NiceMock<MockFindRegion>, NiceMock<MockFindSignature>, NiceMock<MockGetUsages>,
                      NiceMock<MockListEvaluations>, NiceMock<MockCountSteps>, NiceMock<MockFindSlack>,
                      NiceMock<MockCopyCut>, NiceMock<MockReadInputs>, NiceMock<MockWriteNode>,
                      NiceMock<MockRedirectUsages>, NiceMock<MockWarmNeighbourhood>, NiceMock<MockUnindexColumns>,
                      NiceMock<MockGetSteps>, NiceMock<MockSetSteps>, NiceMock<MockIndexColumns>>
        sut{find_region,     find_signature, get_usages, list_evaluations, count_steps,     find_slack,
            copy_cut,        read_inputs,    write_node, redirect_usages,  warm_neighbourhood, unindex_columns,
            get_steps,       set_steps,      index_columns};
    std::shared_ptr<const function_definition> and_definition = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> or_definition = std::make_shared<const function_definition>(
        function_definition{.name = "or", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> body =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {13}, .nodes = {}});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 2, .callable = {}, .expression = body});
    expression model{.parameter_count = 2, .roots = {4}, .nodes = {}};
    cut extracted{.expression = &model, .root = 3, .frontier = {}};
    cut_region region{.interior = {3, 1, 2}, .edges = {}, .reads_arguments = true};
    evaluation evaluated{.expression = nullptr,
                         .arguments = columns{.row_count = 1,
                                              .bits = {bit_column::pack({false}), bit_column::pack({true})}},
                         .records = {},
                         .owners = {}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    std::map<node_id, std::set<dag_usage>> usages;

    static size_t count(const record& counted) {
        size_t steps = counted.steps;
        for (const std::unique_ptr<evaluation>& owned : counted.evaluations)
            for (const auto& [id, inner] : owned->records)
                steps += count(inner);
        return steps;
    }
    void SetUp() override {
        model.nodes.emplace(1, node{.content = node::param{.index = 0}});
        model.nodes.emplace(2, node{.content = node::param{.index = 1}});
        model.nodes.emplace(3, node{.content = node::call{.definition = and_definition, .children = {1, 2}}});
        model.nodes.emplace(4, node{.content = node::call{.definition = or_definition, .children = {3, 1}}});
        usages[1] = {dag_usage{.parent = 3, .slot = 0}, dag_usage{.parent = 4, .slot = 1}};
        usages[2] = {dag_usage{.parent = 3, .slot = 1}};
        usages[3] = {dag_usage{.parent = 4, .slot = 0}};
        usages[4] = {dag_usage{.parent = std::nullopt, .slot = 0}};
        evaluated.records.emplace(1, record{.outputs = bit_column::pack({false}), .steps = 0, .evaluations = {}});
        evaluated.records.emplace(2, record{.outputs = bit_column::pack({true}), .steps = 0, .evaluations = {}});
        evaluated.records.emplace(3, record{.outputs = bit_column::pack({false}), .steps = 1, .evaluations = {}});
        evaluated.records.emplace(4, record{.outputs = bit_column::pack({false}), .steps = 1, .evaluations = {}});
        ON_CALL(find_region, find_region(_)).WillByDefault(Return(region));
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(function_signature{.parameter_count = 2}));
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
        ON_CALL(list_evaluations, list_evaluations(_))
            .WillByDefault(Return(std::vector<std::pair<evaluation*, record*>>{{&evaluated, &root}}));
        ON_CALL(count_steps, count_steps(_)).WillByDefault([](const record& counted) { return count(counted); });
        ON_CALL(find_slack, find_slack(_)).WillByDefault(Return(10));
        ON_CALL(copy_cut, copy_cut(_, _, _, _))
            .WillByDefault(
                Return(copied_cut{.helper = helper, .copied = {{3, 13}, {1, 11}, {2, 12}}, .edge_params = {}}));
        ON_CALL(read_inputs, read_inputs(_, _))
            .WillByDefault(Return(std::vector<dag_input>{dag_input{.source = node_id{1}},
                                                         dag_input{.source = node_id{2}}}));
        ON_CALL(write_node, write_node(_, _)).WillByDefault(Return(node_id{20}));
        ON_CALL(redirect_usages, redirect_usages(_, _, _)).WillByDefault(Return(std::vector<node_id>{3}));
        ON_CALL(get_steps, get_steps(_)).WillByDefault(Return(20));
    }
};

}

TEST_F(DagCutExtractorTest, TheCutIsCopiedThenACallOnItsInputsIsWrittenAndTakesEveryUsageOfTheRoot) {
    InSequence ordered;
    EXPECT_CALL(copy_cut, copy_cut(extracted, region, function_signature{.parameter_count = 2}, std::string("h")))
        .WillOnce(Return(copied_cut{.helper = helper, .copied = {{3, 13}, {1, 11}, {2, 12}}, .edge_params = {}}));
    EXPECT_CALL(read_inputs, read_inputs(Ref(model), region))
        .WillOnce(Return(std::vector<dag_input>{dag_input{.source = node_id{1}}, dag_input{.source = node_id{2}}}));
    EXPECT_CALL(write_node,
                write_node(Ref(model), node{.content = node::call{.definition = helper, .children = {1, 2}}}))
        .WillOnce(Return(node_id{20}));
    EXPECT_CALL(redirect_usages,
                redirect_usages(Ref(model), std::vector<dag_usage>{dag_usage{.parent = 4, .slot = 0}}, 20))
        .WillOnce(Return(std::vector<node_id>{3}));
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(Ref(model), 20));
    EXPECT_CALL(unindex_columns, unindex_columns(Ref(model), std::vector<node_id>{3}));
    EXPECT_CALL(index_columns,
                index_columns(Ref(model), std::vector<node_id>{20}, std::vector<evaluation*>{&evaluated}));
    EXPECT_EQ(sut.try_extract_cut(extracted, "h"), helper);
}

TEST_F(DagCutExtractorTest, TheCallsRecordOwnsTheHelpersEvaluationWithTheFreedRecordsMovedAndLeavesCopied) {
    sut.try_extract_cut(extracted, "h");
    EXPECT_FALSE(evaluated.records.contains(3));
    EXPECT_TRUE(evaluated.records.contains(1));
    EXPECT_TRUE(evaluated.owners.contains(20));
    const record& call = evaluated.records.at(20);
    EXPECT_EQ(call.outputs, bit_column::pack({false}));
    EXPECT_EQ(call.steps, k_call_steps);
    ASSERT_EQ(call.evaluations.size(), 1u);
    const evaluation& made = *call.evaluations.front();
    EXPECT_EQ(made.expression, body);
    EXPECT_EQ(made.arguments, (columns{.row_count = 1, .bits = {bit_column::pack({false}), bit_column::pack({true})}}));
    EXPECT_EQ(made.records.size(), 3u);
    EXPECT_EQ(made.records.at(13).steps, 1u);
    EXPECT_EQ(made.records.at(11).outputs, bit_column::pack({false}));
    EXPECT_EQ(made.records.at(12).outputs, bit_column::pack({true}));
    EXPECT_TRUE(made.owners.empty());
}

TEST_F(DagCutExtractorTest, TheTraceRecordTakesTheCallsStepsAndNothingElse) {
    EXPECT_CALL(set_steps, set_steps(Ref(root), 20 + k_call_steps));
    sut.try_extract_cut(extracted, "h");
}

// The cut of 4 with 3 inside: 3 is read by node 9 too, outside the cut, and is no leaf.
TEST_F(DagCutExtractorTest, ACutWhoseInteriorIsUsedOutsideItIsRefusedAndNothingChanges) {
    usages[3].insert(dag_usage{.parent = 9, .slot = 0});
    ON_CALL(find_region, find_region(_))
        .WillByDefault(Return(cut_region{.interior = {4, 3, 1, 2}, .edges = {}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(write_node, write_node(_, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(cut{.expression = &model, .root = 4, .frontier = {}}, "h"), nullptr);
}

TEST_F(DagCutExtractorTest, ACallOfAHelperUsedOutsideTheCutIsNoLeafToCopy) {
    const std::shared_ptr<const function_definition> nullary = std::make_shared<const function_definition>(
        function_definition{.name = "c", .parameter_count = 0, .callable = {}, .expression = body});
    model.nodes.at(2) = node{.content = node::call{.definition = nullary, .children = {}}};
    usages[2].insert(dag_usage{.parent = 9, .slot = 0});
    EXPECT_EQ(sut.try_extract_cut(extracted, "h"), nullptr);
}

TEST_F(DagCutExtractorTest, ACallOfAPrimitiveWithNoChildrenUsedOutsideIsCopiedAndItsStepsCountAgainstTheSlack) {
    const std::shared_ptr<const function_definition> yes = std::make_shared<const function_definition>(
        function_definition{.name = "true", .parameter_count = 0, .callable = {}, .expression = nullptr});
    model.nodes.at(2) = node{.content = node::call{.definition = yes, .children = {}}};
    evaluated.records.at(2).steps = 1;
    usages[2].insert(dag_usage{.parent = 9, .slot = 0});
    ON_CALL(find_slack, find_slack(_)).WillByDefault(Return(k_call_steps));
    EXPECT_EQ(sut.try_extract_cut(extracted, "h"), nullptr);
    ON_CALL(find_slack, find_slack(_)).WillByDefault(Return(k_call_steps + 1));
    EXPECT_EQ(sut.try_extract_cut(extracted, "h"), helper);
}

TEST_F(DagCutExtractorTest, ATraceRecordWithoutTheSlackForTheCallIsRefused) {
    ON_CALL(find_slack, find_slack(_)).WillByDefault(Return(0));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "h"), nullptr);
}

// The cut of 4 with 3 its edge: the helper takes 3's bits first, then the arguments, and a param it lacked is made.
TEST_F(DagCutExtractorTest, AnEdgeParamTakesTheEdgesBitsAndAParamNodeMadeTakesItsArgument) {
    ON_CALL(find_region, find_region(_))
        .WillByDefault(Return(cut_region{.interior = {4, 1}, .edges = {3}, .reads_arguments = true}));
    ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(function_signature{.parameter_count = 3}));
    ON_CALL(copy_cut, copy_cut(_, _, _, _))
        .WillByDefault(Return(copied_cut{.helper = helper, .copied = {{4, 14}, {1, 11}}, .edge_params = {15}}));
    ON_CALL(read_inputs, read_inputs(_, _))
        .WillByDefault(Return(std::vector<dag_input>{dag_input{.source = node_id{3}}, dag_input{.source = node_id{1}},
                                                     dag_input{.source = node::param{.index = 1}}}));
    ON_CALL(write_node, write_node(_, node{.content = node::param{.index = 1}})).WillByDefault(Return(node_id{21}));
    ON_CALL(redirect_usages, redirect_usages(_, _, _)).WillByDefault(Return(std::vector<node_id>{4}));
    EXPECT_CALL(index_columns,
                index_columns(Ref(model), std::vector<node_id>{21, 20}, std::vector<evaluation*>{&evaluated}));
    ASSERT_EQ(sut.try_extract_cut(cut{.expression = &model, .root = 4, .frontier = {3}}, "h"), helper);
    const evaluation& made = *evaluated.records.at(20).evaluations.front();
    EXPECT_EQ(made.arguments,
              (columns{.row_count = 1,
                       .bits = {bit_column::pack({false}), bit_column::pack({false}), bit_column::pack({true})}}));
    EXPECT_EQ(made.records.at(15).outputs, bit_column::pack({false}));
    EXPECT_EQ(evaluated.records.at(21).outputs, bit_column::pack({true}));
}
