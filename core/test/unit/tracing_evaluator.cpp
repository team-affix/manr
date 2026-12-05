#include <any>
#include <memory>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/node_position_pool.hpp"

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::ByMove;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockGetBodyRoot {
    MOCK_METHOD(const node*, get, (context_id), (const));
};

struct MockMakeInvocation {
    MOCK_METHOD(owned_t, make_invocation, (context_id, std::vector<std::any>));
};

struct MockMakeNodePosition {
    MOCK_METHOD(std::shared_ptr<const node_position>, make_node_position,
                (const std::shared_ptr<const node_position>&, size_t));
};

MATCHER_P(HoldsOneInt, expected, "") {
    return arg.size() == 1 && std::any_cast<int>(arg[0]) == expected;
}

MATCHER_P2(HoldsInts, first, second, "") {
    return arg.size() == 2 && std::any_cast<int>(arg[0]) == first && std::any_cast<int>(arg[1]) == second;
}

struct TracingEvaluatorTest : public ::testing::Test {
    // Real stores build the inputs the mocks hand back; the evaluator only ever sees the mocks.
    node_position_pool positions;
    invocation_registry invocations;
    NiceMock<MockGetBodyRoot> get_body_root;
    NiceMock<MockMakeInvocation> make_invocation;
    NiceMock<MockMakeNodePosition> make_node_position;
    tracing_evaluator<MockGetBodyRoot, MockMakeInvocation, MockMakeNodePosition> sut{get_body_root, make_invocation,
                                                                             make_node_position};

    int square_calls = 0;
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) + std::any_cast<int>(args[1]));
        }),
    };
    function_definition square{
        .name = "square",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([this](const std::any* args) {
            ++square_calls;
            const int value = std::any_cast<int>(args[0]);
            return std::any(value * value);
        }),
    };
    function_definition four{
        .name = "4",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any*) { return std::any(4); }),
    };
    function_definition square_body{
        .name = "square_body",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = context_id{1},
    };

    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};

    std::shared_ptr<const node_position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const node_position> built = nullptr;
        for (const size_t index : steps)
            built = positions.make_node_position(built, index);
        return built;
    }

    void SetUp() override {
        for (size_t first = 0; first < 2; ++first) {
            ON_CALL(make_node_position, make_node_position(nullptr, first)).WillByDefault(Return(at({first})));
            for (size_t second = 0; second < 2; ++second)
                ON_CALL(make_node_position, make_node_position(at({first}), second))
                    .WillByDefault(Return(at({first, second})));
        }
    }

    void expect_invocation(context_id context, std::vector<std::any> arguments) {
        EXPECT_CALL(make_invocation, make_invocation(context, _))
            .WillOnce(Return(ByMove(invocations.make_invocation(context, arguments))))
            .RetiresOnSaturation();
    }

    static int output(const invocation& made, const std::shared_ptr<const node_position>& where) {
        return std::any_cast<int>(made.outputs.at(where));
    }
};

}

TEST_F(TracingEvaluatorTest, TheInvocationIsMadeWithTheContextAndArgumentsAndReturned) {
    owned_t prepared = invocations.make_invocation(5, {std::any(2), std::any(3)});
    const invocation* address = prepared.get();
    EXPECT_CALL(make_invocation, make_invocation(5, HoldsInts(2, 3))).WillOnce(Return(ByMove(std::move(prepared))));
    const owned_t made = sut.evaluate(5, &x, {std::any(2), std::any(3)});
    EXPECT_EQ(made.get(), address);
}

TEST_F(TracingEvaluatorTest, AParamReadsItsArgumentAndIsStoredAtTheRoot) {
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &y, {std::any(2), std::any(3)});
    EXPECT_EQ(output(*made, nullptr), 3);
    EXPECT_EQ(made->outputs.size(), 1u);
}

TEST_F(TracingEvaluatorTest, APrimitiveRunsOnItsChildrensOutputs) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &sum, {std::any(2), std::any(3)});
    EXPECT_EQ(output(*made, nullptr), 5);
}

TEST_F(TracingEvaluatorTest, EveryPositionsOutputIsStoredUnderItsPosition) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &sum, {std::any(2), std::any(3)});
    EXPECT_EQ(made->outputs.size(), 3u);
    EXPECT_EQ(output(*made, at({0})), 2);
    EXPECT_EQ(output(*made, at({1})), 3);
}

TEST_F(TracingEvaluatorTest, ANullaryPrimitiveRunsWithNoArguments) {
    const node literal{.content = node::call{.definition = &four, .children = {}}};
    expect_invocation(0, {});
    const owned_t made = sut.evaluate(0, &literal, {});
    EXPECT_EQ(output(*made, nullptr), 4);
}

TEST_F(TracingEvaluatorTest, EachChildPositionIsNamedByTheInjectedMaker) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    EXPECT_CALL(make_node_position, make_node_position(_, _)).Times(AnyNumber());
    EXPECT_CALL(make_node_position, make_node_position(nullptr, 0)).Times(1);
    EXPECT_CALL(make_node_position, make_node_position(nullptr, 1)).Times(1);
    sut.evaluate(0, &sum, {std::any(2), std::any(3)});
}

TEST_F(TracingEvaluatorTest, ANodeAtTwoPositionsIsEvaluatedAtEachAndStoredAtEach) {
    const node squared{.content = node::call{.definition = &square, .children = {&y}}};
    const node doubled{.content = node::call{.definition = &add, .children = {&squared, &squared}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &doubled, {std::any(2), std::any(3)});
    EXPECT_EQ(square_calls, 2);
    EXPECT_EQ(output(*made, at({0})), 9);
    EXPECT_EQ(output(*made, at({1})), 9);
    EXPECT_EQ(output(*made, at({0, 0})), 3);
    EXPECT_EQ(output(*made, at({1, 0})), 3);
    EXPECT_EQ(output(*made, nullptr), 18);
}

TEST_F(TracingEvaluatorTest, ACallToABodyEvaluatesTheCalleesRootOnTheChildrensOutputs) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node call{.content = node::call{.definition = &square_body, .children = {&y}}};
    EXPECT_CALL(get_body_root, get(1)).WillOnce(Return(&squared));
    expect_invocation(0, {std::any(2), std::any(3)});
    EXPECT_CALL(make_invocation, make_invocation(1, HoldsOneInt(3)))
        .WillOnce(Return(ByMove(invocations.make_invocation(1, {std::any(3)}))));
    const owned_t made = sut.evaluate(0, &call, {std::any(2), std::any(3)});
    EXPECT_EQ(output(*made, nullptr), 9);
}

TEST_F(TracingEvaluatorTest, TheCalleesInvocationIsKeptAsASubcallAtTheCallsPosition) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node call{.content = node::call{.definition = &square_body, .children = {&y}}};
    const node sum{.content = node::call{.definition = &add, .children = {&call, &x}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&squared));
    expect_invocation(1, {std::any(3)});
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &sum, {std::any(2), std::any(3)});
    ASSERT_EQ(made->subcalls.size(), 1u);
    const invocation& subcall = *made->subcalls.at(at({0}));
    EXPECT_EQ(subcall.context, 1u);
    EXPECT_EQ(std::any_cast<int>(subcall.arguments.at(0)), 3);
    EXPECT_EQ(output(subcall, nullptr), 9);
    EXPECT_EQ(output(subcall, at({0})), 3);
    EXPECT_EQ(output(*made, at({0})), 9);
    EXPECT_EQ(output(*made, nullptr), 11);
}

TEST_F(TracingEvaluatorTest, TwoCallsToOneBodyAreTwoSubcalls) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node square_x{.content = node::call{.definition = &square_body, .children = {&x}}};
    const node square_y{.content = node::call{.definition = &square_body, .children = {&y}}};
    const node sum{.content = node::call{.definition = &add, .children = {&square_x, &square_y}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&squared));
    expect_invocation(1, {std::any(3)});
    expect_invocation(1, {std::any(2)});
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &sum, {std::any(2), std::any(3)});
    ASSERT_EQ(made->subcalls.size(), 2u);
    EXPECT_EQ(output(*made->subcalls.at(at({0})), nullptr), 4);
    EXPECT_EQ(output(*made->subcalls.at(at({1})), nullptr), 9);
    EXPECT_EQ(output(*made, nullptr), 13);
}

TEST_F(TracingEvaluatorTest, APrimitiveCallIsNoSubcall) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &sum, {std::any(2), std::any(3)});
    EXPECT_TRUE(made->subcalls.empty());
}

TEST_F(TracingEvaluatorTest, AParamPastTheArgumentsThrows) {
    expect_invocation(0, {std::any(2)});
    EXPECT_THROW(sut.evaluate(0, &y, {std::any(2)}), std::out_of_range);
}
