#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_tracer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::StrictMock;

struct MockFitSample {
    MOCK_METHOD(std::optional<record>, fit_sample, (const function_definition&, const sample&, size_t&), (const));
};
struct MockSetBudget {
    MOCK_METHOD(void, set_budget, (size_t));
};
struct MockSetRecords {
    MOCK_METHOD(void, set_records, (std::vector<record>, std::vector<size_t>));
};

struct ModelTracerTest : public ::testing::Test {
    NiceMock<MockFitSample> fit_sample;
    NiceMock<MockSetBudget> set_budget;
    NiceMock<MockSetRecords> set_records;
    model_tracer<NiceMock<MockFitSample>, NiceMock<MockSetBudget>, NiceMock<MockSetRecords>> sut{
        fit_sample, set_budget, set_records};

    function_definition model{.name = "model", .parameter_count = 2, .callable = {}, .expression = nullptr};
    // Each sample's inputs spell, as a binary number, how many steps fitting it spends: 1, 3 and 2.
    std::vector<sample> samples{sample{.inputs = {false, true}, .outputs = {true}},
                                sample{.inputs = {true, true}, .outputs = {false}},
                                sample{.inputs = {true, false}, .outputs = {true}}};

    static size_t find_cost(const sample& seen) {
        return (seen.inputs[0] ? 2 : 0) + (seen.inputs[1] ? 1 : 0);
    }

    // Fits every sample, spending its cost; the sample costing `refused` fails.
    void fit_all_but(size_t refused) {
        ON_CALL(fit_sample, fit_sample(_, _, _))
            .WillByDefault([refused](const function_definition&, const sample& seen, size_t& remaining_steps) {
                const size_t cost = find_cost(seen);
                remaining_steps -= cost;
                if (cost == refused) return std::optional<record>();
                return std::optional<record>(record{.output = seen.outputs[0], .steps = cost, .evaluations = {}});
            });
    }
};

}

TEST_F(ModelTracerTest, EverySampleIsFitOnTheModelInOrder) {
    fit_all_but(0);
    InSequence in_order;
    for (const sample& seen : samples)
        EXPECT_CALL(fit_sample, fit_sample(Ref(model), Ref(seen), _));
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, EachSampleHasItsOwnFullBudget) {
    std::vector<size_t> budgets;
    EXPECT_CALL(fit_sample, fit_sample(_, _, _))
        .Times(3)
        .WillRepeatedly([&budgets](const function_definition&, const sample& seen, size_t& remaining_steps) {
            budgets.push_back(remaining_steps);
            remaining_steps = 0;
            return std::optional<record>(record{.output = seen.outputs[0], .steps = 0, .evaluations = {}});
        });
    sut.trace_model(model, samples, 50);
    EXPECT_EQ(budgets, (std::vector<size_t>{50, 50, 50}));
}

TEST_F(ModelTracerTest, WithNoBudgetGivenEachSampleHasTheDefault) {
    EXPECT_CALL(fit_sample, fit_sample(_, _, _))
        .Times(3)
        .WillRepeatedly([](const function_definition&, const sample& seen, size_t& remaining_steps) {
            EXPECT_EQ(remaining_steps, k_core_default_budget);
            return std::optional<record>(record{.output = seen.outputs[0], .steps = 0, .evaluations = {}});
        });
    EXPECT_CALL(set_budget, set_budget(k_core_default_budget));
    EXPECT_TRUE(sut.trace_model(model, samples));
}

TEST_F(ModelTracerTest, WhenEverySampleFitsItSucceeds) {
    fit_all_but(0);
    EXPECT_TRUE(sut.trace_model(model, samples, 50));
}

TEST_F(ModelTracerTest, WhenEverySampleFitsTheBudgetIsSet) {
    fit_all_but(0);
    EXPECT_CALL(set_budget, set_budget(50));
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, WhenEverySampleFitsTheRecordsAreSetOnePerSampleInOrder) {
    fit_all_but(0);
    EXPECT_CALL(set_records, set_records(_, _)).WillOnce([](std::vector<record> records, std::vector<size_t>) {
        ASSERT_EQ(records.size(), 3u);
        EXPECT_TRUE(records[0].output);
        EXPECT_EQ(records[0].steps, 1u);
        EXPECT_FALSE(records[1].output);
        EXPECT_EQ(records[1].steps, 3u);
        EXPECT_TRUE(records[2].output);
        EXPECT_EQ(records[2].steps, 2u);
    });
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, WhenASampleDoesNotFitItFails) {
    fit_all_but(3);
    EXPECT_FALSE(sut.trace_model(model, samples, 50));
}

TEST_F(ModelTracerTest, WhenASampleDoesNotFitNothingIsKept) {
    StrictMock<MockSetBudget> strict_budget;
    StrictMock<MockSetRecords> strict_records;
    model_tracer<NiceMock<MockFitSample>, StrictMock<MockSetBudget>, StrictMock<MockSetRecords>> strict_sut{
        fit_sample, strict_budget, strict_records};
    fit_all_but(2);
    EXPECT_FALSE(strict_sut.trace_model(model, samples, 50));
}

TEST_F(ModelTracerTest, TheSamplesAfterOneThatDoesNotFitAreNotFit) {
    fit_all_but(1);
    EXPECT_CALL(fit_sample, fit_sample(_, Ref(samples[0]), _));
    EXPECT_CALL(fit_sample, fit_sample(_, Ref(samples[1]), _)).Times(0);
    EXPECT_CALL(fit_sample, fit_sample(_, Ref(samples[2]), _)).Times(0);
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, WithNoSamplesItSucceedsAndSetsNoRecords) {
    EXPECT_CALL(fit_sample, fit_sample(_, _, _)).Times(0);
    EXPECT_CALL(set_budget, set_budget(50));
    EXPECT_CALL(set_records, set_records(_, _)).WillOnce([](std::vector<record> records, std::vector<size_t>) {
        EXPECT_TRUE(records.empty());
    });
    EXPECT_TRUE(sut.trace_model(model, {}, 50));
}

TEST_F(ModelTracerTest, WhenEverySampleFitsTheStepsEachTookAreSetWithTheRecordsInOrder) {
    fit_all_but(0);
    EXPECT_CALL(set_records, set_records(_, std::vector<size_t>{1, 3, 2}));
    sut.trace_model(model, samples, 50);
}

TEST_F(ModelTracerTest, WithNoSamplesNoStepsAreSet) {
    EXPECT_CALL(set_records, set_records(_, std::vector<size_t>{}));
    EXPECT_TRUE(sut.trace_model(model, {}, 50));
}
