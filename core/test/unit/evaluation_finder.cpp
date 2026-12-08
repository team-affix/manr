#include <any>
#include <memory>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/evaluation_finder.hpp"

namespace {

// `found` is the expression searched for, `other` any other. Records are keyed by node IDs that are unique across
// both expressions; the node maps of the expressions are never read.
struct EvaluationFinderTest : public ::testing::Test {
    evaluation_finder sut;
    std::shared_ptr<const expression> found =
        std::make_shared<const expression>(expression{.parameter_types = {}, .root = 1, .nodes = {}});
    std::shared_ptr<const expression> other =
        std::make_shared<const expression>(expression{.parameter_types = {}, .root = 5, .nodes = {}});
    record from{.output = {}, .steps = 0, .evaluations = {}};

    static record make_record() { return record{.output = {}, .steps = 0, .evaluations = {}}; }
    static evaluation* add_evaluation(record& owner, std::shared_ptr<const expression> evaluated) {
        owner.evaluations.push_back(std::make_unique<evaluation>(
            evaluation{.expression = std::move(evaluated), .arguments = {}, .records = {}}));
        return owner.evaluations.back().get();
    }
    static record& add_record(evaluation& owner, node_id id) {
        return owner.records.emplace(id, make_record()).first->second;
    }
};

}

TEST_F(EvaluationFinderTest, ARecordThatMadeNoEvaluationsHoldsNone) {
    EXPECT_TRUE(sut.find_evaluations(from, found.get(), {}).empty());
}

TEST_F(EvaluationFinderTest, AnEvaluationOfTheExpressionMadeAtTheRecordIsFound) {
    evaluation* const made = add_evaluation(from, found);
    EXPECT_EQ(sut.find_evaluations(from, found.get(), {}), (std::vector<evaluation*>{made}));
}

TEST_F(EvaluationFinderTest, EvaluationsOfOtherExpressionsAreNotFound) {
    add_evaluation(from, other);
    EXPECT_TRUE(sut.find_evaluations(from, found.get(), {}).empty());
}

TEST_F(EvaluationFinderTest, EveryEvaluationMadeAtTheRecordIsFoundInOrder) {
    evaluation* const first = add_evaluation(from, found);
    add_evaluation(from, other);
    evaluation* const second = add_evaluation(from, found);
    EXPECT_EQ(sut.find_evaluations(from, found.get(), {}), (std::vector<evaluation*>{first, second}));
}

TEST_F(EvaluationFinderTest, EvaluationsUnderAnotherExpressionsRecordsAreFound) {
    evaluation* const outer = add_evaluation(from, other);
    evaluation* const inner = add_evaluation(add_record(*outer, 5), found);
    EXPECT_EQ(sut.find_evaluations(from, found.get(), {}), (std::vector<evaluation*>{inner}));
}

TEST_F(EvaluationFinderTest, AnOuterEvaluationComesBeforeTheEvaluationsUnderIt) {
    evaluation* const outer = add_evaluation(from, found);
    evaluation* const inner = add_evaluation(add_record(*outer, 1), found);
    evaluation* const after = add_evaluation(from, found);
    EXPECT_EQ(sut.find_evaluations(from, found.get(), {}), (std::vector<evaluation*>{outer, inner, after}));
}

TEST_F(EvaluationFinderTest, EvaluationsUnderEveryRecordOfAnEvaluationAreFoundInNodeOrder) {
    evaluation* const outer = add_evaluation(from, other);
    evaluation* const under_six = add_evaluation(add_record(*outer, 6), found);
    evaluation* const under_five = add_evaluation(add_record(*outer, 5), found);
    EXPECT_EQ(sut.find_evaluations(from, found.get(), {}), (std::vector<evaluation*>{under_five, under_six}));
}

TEST_F(EvaluationFinderTest, NothingUnderASkippedNodesRecordIsFound) {
    evaluation* const outer = add_evaluation(from, found);
    add_evaluation(add_record(*outer, 1), found);
    evaluation* const kept = add_evaluation(add_record(*outer, 2), found);
    add_evaluation(add_record(*kept, 3), found);
    EXPECT_EQ(sut.find_evaluations(from, found.get(), {1, 3}), (std::vector<evaluation*>{outer, kept}));
}

TEST_F(EvaluationFinderTest, TheStartingRecordIsSearchedEvenIfItsNodeIsSkipped) {
    evaluation* const made = add_evaluation(from, found);
    EXPECT_EQ(sut.find_evaluations(from, found.get(), {1, 5}), (std::vector<evaluation*>{made}));
}
