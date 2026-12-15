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

// A cut of node 3 over edges 1 and 2, inside an expression whose root is 5. The evaluation at index I gives node N
// the output "N + I is odd" and has the arguments (I is 0, I is 1); the step counter gives a record its own `steps`.
struct RowReaderTest : public ::testing::Test {
    NiceMock<MockCountSteps> count_steps;
    row_reader<NiceMock<MockCountSteps>> sut{count_steps};
    std::shared_ptr<const expression> read_expression =
        std::make_shared<const expression>(expression{.parameter_count = 0, .roots = {5}, .nodes = {}});
    cut read{.expression = nullptr, .root = 3, .frontier = {1, 2}};
    record root{.output = {}, .steps = 0, .evaluations = {}};
    evaluation first = make_evaluation(0);
    evaluation second = make_evaluation(1);

    void SetUp() override {
        ON_CALL(count_steps, count_steps(_)).WillByDefault([](const record& counted) { return counted.steps; });
    }
    evaluation make_evaluation(int index) const {
        evaluation made{.expression = read_expression, .arguments = {index == 0, index == 1}, .records = {}};
        for (const node_id id : {1, 2, 3, 4, 5})
            made.records.emplace(id, record{.output = (id + index) % 2 == 1, .steps = id, .evaluations = {}});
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

TEST_F(RowReaderTest, ARowSawTheEdgesOutputsAndGaveTheRootsOutput) {
    const cut_region region{.interior = {3}, .edges = {2, 1}, .reads_arguments = false};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first, &second});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].example.inputs, (std::vector<bool>{false, true}));
    EXPECT_TRUE(rows[0].example.output);
    EXPECT_EQ(rows[1].example.inputs, (std::vector<bool>{true, false}));
    EXPECT_FALSE(rows[1].example.output);
}

TEST_F(RowReaderTest, ACutReadingTheArgumentsSeesTheEvaluationsArgumentsAfterItsEdges) {
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&second});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].example.inputs, (std::vector<bool>{false, false, true}));
}

TEST_F(RowReaderTest, ACutWithNoInputsSeesNothing) {
    const cut_region region{.interior = {3}, .edges = {}, .reads_arguments = false};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_TRUE(rows[0].example.inputs.empty());
}

TEST_F(RowReaderTest, TheFreedStepsAreTheStepsCountedAtEveryInteriorRecord) {
    const cut_region region{.interior = {3, 1, 2}, .edges = {}, .reads_arguments = true};
    const std::vector<cut_row> rows = sut.read_rows(read, region, root, {&first});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].interior_steps, 6u);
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
