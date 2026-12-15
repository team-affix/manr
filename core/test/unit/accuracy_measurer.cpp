#include <cstddef>
#include <limits>
#include <map>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/accuracy_measurer.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

// A model of two inputs with two roots, 1 and 2: root 1 gives the first input and root 2 the and of both. Its
// callable makes one evaluation with a record at each root, as a model's call does, and counts the steps left it was
// handed.
struct AccuracyMeasurerTest : public ::testing::Test {
    accuracy_measurer sut;

    std::shared_ptr<expression> syntax = std::make_shared<expression>(
        expression{.parameter_count = 2, .roots = {1, 2}, .nodes = {}});
    std::vector<size_t> handed_steps;
    function_definition model{
        .name = "model",
        .parameter_count = 2,
        .callable =
            [this](record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) {
                handed_steps.push_back(remaining_steps);
                auto made = std::make_unique<evaluation>(evaluation{.expression = syntax, .arguments = arguments,
                                                                    .records = {}, .owners = {}});
                made->records.emplace(1, record{.output = arguments[0], .steps = 0, .evaluations = {}});
                made->records.emplace(2,
                                      record{.output = arguments[0] && arguments[1], .steps = 0, .evaluations = {}});
                owner.evaluations.push_back(std::move(made));
                return arguments[0];
            },
        .expression = syntax};
};

}

TEST_F(AccuracyMeasurerTest, NoSamplesMeasureAsWhollyAccurate) {
    EXPECT_EQ(sut.measure_accuracy(model, {}), (accuracy{.bits = 1.0, .rows = 1.0}));
}

TEST_F(AccuracyMeasurerTest, AModelRightOnEveryBitIsWhollyAccurate) {
    const std::vector<sample> samples{sample{.inputs = {true, true}, .outputs = {true, true}},
                                      sample{.inputs = {true, false}, .outputs = {true, false}},
                                      sample{.inputs = {false, true}, .outputs = {false, false}}};
    EXPECT_EQ(sut.measure_accuracy(model, samples), (accuracy{.bits = 1.0, .rows = 1.0}));
}

TEST_F(AccuracyMeasurerTest, RightBitsAreCountedAcrossEveryRootOfEverySample) {
    const std::vector<sample> samples{sample{.inputs = {true, true}, .outputs = {true, false}},
                                      sample{.inputs = {false, false}, .outputs = {true, true}}};
    EXPECT_DOUBLE_EQ(sut.measure_accuracy(model, samples).bits, 0.25);
}

TEST_F(AccuracyMeasurerTest, EachRootIsComparedWithItsOwnOutputBit) {
    const std::vector<sample> samples{sample{.inputs = {true, false}, .outputs = {false, true}}};
    EXPECT_DOUBLE_EQ(sut.measure_accuracy(model, samples).bits, 0.0);
}

TEST_F(AccuracyMeasurerTest, TheModelIsRunOncePerSampleWithNoStepBudget) {
    const std::vector<sample> samples{sample{.inputs = {true, true}, .outputs = {true, true}},
                                      sample{.inputs = {false, true}, .outputs = {false, false}}};
    sut.measure_accuracy(model, samples);
    EXPECT_EQ(handed_steps,
              (std::vector<size_t>{std::numeric_limits<size_t>::max(), std::numeric_limits<size_t>::max()}));
}

TEST_F(AccuracyMeasurerTest, ASampleCountsAsRightOnlyWhenEveryOutputBitIsRight) {
    // The first sample is wholly right, the second right on its first bit alone, the third wrong on both.
    const std::vector<sample> samples{sample{.inputs = {true, true}, .outputs = {true, true}},
                                      sample{.inputs = {true, true}, .outputs = {true, false}},
                                      sample{.inputs = {false, false}, .outputs = {true, true}},
                                      sample{.inputs = {false, true}, .outputs = {false, false}}};
    const accuracy measured = sut.measure_accuracy(model, samples);
    EXPECT_DOUBLE_EQ(measured.rows, 0.5);
    EXPECT_DOUBLE_EQ(measured.bits, 5.0 / 8.0);
}
