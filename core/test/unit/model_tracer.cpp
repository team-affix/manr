#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_tracer.hpp"
#include "value_objects/bit_column.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::StrictMock;

struct MockTransposeSamples {
    MOCK_METHOD(sample_columns, transpose_samples, (const std::vector<sample>&), (const));
};
struct MockFitSamples {
    MOCK_METHOD(std::optional<record>, fit_samples, (const function_definition&, const sample_columns&, size_t&),
                (const));
};
struct MockSetBudget {
    MOCK_METHOD(void, set_budget, (size_t));
};
struct MockSetRecords {
    MOCK_METHOD(void, set_records, (std::vector<record>, std::vector<size_t>));
};

// Three samples of two inputs, each row different, and their columns, which the transposer is stubbed to give.
struct ModelTracerTest : public ::testing::Test {
    NiceMock<MockTransposeSamples> transpose_samples;
    NiceMock<MockFitSamples> fit_samples;
    NiceMock<MockSetBudget> set_budget;
    NiceMock<MockSetRecords> set_records;
    model_tracer<NiceMock<MockTransposeSamples>, NiceMock<MockFitSamples>, NiceMock<MockSetBudget>,
                 NiceMock<MockSetRecords>>
        sut{transpose_samples, fit_samples, set_budget, set_records};

    function_definition model{.name = "model", .parameter_count = 2, .callable = {}, .expression = nullptr};
    std::vector<sample> samples{sample{.inputs = {false, true}, .outputs = {true}},
                                sample{.inputs = {true, true}, .outputs = {false}},
                                sample{.inputs = {true, false}, .outputs = {true}}};
    sample_columns transposed{
        .inputs = columns{.row_count = 3,
                          .bits = {bit_column::pack({false, true, true}), bit_column::pack({true, true, false})}},
        .outputs = columns{.row_count = 3, .bits = {bit_column::pack({true, false, true})}}};

    void SetUp() override {
        ON_CALL(transpose_samples, transpose_samples(_)).WillByDefault(Return(transposed));
    }

    // Fits the samples, spending `cost` steps of each row's counter; fails, after spending them, if `fits` is false.
    void fit_at_cost(size_t cost, bool fits) {
        ON_CALL(fit_samples, fit_samples(_, _, _))
            .WillByDefault([cost, fits](const function_definition&, const sample_columns& seen,
                                        size_t& remaining_steps) {
                remaining_steps -= cost;
                if (!fits) return std::optional<record>();
                return std::optional<record>(record{.outputs = seen.outputs.bits[0], .steps = 1, .evaluations = {}});
            });
    }
};

}

TEST_F(ModelTracerTest, TheSamplesAreTransposedOnce) {
    fit_at_cost(2, true);
    EXPECT_CALL(transpose_samples, transpose_samples(samples)).WillOnce(Return(transposed));
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, EverySampleIsFitOnTheModelInOneCallOnTheirColumns) {
    fit_at_cost(2, true);
    EXPECT_CALL(fit_samples, fit_samples(Ref(model), transposed, _));
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, TheCallHasTheFullBudgetOfEachRow) {
    EXPECT_CALL(fit_samples, fit_samples(_, _, _))
        .WillOnce([](const function_definition&, const sample_columns& seen, size_t& remaining_steps) {
            EXPECT_EQ(remaining_steps, 50u);
            remaining_steps = 0;
            return std::optional<record>(record{.outputs = seen.outputs.bits[0], .steps = 0, .evaluations = {}});
        });
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, WithNoBudgetGivenEachRowHasTheDefault) {
    EXPECT_CALL(fit_samples, fit_samples(_, _, _))
        .WillOnce([](const function_definition&, const sample_columns& seen, size_t& remaining_steps) {
            EXPECT_EQ(remaining_steps, k_core_default_budget);
            return std::optional<record>(record{.outputs = seen.outputs.bits[0], .steps = 0, .evaluations = {}});
        });
    EXPECT_CALL(set_budget, set_budget(k_core_default_budget));
    EXPECT_TRUE(sut.trace_model(model, samples));
}

TEST_F(ModelTracerTest, WhenEverySampleFitsItSucceeds) {
    fit_at_cost(2, true);
    EXPECT_TRUE(sut.trace_model(model, samples, 50));
}

TEST_F(ModelTracerTest, WhenEverySampleFitsTheBudgetIsSet) {
    fit_at_cost(2, true);
    EXPECT_CALL(set_budget, set_budget(50));
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, WhenEverySampleFitsOneRecordForThemAllIsSet) {
    fit_at_cost(2, true);
    EXPECT_CALL(set_records, set_records(_, _)).WillOnce([](std::vector<record> records, std::vector<size_t>) {
        ASSERT_EQ(records.size(), 1u);
        EXPECT_EQ(records[0].outputs, bit_column::pack({true, false, true}));
        EXPECT_EQ(records[0].steps, 1u);
    });
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, WhenEverySampleFitsTheStepsEachRowTookAreSetWithTheRecord) {
    fit_at_cost(7, true);
    EXPECT_CALL(set_records, set_records(_, std::vector<size_t>{7}));
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, ARowThatSpendsItsWholeBudgetTakesItAll) {
    fit_at_cost(50, true);
    EXPECT_CALL(set_records, set_records(_, std::vector<size_t>{50}));
    EXPECT_TRUE(sut.trace_model(model, samples, 50));
}

TEST_F(ModelTracerTest, OneSampleIsFitAndKeptAlone) {
    const std::vector<sample> one{samples[1]};
    const sample_columns one_transposed{
        .inputs = columns{.row_count = 1, .bits = {bit_column::pack({true}), bit_column::pack({true})}},
        .outputs = columns{.row_count = 1, .bits = {bit_column::pack({false})}}};
    EXPECT_CALL(transpose_samples, transpose_samples(one)).WillOnce(Return(one_transposed));
    EXPECT_CALL(fit_samples, fit_samples(Ref(model), one_transposed, _))
        .WillOnce([](const function_definition&, const sample_columns& seen, size_t& remaining_steps) {
            remaining_steps -= 3;
            return std::optional<record>(record{.outputs = seen.outputs.bits[0], .steps = 1, .evaluations = {}});
        });
    EXPECT_CALL(set_records, set_records(_, std::vector<size_t>{3}))
        .WillOnce([](std::vector<record> records, std::vector<size_t>) {
            ASSERT_EQ(records.size(), 1u);
            EXPECT_EQ(records[0].outputs, bit_column::pack({false}));
        });
    EXPECT_TRUE(sut.trace_model(model, one, 50));
}

TEST_F(ModelTracerTest, WhenASampleDoesNotFitItFails) {
    fit_at_cost(2, false);
    EXPECT_FALSE(sut.trace_model(model, samples, 50));
}

TEST_F(ModelTracerTest, WhenASampleDoesNotFitNothingIsKept) {
    StrictMock<MockSetBudget> strict_budget;
    StrictMock<MockSetRecords> strict_records;
    model_tracer<NiceMock<MockTransposeSamples>, NiceMock<MockFitSamples>, StrictMock<MockSetBudget>,
                 StrictMock<MockSetRecords>>
        strict_sut{transpose_samples, fit_samples, strict_budget, strict_records};
    fit_at_cost(2, false);
    EXPECT_FALSE(strict_sut.trace_model(model, samples, 50));
}

TEST_F(ModelTracerTest, WithNoSamplesItSucceedsAndSetsNoRecords) {
    EXPECT_CALL(fit_samples, fit_samples(_, _, _)).Times(0);
    EXPECT_CALL(set_budget, set_budget(50));
    EXPECT_CALL(set_records, set_records(_, _)).WillOnce([](std::vector<record> records, std::vector<size_t>) {
        EXPECT_TRUE(records.empty());
    });
    EXPECT_TRUE(sut.trace_model(model, {}, 50));
}

TEST_F(ModelTracerTest, WithNoSamplesNoStepsAreSet) {
    EXPECT_CALL(set_records, set_records(_, std::vector<size_t>{}));
    EXPECT_TRUE(sut.trace_model(model, {}, 50));
}

TEST_F(ModelTracerTest, WithNoSamplesNothingIsTransposed) {
    EXPECT_CALL(transpose_samples, transpose_samples(_)).Times(0);
    sut.trace_model(model, {}, 50);
}
