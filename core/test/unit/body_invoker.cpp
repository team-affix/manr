#include <any>
#include <memory>
#include <typeindex>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/body_invoker.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using ::testing::_;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockEvaluate {
    MOCK_METHOD(owned_t, evaluate, (const std::shared_ptr<const body>&, std::vector<std::any>, size_t&));
};

// The registry only builds the invocation the mock hands out.
struct BodyInvokerTest : public ::testing::Test {
    invocation_registry registry;
    ::testing::NiceMock<MockEvaluate> evaluate;
    type int_type{.content = std::type_index(typeid(int))};
    std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{&int_type, &int_type});
    body_invoker<::testing::NiceMock<MockEvaluate>> sut{evaluate, syntax};

    record owner{.output = {}, .steps = 0, .subcalls = {}};
    std::vector<std::any> arguments{std::any(5), std::any(7)};
    size_t remaining_steps = 10;

    void SetUp() override {
        syntax->insert_node(4, node{.content = node::param{.index = 0}});
        syntax->set_root(4);
        ON_CALL(evaluate, evaluate(_, _, _))
            .WillByDefault([this](const std::shared_ptr<const body>& callee, std::vector<std::any> values,
                                  size_t& steps) {
                steps -= 2;
                owned_t made = registry.make_invocation(callee, std::move(values));
                made->place_record(4, record{.output = 42, .steps = 0, .subcalls = {}});
                return made;
            });
    }
};

}

TEST_F(BodyInvokerTest, ItEvaluatesItsBodyOnOneArgumentPerParameter) {
    EXPECT_CALL(evaluate, evaluate(std::shared_ptr<const body>(syntax), ::testing::SizeIs(2), _)).Times(1);
    sut(owner, remaining_steps, arguments.data());
    EXPECT_EQ(std::any_cast<int>(owner.subcalls.front()->get_arguments().at(1)), 7);
}

TEST_F(BodyInvokerTest, ItReturnsTheValueOfTheBodysRoot) {
    EXPECT_EQ(std::any_cast<int>(sut(owner, remaining_steps, arguments.data())), 42);
}

TEST_F(BodyInvokerTest, TheRecordBeingComputedOwnsTheInvocation) {
    sut(owner, remaining_steps, arguments.data());
    ASSERT_EQ(owner.subcalls.size(), 1u);
    EXPECT_EQ(owner.subcalls.front()->get_callee(), syntax);
}

TEST_F(BodyInvokerTest, TheEvaluationSpendsTheCallersSteps) {
    sut(owner, remaining_steps, arguments.data());
    EXPECT_EQ(remaining_steps, 8u);
}
