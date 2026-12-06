#include <any>
#include <memory>
#include <typeindex>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using ::testing::_;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockMakeInvocation {
    MOCK_METHOD(owned_t, make_invocation, (std::shared_ptr<const body>, std::vector<std::any>));
};

// The registry only builds the invocation the mock hands out.
struct TracingEvaluatorTest : public ::testing::Test {
    invocation_registry registry;
    ::testing::NiceMock<MockMakeInvocation> make_invocation;
    tracing_evaluator<::testing::NiceMock<MockMakeInvocation>> sut{make_invocation};

    type int_type{.content = std::type_index(typeid(int))};
    std::vector<record*> owners;
    std::shared_ptr<const function_definition> subtract =
        std::make_shared<const function_definition>(function_definition{
            .name = "subtract",
            .function_type = nullptr,
            .callable = [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
                owners.push_back(&owner);
                remaining_steps -= 3;
                return std::any(std::any_cast<int>(arguments[0]) - std::any_cast<int>(arguments[1]));
            }});
    std::shared_ptr<const function_definition> fail =
        std::make_shared<const function_definition>(function_definition{
            .name = "fail",
            .function_type = nullptr,
            .callable = [](record&, size_t&, const std::any*) -> std::any {
                throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
            }});
    std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{&int_type, &int_type});
    size_t remaining_steps = 100;

    void SetUp() override {
        ON_CALL(make_invocation, make_invocation(_, _))
            .WillByDefault([this](std::shared_ptr<const body> callee, std::vector<std::any> arguments) {
                return registry.make_invocation(std::move(callee), std::move(arguments));
            });
    }
};

}

TEST_F(TracingEvaluatorTest, TheInvocationIsMadeForTheBodyAndArguments) {
    syntax->insert_node(1, node{.content = node::param{.index = 0}});
    syntax->set_root(1);
    EXPECT_CALL(make_invocation, make_invocation(std::shared_ptr<const body>(syntax), _)).Times(1);
    const owned_t made = sut.evaluate(syntax, {std::any(5), std::any(7)}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->get_arguments().at(1)), 7);
}

TEST_F(TracingEvaluatorTest, AParamGivesItsArgumentAndChargesNothing) {
    syntax->insert_node(1, node{.content = node::param{.index = 1}});
    syntax->set_root(1);
    const owned_t made = sut.evaluate(syntax, {std::any(5), std::any(7)}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->get_record(1).output), 7);
    EXPECT_EQ(made->get_record(1).steps, 0u);
    EXPECT_EQ(remaining_steps, 100u);
}

TEST_F(TracingEvaluatorTest, AReferenceGivesAFunctionValueWithNothingCaptured) {
    syntax->insert_node(1, node{.content = node::reference{.definition = subtract}});
    syntax->set_root(1);
    const owned_t made = sut.evaluate(syntax, {std::any(5), std::any(7)}, remaining_steps);
    const function_value output = std::any_cast<function_value>(made->get_record(1).output);
    EXPECT_EQ(output.definition, subtract);
    EXPECT_TRUE(output.captured.empty());
    EXPECT_EQ(made->get_record(1).steps, 0u);
    EXPECT_TRUE(owners.empty());
}

TEST_F(TracingEvaluatorTest, ACallRunsItsDefinitionOnItsChildrenInOrder) {
    syntax->insert_node(1, node{.content = node::param{.index = 0}});
    syntax->insert_node(2, node{.content = node::param{.index = 1}});
    syntax->insert_node(3, node{.content = node::call{.definition = subtract, .children = {1, 2}}});
    syntax->set_root(3);
    const owned_t made = sut.evaluate(syntax, {std::any(5), std::any(7)}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->get_record(3).output), -2);
}

TEST_F(TracingEvaluatorTest, EveryNodeGetsOneRecord) {
    syntax->insert_node(1, node{.content = node::param{.index = 0}});
    syntax->insert_node(2, node{.content = node::param{.index = 1}});
    syntax->insert_node(3, node{.content = node::call{.definition = subtract, .children = {1, 2}}});
    syntax->insert_node(4, node{.content = node::param{.index = 0}});
    syntax->insert_node(5, node{.content = node::call{.definition = subtract, .children = {3, 4}}});
    syntax->set_root(5);
    const owned_t made = sut.evaluate(syntax, {std::any(5), std::any(7)}, remaining_steps);
    EXPECT_EQ(made->get_records().size(), 5u);
    EXPECT_EQ(std::any_cast<int>(made->get_record(5).output), -7);
}

TEST_F(TracingEvaluatorTest, ARecordsStepsAreWhatItsOwnCallableSpent) {
    syntax->insert_node(1, node{.content = node::param{.index = 0}});
    syntax->insert_node(2, node{.content = node::param{.index = 1}});
    syntax->insert_node(3, node{.content = node::call{.definition = subtract, .children = {1, 2}}});
    syntax->insert_node(4, node{.content = node::param{.index = 0}});
    syntax->insert_node(5, node{.content = node::call{.definition = subtract, .children = {3, 4}}});
    syntax->set_root(5);
    const owned_t made = sut.evaluate(syntax, {std::any(5), std::any(7)}, remaining_steps);
    EXPECT_EQ(made->get_record(3).steps, 3u);
    EXPECT_EQ(made->get_record(5).steps, 3u);
    EXPECT_EQ(remaining_steps, 94u);
}

TEST_F(TracingEvaluatorTest, TheCallableIsHandedTheRecordThatIsThenPlaced) {
    std::shared_ptr<const function_definition> spawn =
        std::make_shared<const function_definition>(function_definition{
            .name = "spawn",
            .function_type = nullptr,
            .callable = [this](record& owner, size_t&, const std::any*) {
                owner.subcalls.push_back(registry.make_invocation(syntax, {}));
                return std::any(1);
            }});
    syntax->insert_node(1, node{.content = node::call{.definition = spawn, .children = {}}});
    syntax->set_root(1);
    const owned_t made = sut.evaluate(syntax, {std::any(5), std::any(7)}, remaining_steps);
    ASSERT_EQ(made->get_record(1).subcalls.size(), 1u);
    EXPECT_EQ(made->get_record(1).subcalls.front()->get_site(), (call_site{.caller = made.get(), .node = 1}));
}

TEST_F(TracingEvaluatorTest, AFailureLeavesNoInvocationBehind) {
    syntax->insert_node(1, node{.content = node::param{.index = 0}});
    syntax->insert_node(2, node{.content = node::param{.index = 1}});
    syntax->insert_node(3, node{.content = node::call{.definition = subtract, .children = {1, 2}}});
    syntax->insert_node(4, node{.content = node::call{.definition = fail, .children = {3}}});
    syntax->set_root(4);
    EXPECT_THROW(sut.evaluate(syntax, {std::any(5), std::any(7)}, remaining_steps), evaluation_failure);
    EXPECT_TRUE(registry.get_scratch_invocations(syntax.get()).empty());
}
