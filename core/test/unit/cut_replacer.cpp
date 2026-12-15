#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_replacer.hpp"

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

// A replacement with two rows; the first row's call record gives true and the second's false. The syntax replacer
// answers call node 100 with param node 101. The record replacer keeps the output of each call record it is handed.
struct CutReplacerTest : public ::testing::Test {
    NiceMock<MockReplaceSyntax> replace_syntax;
    NiceMock<MockReplaceRecords> replace_records;
    cut_replacer<NiceMock<MockReplaceSyntax>, NiceMock<MockReplaceRecords>> sut{replace_syntax, replace_records};

    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression replaced_expression{.parameter_count = 1, .roots = {5}, .nodes = {}};
    cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {1}};
    cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    cut_call call{.call_node = 100, .param_nodes = {101}};
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}};
    std::vector<bool> placed_outputs;

    void SetUp() override {
        ON_CALL(replace_syntax, replace_syntax(_, _, _)).WillByDefault(Return(call));
        ON_CALL(replace_records, replace_records(_, _, _, _))
            .WillByDefault([this](evaluation&, const cut_region&, const cut_call&, record call_record) {
                placed_outputs.push_back(call_record.output);
                return std::vector<record>{};
            });
    }
    replacement make_replacement() {
        replacement written{.cut = replaced, .region = region, .candidate = candidate, .rows = {}};
        written.rows.push_back(replacement_row{.evaluation = &first,
                                               .call = record{.output = true, .steps = 1, .evaluations = {}}});
        written.rows.push_back(replacement_row{.evaluation = &second,
                                               .call = record{.output = false, .steps = 1, .evaluations = {}}});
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
    EXPECT_EQ(placed_outputs, (std::vector<bool>{true, false}));
}

TEST_F(CutReplacerTest, AReplacementWithNoRowsOnlyReplacesTheSyntax) {
    replacement written{.cut = replaced, .region = region, .candidate = candidate, .rows = {}};
    EXPECT_CALL(replace_syntax, replace_syntax(_, _, _)).WillOnce(Return(call));
    EXPECT_CALL(replace_records, replace_records(_, _, _, _)).Times(0);
    sut.replace_cut(std::move(written));
}
