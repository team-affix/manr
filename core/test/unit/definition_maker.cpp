#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/definition_maker.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockEvaluate {
    MOCK_METHOD(std::unique_ptr<evaluation>, evaluate, (std::shared_ptr<const expression>, columns, size_t&),
                (const));
};

// e(x0, x1) has its root at node 5. By default its evaluation gives true on every row it is handed.
struct DefinitionMakerTest : public ::testing::Test {
    NiceMock<MockEvaluate> evaluate;
    definition_maker<NiceMock<MockEvaluate>> sut{evaluate};

    std::shared_ptr<expression> e =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {5}, .nodes = {}});
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    columns arguments{.row_count = 3,
                      .bits = {bit_column::pack({true, false, true}), bit_column::pack({false, false, true})}};

    void SetUp() override {
        ON_CALL(evaluate, evaluate(_, _, _))
            .WillByDefault([](std::shared_ptr<const expression> evaluated, columns values, size_t&) {
                const size_t row_count = values.row_count;
                std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                    evaluation{.expression = evaluated, .arguments = std::move(values), .records = {}, .owners = {}});
                made->records.emplace(evaluated->roots.front(), record{.outputs = bit_column::fill(row_count, true),
                                                                       .steps = 0,
                                                                       .evaluations = {}});
                return made;
            });
    }
};

}

TEST_F(DefinitionMakerTest, TheDefinitionHasTheGivenName) {
    EXPECT_EQ(sut.make_definition("f", e)->name, "f");
}

TEST_F(DefinitionMakerTest, TheDefinitionIsDefinedByTheExpression) {
    EXPECT_EQ(sut.make_definition("f", e)->expression, e);
}

TEST_F(DefinitionMakerTest, TheDefinitionTakesAsManyBitsAsTheExpression) {
    EXPECT_EQ(sut.make_definition("f", e)->parameter_count, 2u);
}

TEST_F(DefinitionMakerTest, CallingTheDefinitionEvaluatesTheExpressionOnTheArguments) {
    const std::shared_ptr<const function_definition> made = sut.make_definition("f", e);
    size_t remaining_steps = 10;
    EXPECT_CALL(evaluate, evaluate(std::shared_ptr<const expression>(e), arguments, _))
        .WillOnce([](std::shared_ptr<const expression> evaluated, columns values, size_t&) {
            std::unique_ptr<evaluation> made_evaluation = std::make_unique<evaluation>(
                evaluation{.expression = evaluated, .arguments = std::move(values), .records = {}, .owners = {}});
            made_evaluation->records.emplace(
                5, record{.outputs = bit_column::pack({false, true, false}), .steps = 0, .evaluations = {}});
            return made_evaluation;
        });
    EXPECT_EQ(made->callable(owner, remaining_steps, arguments), bit_column::pack({false, true, false}));
    EXPECT_EQ(owner.evaluations.size(), 1u);
}

TEST_F(DefinitionMakerTest, CallingTheDefinitionChargesOneStepToTheRecordAndTheCounter) {
    const std::shared_ptr<const function_definition> made = sut.make_definition("f", e);
    size_t remaining_steps = 10;
    EXPECT_CALL(evaluate, evaluate(_, _, _))
        .WillOnce([](std::shared_ptr<const expression> evaluated, columns values, size_t& remaining) {
            EXPECT_EQ(remaining, 9u);
            std::unique_ptr<evaluation> made_evaluation = std::make_unique<evaluation>(
                evaluation{.expression = evaluated, .arguments = values, .records = {}, .owners = {}});
            made_evaluation->records.emplace(
                5, record{.outputs = bit_column::fill(values.row_count, true), .steps = 0, .evaluations = {}});
            return made_evaluation;
        });
    made->callable(owner, remaining_steps, arguments);
    EXPECT_EQ(owner.steps, 1u);
    EXPECT_EQ(remaining_steps, 9u);
}

TEST_F(DefinitionMakerTest, AnExpressionWithNoParametersIsEvaluatedOnTheRowCountItIsHanded) {
    const std::shared_ptr<expression> nullary =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {5}, .nodes = {}});
    const std::shared_ptr<const function_definition> made = sut.make_definition("c", nullary);
    size_t remaining_steps = 10;
    const columns no_arguments{.row_count = 4, .bits = {}};
    EXPECT_CALL(evaluate, evaluate(_, no_arguments, _));
    EXPECT_EQ(made->callable(owner, remaining_steps, no_arguments), bit_column::pack(std::vector<bool>(4, true)));
}

TEST_F(DefinitionMakerTest, WithNoStepLeftCallingTheDefinitionThrowsWithoutEvaluating) {
    const std::shared_ptr<const function_definition> made = sut.make_definition("f", e);
    size_t remaining_steps = 0;
    EXPECT_CALL(evaluate, evaluate(_, _, _)).Times(0);
    EXPECT_THROW(made->callable(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_EQ(owner.steps, 0u);
}

TEST_F(DefinitionMakerTest, TheDefinitionKeepsItsExpressionAlive) {
    const std::shared_ptr<const function_definition> made = sut.make_definition("f", e);
    const std::weak_ptr<expression> watched = e;
    e.reset();
    EXPECT_FALSE(watched.expired());
    size_t remaining_steps = 10;
    EXPECT_EQ(made->callable(owner, remaining_steps, arguments), bit_column::pack({true, true, true}));
}
