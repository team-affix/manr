#include <any>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/definition_maker.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockEvaluate {
    MOCK_METHOD(std::unique_ptr<evaluation>, evaluate,
                (std::shared_ptr<const expression>, std::vector<std::any>, size_t&), (const));
};
struct MockFindType {
    MOCK_METHOD(const type*, find_type, (const expression&, node_id), (const));
};
struct MockInternType {
    MOCK_METHOD(const type*, intern, (type));
};

// e(int, string) has its root at node 5, which gives a bool.
struct DefinitionMakerTest : public ::testing::Test {
    NiceMock<MockEvaluate> evaluate;
    NiceMock<MockFindType> find_type;
    NiceMock<MockInternType> intern_type;
    definition_maker<NiceMock<MockEvaluate>, NiceMock<MockFindType>, NiceMock<MockInternType>> sut{
        evaluate, find_type, intern_type};

    type int_type{.content = std::type_index(typeid(int))};
    type string_type{.content = std::type_index(typeid(std::string))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type interned{
        .content = function_signature{.parameter_types = {&int_type, &string_type}, .return_type = &bool_type}};
    std::shared_ptr<expression> e = std::make_shared<expression>(
        expression{.parameter_types = {&int_type, &string_type}, .root = 5, .nodes = {}});
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    std::any arguments[2] = {std::any(4), std::any(std::string("x"))};

    void SetUp() override {
        ON_CALL(find_type, find_type(_, _)).WillByDefault(Return(&bool_type));
        ON_CALL(intern_type, intern(_)).WillByDefault(Return(&interned));
        ON_CALL(evaluate, evaluate(_, _, _))
            .WillByDefault([](std::shared_ptr<const expression> evaluated, std::vector<std::any> values, size_t&) {
                std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                    evaluation{.expression = evaluated, .arguments = std::move(values), .records = {}});
                made->records.emplace(evaluated->root, record{.output = std::any(true), .steps = 0, .evaluations = {}});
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

TEST_F(DefinitionMakerTest, TheRootsTypeIsFoundInTheExpression) {
    EXPECT_CALL(find_type, find_type(Ref(*e), 5)).WillOnce(Return(&bool_type));
    sut.make_definition("f", e);
}

TEST_F(DefinitionMakerTest, ItsTypeIsTheInternedSignatureOfTheParametersAndTheRootsType) {
    EXPECT_CALL(intern_type, intern(type{.content = function_signature{.parameter_types = {&int_type, &string_type},
                                                                        .return_type = &bool_type}}))
        .WillOnce(Return(&interned));
    EXPECT_EQ(sut.make_definition("f", e)->function_type, &interned);
}

TEST_F(DefinitionMakerTest, CallingTheDefinitionEvaluatesTheExpressionOnTheArguments) {
    const std::shared_ptr<const function_definition> made = sut.make_definition("f", e);
    size_t remaining_steps = 10;
    EXPECT_CALL(evaluate, evaluate(std::shared_ptr<const expression>(e), _, _))
        .WillOnce([](std::shared_ptr<const expression> evaluated, std::vector<std::any> values, size_t&) {
            EXPECT_EQ(values.size(), 2u);
            EXPECT_EQ(std::any_cast<int>(values[0]), 4);
            std::unique_ptr<evaluation> made_evaluation = std::make_unique<evaluation>(
                evaluation{.expression = evaluated, .arguments = std::move(values), .records = {}});
            made_evaluation->records.emplace(5, record{.output = std::any(false), .steps = 0, .evaluations = {}});
            return made_evaluation;
        });
    EXPECT_FALSE(std::any_cast<bool>(made->callable(owner, remaining_steps, arguments)));
    EXPECT_EQ(owner.evaluations.size(), 1u);
}

TEST_F(DefinitionMakerTest, CallingTheDefinitionChargesOneStepToTheRecordAndTheCounter) {
    const std::shared_ptr<const function_definition> made = sut.make_definition("f", e);
    size_t remaining_steps = 10;
    EXPECT_CALL(evaluate, evaluate(_, _, _))
        .WillOnce([](std::shared_ptr<const expression> evaluated, std::vector<std::any>, size_t& remaining) {
            EXPECT_EQ(remaining, 9u);
            std::unique_ptr<evaluation> made_evaluation =
                std::make_unique<evaluation>(evaluation{.expression = evaluated, .arguments = {}, .records = {}});
            made_evaluation->records.emplace(5, record{.output = std::any(true), .steps = 0, .evaluations = {}});
            return made_evaluation;
        });
    made->callable(owner, remaining_steps, arguments);
    EXPECT_EQ(owner.steps, 1u);
    EXPECT_EQ(remaining_steps, 9u);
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
    EXPECT_TRUE(std::any_cast<bool>(made->callable(owner, remaining_steps, arguments)));
}
