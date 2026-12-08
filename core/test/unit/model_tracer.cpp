#include <any>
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

struct MockFitExample {
    MOCK_METHOD(std::optional<record>, fit_example, (const function_definition&, const example&, size_t&), (const));
};
struct MockSetBudget {
    MOCK_METHOD(void, set_budget, (size_t));
};
struct MockSetRecords {
    MOCK_METHOD(void, set_records, (std::vector<record>));
};

struct ModelTracerTest : public ::testing::Test {
    NiceMock<MockFitExample> fit_example;
    NiceMock<MockSetBudget> set_budget;
    NiceMock<MockSetRecords> set_records;
    model_tracer<NiceMock<MockFitExample>, NiceMock<MockSetBudget>, NiceMock<MockSetRecords>> sut{
        fit_example, set_budget, set_records};

    function_definition model{.name = "model", .function_type = nullptr, .callable = {}, .expression = nullptr};
    std::vector<example> examples{example{.inputs = {std::any(1)}, .output = std::any(2)},
                                  example{.inputs = {std::any(5)}, .output = std::any(6)},
                                  example{.inputs = {std::any(3)}, .output = std::any(4)}};

    // Fits every example, spending as many steps as its input; an example whose input is `refused` fails.
    void fit_all_but(int refused) {
        ON_CALL(fit_example, fit_example(_, _, _))
            .WillByDefault([refused](const function_definition&, const example& seen, size_t& remaining_steps) {
                const int input = std::any_cast<int>(seen.inputs[0]);
                remaining_steps -= input;
                if (input == refused) return std::optional<record>();
                return std::optional<record>(record{.output = seen.output, .steps = size_t(input), .evaluations = {}});
            });
    }
};

}

TEST_F(ModelTracerTest, EveryExampleIsFitOnTheModelInOrder) {
    fit_all_but(0);
    InSequence in_order;
    for (const example& seen : examples)
        EXPECT_CALL(fit_example, fit_example(Ref(model), Ref(seen), _));
    sut.trace_model(model, examples, 50);
}

TEST_F(ModelTracerTest, EachExampleHasItsOwnFullBudget) {
    std::vector<size_t> budgets;
    EXPECT_CALL(fit_example, fit_example(_, _, _))
        .Times(3)
        .WillRepeatedly([&budgets](const function_definition&, const example& seen, size_t& remaining_steps) {
            budgets.push_back(remaining_steps);
            remaining_steps = 0;
            return std::optional<record>(record{.output = seen.output, .steps = 0, .evaluations = {}});
        });
    sut.trace_model(model, examples, 50);
    EXPECT_EQ(budgets, (std::vector<size_t>{50, 50, 50}));
}

TEST_F(ModelTracerTest, WithNoBudgetGivenEachExampleHasTheDefault) {
    EXPECT_CALL(fit_example, fit_example(_, _, _))
        .Times(3)
        .WillRepeatedly([](const function_definition&, const example& seen, size_t& remaining_steps) {
            EXPECT_EQ(remaining_steps, k_core_default_budget);
            return std::optional<record>(record{.output = seen.output, .steps = 0, .evaluations = {}});
        });
    EXPECT_CALL(set_budget, set_budget(k_core_default_budget));
    EXPECT_TRUE(sut.trace_model(model, examples));
}

TEST_F(ModelTracerTest, WhenEveryExampleFitsItSucceeds) {
    fit_all_but(0);
    EXPECT_TRUE(sut.trace_model(model, examples, 50));
}

TEST_F(ModelTracerTest, WhenEveryExampleFitsTheBudgetIsSet) {
    fit_all_but(0);
    EXPECT_CALL(set_budget, set_budget(50));
    sut.trace_model(model, examples, 50);
}

TEST_F(ModelTracerTest, WhenEveryExampleFitsTheRecordsAreSetOnePerExampleInOrder) {
    fit_all_but(0);
    EXPECT_CALL(set_records, set_records(_)).WillOnce([](std::vector<record> records) {
        ASSERT_EQ(records.size(), 3u);
        EXPECT_EQ(std::any_cast<int>(records[0].output), 2);
        EXPECT_EQ(records[0].steps, 1u);
        EXPECT_EQ(std::any_cast<int>(records[1].output), 6);
        EXPECT_EQ(records[1].steps, 5u);
        EXPECT_EQ(std::any_cast<int>(records[2].output), 4);
        EXPECT_EQ(records[2].steps, 3u);
    });
    sut.trace_model(model, examples, 50);
}

TEST_F(ModelTracerTest, WhenAnExampleDoesNotFitItFails) {
    fit_all_but(5);
    EXPECT_FALSE(sut.trace_model(model, examples, 50));
}

TEST_F(ModelTracerTest, WhenAnExampleDoesNotFitNothingIsKept) {
    StrictMock<MockSetBudget> strict_budget;
    StrictMock<MockSetRecords> strict_records;
    model_tracer<NiceMock<MockFitExample>, StrictMock<MockSetBudget>, StrictMock<MockSetRecords>> strict_sut{
        fit_example, strict_budget, strict_records};
    fit_all_but(3);
    EXPECT_FALSE(strict_sut.trace_model(model, examples, 50));
}

TEST_F(ModelTracerTest, TheExamplesAfterOneThatDoesNotFitAreNotFit) {
    fit_all_but(1);
    EXPECT_CALL(fit_example, fit_example(_, Ref(examples[0]), _));
    EXPECT_CALL(fit_example, fit_example(_, Ref(examples[1]), _)).Times(0);
    EXPECT_CALL(fit_example, fit_example(_, Ref(examples[2]), _)).Times(0);
    sut.trace_model(model, examples, 50);
}

TEST_F(ModelTracerTest, WithNoExamplesItSucceedsAndSetsNoRecords) {
    EXPECT_CALL(fit_example, fit_example(_, _, _)).Times(0);
    EXPECT_CALL(set_budget, set_budget(50));
    EXPECT_CALL(set_records, set_records(_)).WillOnce([](std::vector<record> records) {
        EXPECT_TRUE(records.empty());
    });
    EXPECT_TRUE(sut.trace_model(model, {}, 50));
}
