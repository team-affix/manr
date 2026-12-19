#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/row_reader.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockCountSteps {
    MOCK_METHOD(size_t, count_steps, (const record&), (const));
};

using column_t = std::vector<bool>;

// A cut of node 3 over edges 1 and 2, inside an expression whose root is 5. Two evaluations of three rows each, whose
// columns differ from node to node, row to row and evaluation to evaluation:
//
//   first:  arguments (1 0 1) (0 0 1); node 1 (1 0 0), node 2 (0 1 0), node 3 (1 1 0); steps are the node's ID
//   second: arguments (0 1 0) (1 1 0); node 1 (0 1 1), node 2 (1 1 0), node 3 (0 0 1); steps are ten times the ID
//
// Nodes 4 and 5 give (0 0 1) in both. The step counter gives a record its own `steps`.
struct RowReaderTest : public ::testing::Test {
    NiceMock<MockCountSteps> count_steps;
    row_reader<NiceMock<MockCountSteps>> sut{count_steps};
    std::shared_ptr<const expression> read_expression =
        std::make_shared<const expression>(expression{.parameter_count = 2, .roots = {5}, .nodes = {}});
    cut read{.expression = nullptr, .root = 3, .frontier = {1, 2}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    evaluation first = make_evaluation({{true, false, true}, {false, false, true}},
                                       {{true, false, false}, {false, true, false}, {true, true, false}}, 1);
    evaluation second = make_evaluation({{false, true, false}, {true, true, false}},
                                        {{false, true, true}, {true, true, false}, {false, false, true}}, 10);

    void SetUp() override {
        ON_CALL(count_steps, count_steps(_)).WillByDefault([](const record& counted) { return counted.steps; });
    }
    // `outputs` are the columns of nodes 1, 2 and 3.
    evaluation make_evaluation(std::vector<column_t> arguments, std::vector<column_t> outputs,
                               size_t step_scale) const {
        evaluation made{.expression = read_expression,
                        .arguments = columns{.row_count = 3, .bits = {}},
                        .records = {},
                        .owners = {}};
        for (const column_t& argument : arguments)
            made.arguments.bits.push_back(bit_column::pack(argument));
        for (const node_id id : {1, 2, 3, 4, 5}) {
            const column_t output = id <= 3 ? outputs[id - 1] : column_t{false, false, true};
            made.records.emplace(id, record{.outputs = bit_column::pack(output), .steps = id * step_scale,
                                            .evaluations = {}});
        }
        return made;
    }
};

}

TEST_F(RowReaderTest, NoEvaluationsGiveNoRows) {
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    EXPECT_TRUE(sut.read_rows(read, region, root, {}).empty());
}

TEST_F(RowReaderTest, EachEvaluationGivesOneRowInOrderUnderTheTraceRecord) {
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first, &second});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].evaluation, &first);
    EXPECT_EQ(rows[1].evaluation, &second);
    EXPECT_EQ(rows[0].trace_record, &root);
    EXPECT_EQ(rows[1].trace_record, &root);
}

TEST_F(RowReaderTest, ARowHoldsEveryRowOfItsEvaluation) {
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first, &second});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].seen.inputs.row_count, 3u);
    EXPECT_EQ(rows[1].seen.inputs.row_count, 3u);
    EXPECT_EQ(rows[0].seen.output.row_count, 3u);
    EXPECT_EQ(rows[1].seen.output.row_count, 3u);
}

TEST_F(RowReaderTest, ARowSawTheEdgesColumnsInTheEdgesOrderAndGaveTheRootsColumn) {
    const cut_region region{.interior = {3}, .edges = {2, 1}, .reads_arguments = false};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first, &second});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].seen.inputs.bits, (std::vector<bit_column>{bit_column::pack({false, true, false}),
                                                                 bit_column::pack({true, false, false})}));
    EXPECT_EQ(rows[0].seen.output, bit_column::pack({true, true, false}));
    EXPECT_EQ(rows[1].seen.inputs.bits, (std::vector<bit_column>{bit_column::pack({true, true, false}),
                                                                 bit_column::pack({false, true, true})}));
    EXPECT_EQ(rows[1].seen.output, bit_column::pack({false, false, true}));
}

TEST_F(RowReaderTest, ACutReadingTheArgumentsSeesTheEvaluationsArgumentColumnsInOrderAfterItsEdges) {
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first, &second});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].seen.inputs.bits,
              (std::vector<bit_column>{bit_column::pack({true, false, false}), bit_column::pack({true, false, true}),
                                       bit_column::pack({false, false, true})}));
    EXPECT_EQ(rows[1].seen.inputs.bits,
              (std::vector<bit_column>{bit_column::pack({false, true, true}), bit_column::pack({false, true, false}),
                                       bit_column::pack({true, true, false})}));
}

TEST_F(RowReaderTest, ACutReadingOnlyTheArgumentsSeesTheArgumentColumns) {
    const cut_region region{.interior = {3, 1, 2}, .edges = {}, .reads_arguments = true};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&second});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].seen.inputs, second.arguments);
    EXPECT_EQ(rows[0].seen.output, bit_column::pack({false, false, true}));
}

TEST_F(RowReaderTest, ACutWithNoInputsSeesNoColumnButStillEveryRow) {
    const cut_region region{.interior = {3}, .edges = {}, .reads_arguments = false};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_TRUE(rows[0].seen.inputs.bits.empty());
    EXPECT_EQ(rows[0].seen.inputs.row_count, 3u);
    EXPECT_EQ(rows[0].seen.output, bit_column::pack({true, true, false}));
}

TEST_F(RowReaderTest, TheFreedStepsAreTheStepsCountedAtEveryInteriorRecordOnEachRow) {
    const cut_region region{.interior = {3, 1, 2}, .edges = {}, .reads_arguments = true};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first, &second});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].interior_steps, 6u);
    EXPECT_EQ(rows[1].interior_steps, 60u);
}

TEST_F(RowReaderTest, TheStepsAreCountedOnTheEvaluationsOwnRecords) {
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    EXPECT_CALL(count_steps, count_steps(Ref(first.records.at(3)))).WillOnce(Return(7));
    EXPECT_CALL(count_steps, count_steps(Ref(second.records.at(3)))).WillOnce(Return(9));
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first, &second});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].interior_steps, 7u);
    EXPECT_EQ(rows[1].interior_steps, 9u);
}
