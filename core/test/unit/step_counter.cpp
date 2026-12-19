#include <memory>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/step_counter.hpp"

namespace {

struct StepCounterTest : public ::testing::Test {
    step_counter sut;

    // An evaluation (its expression is not read) with one record per given step count.
    std::unique_ptr<evaluation> make_evaluation(std::vector<record> records) {
        std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
            evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}});
        node_id id = 0;
        for (record& inner : records)
            made->records.emplace(id++, std::move(inner));
        return made;
    }
    record make_record(size_t steps) {
        return record{.outputs = {}, .steps = steps, .evaluations = {}};
    }
};

}

TEST_F(StepCounterTest, ARecordWithNoEvaluationsTakesOnlyItsOwnSteps) {
    EXPECT_EQ(sut.count_steps(make_record(4)), 4u);
}

TEST_F(StepCounterTest, ARecordWithNoStepsAndNoEvaluationsTakesNone) {
    EXPECT_EQ(sut.count_steps(make_record(0)), 0u);
}

TEST_F(StepCounterTest, TheStepsOfEveryRecordInAnOwnedEvaluationAreAdded) {
    record counted = make_record(1);
    std::vector<record> inner;
    inner.push_back(make_record(2));
    inner.push_back(make_record(0));
    inner.push_back(make_record(5));
    counted.evaluations.push_back(make_evaluation(std::move(inner)));
    EXPECT_EQ(sut.count_steps(counted), 8u);
}

TEST_F(StepCounterTest, TheStepsOfEveryOwnedEvaluationAreAdded) {
    record counted = make_record(1);
    std::vector<record> first;
    first.push_back(make_record(3));
    std::vector<record> second;
    second.push_back(make_record(4));
    counted.evaluations.push_back(make_evaluation(std::move(first)));
    counted.evaluations.push_back(make_evaluation(std::move(second)));
    EXPECT_EQ(sut.count_steps(counted), 8u);
}

TEST_F(StepCounterTest, AnEmptyEvaluationAddsNothing) {
    record counted = make_record(2);
    counted.evaluations.push_back(make_evaluation({}));
    EXPECT_EQ(sut.count_steps(counted), 2u);
}

TEST_F(StepCounterTest, StepsAreCountedAllTheWayDown) {
    record deepest = make_record(7);
    std::vector<record> bottom;
    bottom.push_back(std::move(deepest));
    record middle = make_record(2);
    middle.evaluations.push_back(make_evaluation(std::move(bottom)));
    std::vector<record> top;
    top.push_back(std::move(middle));
    record counted = make_record(1);
    counted.evaluations.push_back(make_evaluation(std::move(top)));
    EXPECT_EQ(sut.count_steps(counted), 10u);
}

TEST_F(StepCounterTest, StepsArePerRowSoManyRowsCountNoMoreThanOne) {
    record counted{.outputs = bit_column::pack({true, false, true, false}), .steps = 1, .evaluations = {}};
    std::vector<record> inner;
    inner.push_back(record{.outputs = bit_column::pack({false, true, false, true}), .steps = 2, .evaluations = {}});
    counted.evaluations.push_back(make_evaluation(std::move(inner)));
    counted.evaluations.back()->arguments =
        columns{.row_count = 4, .bits = {bit_column::pack({true, true, false, false})}};
    EXPECT_EQ(sut.count_steps(counted), 3u);
}
