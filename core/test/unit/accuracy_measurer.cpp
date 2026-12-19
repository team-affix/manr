#include <cstddef>
#include <limits>
#include <map>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/accuracy_measurer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockTransposeSamples {
    MOCK_METHOD(sample_columns, transpose_samples, (const std::vector<sample>&), (const));
};

struct MockReadBit {
    MOCK_METHOD(bool, read_bit, (const bit_column&, size_t), (const));
};

// A model of two inputs with two roots, 1 and 2: root 1 gives the first input and root 2 the and of both, on every
// row. Its callable makes one evaluation with a record at each root, as a model's call does, and notes the steps left
// and the arguments it was handed. The transposer is stubbed to give the columns each test spells out alongside its
// samples. The bit reader reads each bit for real.
struct AccuracyMeasurerTest : public ::testing::Test {
    NiceMock<MockTransposeSamples> transpose_samples;
    NiceMock<MockReadBit> read_bit;
    accuracy_measurer<NiceMock<MockTransposeSamples>, NiceMock<MockReadBit>> sut{transpose_samples, read_bit};

    std::shared_ptr<expression> syntax = std::make_shared<expression>(
        expression{.parameter_count = 2, .roots = {1, 2}, .nodes = {}});
    std::vector<size_t> handed_steps;
    std::vector<columns> handed_arguments;
    function_definition model{
        .name = "model",
        .parameter_count = 2,
        .callable =
            [this](record& owner, size_t& remaining_steps, const columns& arguments) {
                handed_steps.push_back(remaining_steps);
                handed_arguments.push_back(arguments);
                bit_column both = arguments.bits[0];
                for (size_t word = 0; word < both.words.size(); ++word)
                    both.words[word] &= arguments.bits[1].words[word];
                auto made = std::make_unique<evaluation>(evaluation{.expression = syntax, .arguments = arguments,
                                                                    .records = {}, .owners = {}});
                made->records.emplace(1, record{.outputs = arguments.bits[0], .steps = 0, .evaluations = {}});
                made->records.emplace(2, record{.outputs = both, .steps = 0, .evaluations = {}});
                owner.evaluations.push_back(std::move(made));
                return arguments.bits[0];
            },
        .expression = syntax};

    AccuracyMeasurerTest() {
        ON_CALL(read_bit, read_bit(_, _)).WillByDefault([](const bit_column& column, size_t row) {
            return ((column.words[row / 64] >> (row % 64)) & 1) == 1;
        });
    }

    // Stubs the transposer to give, for `samples`, the columns of their inputs and outputs.
    void transpose_to(const std::vector<sample>& samples, sample_columns transposed) {
        ON_CALL(transpose_samples, transpose_samples(samples)).WillByDefault(Return(transposed));
    }
};

}

TEST_F(AccuracyMeasurerTest, NoSamplesMeasureAsWhollyAccurate) {
    EXPECT_EQ(sut.measure_accuracy(model, {}),
              (accuracy{.bits = 1.0, .rows = 1.0, .wrong_bits_by_row = {}, .wrong_rows_by_bit = {}}));
}

TEST_F(AccuracyMeasurerTest, NoSamplesRunNothing) {
    EXPECT_CALL(transpose_samples, transpose_samples(_)).Times(0);
    sut.measure_accuracy(model, {});
    EXPECT_TRUE(handed_steps.empty());
}

TEST_F(AccuracyMeasurerTest, AModelRightOnEveryBitIsWhollyAccurate) {
    const std::vector<sample> samples{sample{.inputs = {true, true}, .outputs = {true, true}},
                                      sample{.inputs = {true, false}, .outputs = {true, false}},
                                      sample{.inputs = {false, true}, .outputs = {false, false}}};
    transpose_to(samples, sample_columns{
                              .inputs = columns{.row_count = 3, .bits = {bit_column::pack({true, true, false}),
                                                                         bit_column::pack({true, false, true})}},
                              .outputs = columns{.row_count = 3, .bits = {bit_column::pack({true, true, false}),
                                                                          bit_column::pack({true, false, false})}}});
    EXPECT_EQ(sut.measure_accuracy(model, samples),
              (accuracy{.bits = 1.0, .rows = 1.0, .wrong_bits_by_row = {0, 0, 0}, .wrong_rows_by_bit = {0, 0}}));
}

TEST_F(AccuracyMeasurerTest, RightBitsAreCountedAcrossEveryRootOfEverySample) {
    // Row 0 gives (1, 1) for (1, 0): one right. Row 1 gives (0, 0) for (1, 1): none right.
    const std::vector<sample> samples{sample{.inputs = {true, true}, .outputs = {true, false}},
                                      sample{.inputs = {false, false}, .outputs = {true, true}}};
    transpose_to(samples,
                 sample_columns{.inputs = columns{.row_count = 2, .bits = {bit_column::pack({true, false}),
                                                                           bit_column::pack({true, false})}},
                                .outputs = columns{.row_count = 2, .bits = {bit_column::pack({true, true}),
                                                                            bit_column::pack({false, true})}}});
    EXPECT_DOUBLE_EQ(sut.measure_accuracy(model, samples).bits, 0.25);
}

TEST_F(AccuracyMeasurerTest, EachRootIsComparedWithItsOwnOutputBit) {
    const std::vector<sample> samples{sample{.inputs = {true, false}, .outputs = {false, true}}};
    transpose_to(samples, sample_columns{.inputs = columns{.row_count = 1, .bits = {bit_column::pack({true}),
                                                                                    bit_column::pack({false})}},
                                         .outputs = columns{.row_count = 1, .bits = {bit_column::pack({false}),
                                                                                     bit_column::pack({true})}}});
    EXPECT_DOUBLE_EQ(sut.measure_accuracy(model, samples).bits, 0.0);
}

TEST_F(AccuracyMeasurerTest, EachRowIsComparedWithItsOwnOutputBits) {
    // The model gives (1, 0) on row 0 and (0, 0) on row 1; the outputs are those rows swapped, so every first bit is
    // wrong and every second bit right.
    const std::vector<sample> samples{sample{.inputs = {true, false}, .outputs = {false, false}},
                                      sample{.inputs = {false, true}, .outputs = {true, false}}};
    transpose_to(samples,
                 sample_columns{.inputs = columns{.row_count = 2, .bits = {bit_column::pack({true, false}),
                                                                           bit_column::pack({false, true})}},
                                .outputs = columns{.row_count = 2, .bits = {bit_column::pack({false, true}),
                                                                            bit_column::pack({false, false})}}});
    EXPECT_EQ(sut.measure_accuracy(model, samples),
              (accuracy{.bits = 0.5, .rows = 0.0, .wrong_bits_by_row = {1, 1}, .wrong_rows_by_bit = {2, 0}}));
}

TEST_F(AccuracyMeasurerTest, TheModelIsRunOnceOnEverySampleWithNoStepBudget) {
    const std::vector<sample> samples{sample{.inputs = {true, true}, .outputs = {true, true}},
                                      sample{.inputs = {false, true}, .outputs = {false, false}},
                                      sample{.inputs = {true, false}, .outputs = {true, false}}};
    const columns inputs{.row_count = 3, .bits = {bit_column::pack({true, false, true}),
                                                  bit_column::pack({true, true, false})}};
    transpose_to(samples, sample_columns{
                              .inputs = inputs,
                              .outputs = columns{.row_count = 3, .bits = {bit_column::pack({true, false, true}),
                                                                          bit_column::pack({true, false, false})}}});
    EXPECT_CALL(transpose_samples, transpose_samples(samples));
    sut.measure_accuracy(model, samples);
    EXPECT_EQ(handed_steps, (std::vector<size_t>{std::numeric_limits<size_t>::max()}));
    EXPECT_EQ(handed_arguments, (std::vector<columns>{inputs}));
}

TEST_F(AccuracyMeasurerTest, ASampleCountsAsRightOnlyWhenEveryOutputBitIsRight) {
    // The model gives (1, 1), (1, 1), (0, 0), (0, 0). The first sample is wholly right, the second right on its first
    // bit alone, the third wrong on both, the fourth wholly right.
    const std::vector<sample> samples{sample{.inputs = {true, true}, .outputs = {true, true}},
                                      sample{.inputs = {true, true}, .outputs = {true, false}},
                                      sample{.inputs = {false, false}, .outputs = {true, true}},
                                      sample{.inputs = {false, true}, .outputs = {false, false}}};
    transpose_to(samples,
                 sample_columns{.inputs = columns{.row_count = 4,
                                                  .bits = {bit_column::pack({true, true, false, false}),
                                                           bit_column::pack({true, true, false, true})}},
                                .outputs = columns{.row_count = 4,
                                                   .bits = {bit_column::pack({true, true, true, false}),
                                                            bit_column::pack({true, false, true, false})}}});
    const accuracy measured = sut.measure_accuracy(model, samples);
    EXPECT_DOUBLE_EQ(measured.rows, 0.5);
    EXPECT_DOUBLE_EQ(measured.bits, 5.0 / 8.0);
}

TEST_F(AccuracyMeasurerTest, ManyRowsOfMixedRightAndWrongAreCountedRowByRow) {
    // Eight rows over every pair of inputs, twice. The model gives (x0, x0 and x1). Rows 0, 3, 5 and 6 are wholly
    // right; rows 1 and 4 are wrong on their first bit, row 2 on its second, row 7 on both: 11 of 16 bits right.
    const std::vector<bool> x0{false, false, true, true, false, false, true, true};
    const std::vector<bool> x1{false, true, false, true, false, true, false, true};
    const std::vector<bool> first{false, true, true, true, true, false, true, false};
    const std::vector<bool> second{false, false, true, true, false, false, false, false};
    std::vector<sample> samples;
    for (size_t row = 0; row < 8; ++row)
        samples.push_back(sample{.inputs = {x0[row], x1[row]}, .outputs = {first[row], second[row]}});
    transpose_to(samples, sample_columns{.inputs = columns{.row_count = 8, .bits = {bit_column::pack(x0),
                                                                                    bit_column::pack(x1)}},
                                         .outputs = columns{.row_count = 8, .bits = {bit_column::pack(first),
                                                                                     bit_column::pack(second)}}});
    const accuracy measured = sut.measure_accuracy(model, samples);
    EXPECT_DOUBLE_EQ(measured.bits, 11.0 / 16.0);
    EXPECT_DOUBLE_EQ(measured.rows, 4.0 / 8.0);
}

TEST_F(AccuracyMeasurerTest, EachRowsWrongBitsAndEachOutputBitsWrongRowsAreCounted) {
    // As above: rows 1 and 4 are wrong on their first bit, row 2 on its second, row 7 on both.
    const std::vector<bool> x0{false, false, true, true, false, false, true, true};
    const std::vector<bool> x1{false, true, false, true, false, true, false, true};
    const std::vector<bool> first{false, true, true, true, true, false, true, false};
    const std::vector<bool> second{false, false, true, true, false, false, false, false};
    std::vector<sample> samples;
    for (size_t row = 0; row < 8; ++row)
        samples.push_back(sample{.inputs = {x0[row], x1[row]}, .outputs = {first[row], second[row]}});
    transpose_to(samples, sample_columns{.inputs = columns{.row_count = 8, .bits = {bit_column::pack(x0),
                                                                                    bit_column::pack(x1)}},
                                         .outputs = columns{.row_count = 8, .bits = {bit_column::pack(first),
                                                                                     bit_column::pack(second)}}});
    const accuracy measured = sut.measure_accuracy(model, samples);
    EXPECT_EQ(measured.wrong_bits_by_row, (std::vector<size_t>{0, 1, 1, 0, 1, 0, 0, 2}));
    EXPECT_EQ(measured.wrong_rows_by_bit, (std::vector<size_t>{3, 2}));
}
