#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_replacer.hpp"
#include "value_objects/bit_column.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockReplaceSyntax {
    MOCK_METHOD(cut_call, replace_syntax, (const cut&, const cut_region&, std::shared_ptr<const function_definition>));
};
struct MockReplaceRecords {
    MOCK_METHOD(std::vector<record>, replace_records, (evaluation&, const cut_region&, const cut_call&, record),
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

// A replacement with two rows, each an evaluation of three data rows; the first row's call record gives the column
// 1, 0, 1 and the second's 0, 1, 1. The syntax replacer answers call node 100 with param node 101. The record replacer
// keeps the outputs column of each call record it is handed. The first row is under the first trace record, the
// second under the second; a record's count is its own steps.
struct CutReplacerTest : public ::testing::Test {
    NiceMock<MockReplaceSyntax> replace_syntax;
    NiceMock<MockReplaceRecords> replace_records;
    NiceMock<MockCountSteps> count_steps;
    NiceMock<MockGetSteps> get_steps;
    NiceMock<MockSetSteps> set_steps;
    cut_replacer<NiceMock<MockReplaceSyntax>, NiceMock<MockReplaceRecords>, NiceMock<MockCountSteps>,
                 NiceMock<MockGetSteps>, NiceMock<MockSetSteps>>
        sut{replace_syntax, replace_records, count_steps, get_steps, set_steps};

    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression replaced_expression{.parameter_count = 1, .roots = {5}, .nodes = {}};
    cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {1}};
    cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    cut_call call{.call_node = 100, .param_nodes = {101}};
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record first_root{.outputs = {}, .steps = 0, .evaluations = {}};
    record second_root{.outputs = {}, .steps = 0, .evaluations = {}};
    std::vector<bit_column> placed_outputs;

    void SetUp() override {
        ON_CALL(replace_syntax, replace_syntax(_, _, _)).WillByDefault(Return(call));
        ON_CALL(replace_records, replace_records(_, _, _, _))
            .WillByDefault([this](evaluation&, const cut_region&, const cut_call&, record call_record) {
                placed_outputs.push_back(call_record.outputs);
                return std::vector<record>{};
            });
        ON_CALL(count_steps, count_steps(_)).WillByDefault([](const record& counted) { return counted.steps; });
    }
    replacement make_replacement() {
        replacement written{.cut = replaced, .region = region, .candidate = candidate, .rows = {}};
        written.rows.push_back(replacement_row{.evaluation = &first,
                                               .trace_record = &first_root,
                                               .call = record{.outputs = bit_column::pack({true, false, true}),
                                                              .steps = 4,
                                                              .evaluations = {}}});
        written.rows.push_back(replacement_row{.evaluation = &second,
                                               .trace_record = &second_root,
                                               .call = record{.outputs = bit_column::pack({false, true, true}),
                                                              .steps = 1,
                                                              .evaluations = {}}});
        return written;
    }
};

}

TEST_F(CutReplacerTest, TheCutsSyntaxBecomesOneCallToTheCandidate) {
    EXPECT_CALL(replace_syntax, replace_syntax(replaced, region, candidate)).WillOnce(Return(call));
    sut.replace_cut(make_replacement());
}

TEST_F(CutReplacerTest, EveryRowsRecordsAreReplacedWithTheCallAfterTheSyntax) {
    InSequence in_order;
    EXPECT_CALL(replace_syntax, replace_syntax(_, _, _)).WillOnce(Return(call));
    EXPECT_CALL(replace_records, replace_records(Ref(first), region, call, _));
    EXPECT_CALL(replace_records, replace_records(Ref(second), region, call, _));
    sut.replace_cut(make_replacement());
}

TEST_F(CutReplacerTest, EachRowIsHandedItsOwnCallRecordInTheReplacementsOrder) {
    sut.replace_cut(make_replacement());
    EXPECT_EQ(placed_outputs, (std::vector<bit_column>{bit_column::pack({true, false, true}),
                                                       bit_column::pack({false, true, true})}));
}

TEST_F(CutReplacerTest, AReplacementWithNoRowsOnlyReplacesTheSyntax) {
    replacement written{.cut = replaced, .region = region, .candidate = candidate, .rows = {}};
    EXPECT_CALL(replace_syntax, replace_syntax(_, _, _)).WillOnce(Return(call));
    EXPECT_CALL(replace_records, replace_records(_, _, _, _)).Times(0);
    sut.replace_cut(std::move(written));
}

TEST_F(CutReplacerTest, EachRowsTraceRecordTakesTheCallsStepsInsteadOfTheRecordsTakenOut) {
    EXPECT_CALL(replace_records, replace_records(Ref(first), _, _, _)).WillOnce([] {
        std::vector<record> taken;
        taken.push_back(record{.outputs = {}, .steps = 2, .evaluations = {}});
        taken.push_back(record{.outputs = {}, .steps = 3, .evaluations = {}});
        return taken;
    });
    EXPECT_CALL(replace_records, replace_records(Ref(second), _, _, _)).WillOnce([] {
        std::vector<record> taken;
        taken.push_back(record{.outputs = {}, .steps = 5, .evaluations = {}});
        return taken;
    });
    ON_CALL(get_steps, get_steps(Ref(first_root))).WillByDefault(Return(20));
    ON_CALL(get_steps, get_steps(Ref(second_root))).WillByDefault(Return(10));
    EXPECT_CALL(set_steps, set_steps(Ref(first_root), 19u));
    EXPECT_CALL(set_steps, set_steps(Ref(second_root), 6u));
    sut.replace_cut(make_replacement());
}

TEST_F(CutReplacerTest, ARowWhoseRecordsTakeAsManyStepsAsTheCallLeavesItsTraceRecordUnchanged) {
    replacement written{.cut = replaced, .region = region, .candidate = candidate, .rows = {}};
    written.rows.push_back(replacement_row{.evaluation = &first,
                                           .trace_record = &first_root,
                                           .call = record{.outputs = {}, .steps = 3, .evaluations = {}}});
    EXPECT_CALL(replace_records, replace_records(_, _, _, _)).WillOnce([] {
        std::vector<record> taken;
        taken.push_back(record{.outputs = {}, .steps = 3, .evaluations = {}});
        return taken;
    });
    ON_CALL(get_steps, get_steps(Ref(first_root))).WillByDefault(Return(20));
    EXPECT_CALL(set_steps, set_steps(Ref(first_root), 20u));
    sut.replace_cut(std::move(written));
}
