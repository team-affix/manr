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
    function_definition sub{
        .name = "sub",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) - std::any_cast<int>(args[1]));
        }),
    };
    function_definition fail{
        .name = "fail",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any*) -> std::any {
            throw std::runtime_error("primitive failed");
        }),
    };
    function_definition seven_body{
        .name = "seven_body",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = context_id{2},
    };
    function_definition twice_square_body{
        .name = "twice_square_body",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = context_id{3},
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
        for (size_t first = 0; first < 3; ++first) {
            ON_CALL(make_node_position, make_node_position(nullptr, first)).WillByDefault(Return(at({first})));
            for (size_t second = 0; second < 3; ++second) {
                ON_CALL(make_node_position, make_node_position(at({first}), second))
                    .WillByDefault(Return(at({first, second})));
                for (size_t third = 0; third < 3; ++third)
                    ON_CALL(make_node_position, make_node_position(at({first, second}), third))
                        .WillByDefault(Return(at({first, second, third})));
            }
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

TEST_F(TracingEvaluatorTest, ChildrenArePassedToAPrimitiveInOrder) {
    const node difference{.content = node::call{.definition = &sub, .children = {&x, &y}}};
    const node reversed{.content = node::call{.definition = &sub, .children = {&y, &x}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    expect_invocation(0, {std::any(2), std::any(3)});
    EXPECT_EQ(output(*sut.evaluate(0, &difference, {std::any(2), std::any(3)}), nullptr), -1);
    EXPECT_EQ(output(*sut.evaluate(0, &reversed, {std::any(2), std::any(3)}), nullptr), 1);
}

TEST_F(TracingEvaluatorTest, ThereIsOneOutputPerPositionDownToTheLeaves) {
    const node inner{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node literal{.content = node::call{.definition = &four, .children = {}}};
    const node middle{.content = node::call{.definition = &sub, .children = {&inner, &literal}}};
    const node top{.content = node::call{.definition = &add, .children = {&middle, &y}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &top, {std::any(2), std::any(3)});
    EXPECT_EQ(made->outputs.size(), 7u);
    EXPECT_EQ(output(*made, at({0, 0, 0})), 2);
    EXPECT_EQ(output(*made, at({0, 0, 1})), 3);
    EXPECT_EQ(output(*made, at({0, 0})), 5);
    EXPECT_EQ(output(*made, at({0, 1})), 4);
    EXPECT_EQ(output(*made, at({0})), 1);
    EXPECT_EQ(output(*made, at({1})), 3);
    EXPECT_EQ(output(*made, nullptr), 4);
}

TEST_F(TracingEvaluatorTest, EachChildIsNamedUnderItsOwnParentsPosition) {
    const node inner{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node top{.content = node::call{.definition = &add, .children = {&x, &inner}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    EXPECT_CALL(make_node_position, make_node_position(_, _)).Times(AnyNumber());
    EXPECT_CALL(make_node_position, make_node_position(at({1}), 0)).Times(1);
    EXPECT_CALL(make_node_position, make_node_position(at({1}), 1)).Times(1);
    EXPECT_CALL(make_node_position, make_node_position(at({0}), _)).Times(0);
    sut.evaluate(0, &top, {std::any(2), std::any(3)});
}

TEST_F(TracingEvaluatorTest, APrimitiveCallNeverAsksThePoolForARoot) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    expect_invocation(0, {std::any(2), std::any(3)});
    EXPECT_CALL(get_body_root, get(_)).Times(0);
    sut.evaluate(0, &sum, {std::any(2), std::any(3)});
}

TEST_F(TracingEvaluatorTest, EveryCallToABodyAsksThePoolForItsRootAgain) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node square_x{.content = node::call{.definition = &square_body, .children = {&x}}};
    const node square_y{.content = node::call{.definition = &square_body, .children = {&y}}};
    const node sum{.content = node::call{.definition = &add, .children = {&square_x, &square_y}}};
    EXPECT_CALL(get_body_root, get(1)).Times(2).WillRepeatedly(Return(&squared));
    expect_invocation(1, {std::any(3)});
    expect_invocation(1, {std::any(2)});
    expect_invocation(0, {std::any(2), std::any(3)});
    sut.evaluate(0, &sum, {std::any(2), std::any(3)});
}

TEST_F(TracingEvaluatorTest, ABodysArgumentsAreItsCallsChildrensOutputs) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node call{.content = node::call{.definition = &square_body, .children = {&sum}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&squared));
    expect_invocation(0, {std::any(2), std::any(3)});
    EXPECT_CALL(make_invocation, make_invocation(1, HoldsOneInt(5)))
        .WillOnce(Return(ByMove(invocations.make_invocation(1, {std::any(5)}))));
    const owned_t made = sut.evaluate(0, &call, {std::any(2), std::any(3)});
    EXPECT_EQ(output(*made, nullptr), 25);
    EXPECT_EQ(output(*made, at({0})), 5);
}

TEST_F(TracingEvaluatorTest, ANullaryBodyIsInvokedWithNoArguments) {
    const node literal{.content = node::call{.definition = &four, .children = {}}};
    const node seven{.content = node::call{.definition = &add, .children = {&literal, &literal}}};
    const node call{.content = node::call{.definition = &seven_body, .children = {}}};
    ON_CALL(get_body_root, get(2)).WillByDefault(Return(&seven));
    expect_invocation(0, {});
    EXPECT_CALL(make_invocation, make_invocation(2, ::testing::IsEmpty()))
        .WillOnce(Return(ByMove(invocations.make_invocation(2, {}))));
    const owned_t made = sut.evaluate(0, &call, {});
    EXPECT_EQ(output(*made, nullptr), 8);
    EXPECT_EQ(output(*made->subcalls.at(nullptr), nullptr), 8);
}

TEST_F(TracingEvaluatorTest, ABodyCallingABodyNestsSubcalls) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node inner_call{.content = node::call{.definition = &square_body, .children = {&x}}};
    const node doubled{.content = node::call{.definition = &add, .children = {&inner_call, &inner_call}}};
    const node outer_call{.content = node::call{.definition = &twice_square_body, .children = {&y}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&squared));
    ON_CALL(get_body_root, get(3)).WillByDefault(Return(&doubled));
    expect_invocation(0, {std::any(2), std::any(3)});
    expect_invocation(3, {std::any(3)});
    expect_invocation(1, {std::any(3)});
    expect_invocation(1, {std::any(3)});
    const owned_t made = sut.evaluate(0, &outer_call, {std::any(2), std::any(3)});
    EXPECT_EQ(output(*made, nullptr), 18);
    const invocation& outer = *made->subcalls.at(nullptr);
    EXPECT_EQ(outer.context, 3u);
    ASSERT_EQ(outer.subcalls.size(), 2u);
    EXPECT_EQ(output(*outer.subcalls.at(at({0})), nullptr), 9);
    EXPECT_EQ(output(*outer.subcalls.at(at({1})), nullptr), 9);
    EXPECT_EQ(output(outer, nullptr), 18);
}

TEST_F(TracingEvaluatorTest, ASubcallsOutputsAreKeyedByTheCalleesPositionsNotTheCallers) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node call{.content = node::call{.definition = &square_body, .children = {&y}}};
    const node deep{.content = node::call{.definition = &add, .children = {&x, &call}}};
    const node top{.content = node::call{.definition = &add, .children = {&x, &deep}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&squared));
    expect_invocation(1, {std::any(3)});
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &top, {std::any(2), std::any(3)});
    const invocation& subcall = *made->subcalls.at(at({1, 1}));
    EXPECT_EQ(subcall.outputs.size(), 2u);
    EXPECT_EQ(output(subcall, nullptr), 9);
    EXPECT_EQ(output(subcall, at({0})), 3);
}

TEST_F(TracingEvaluatorTest, ABodyAndAPrimitiveMixAsChildren) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node call{.content = node::call{.definition = &square_body, .children = {&y}}};
    const node literal{.content = node::call{.definition = &four, .children = {}}};
    const node top{.content = node::call{.definition = &sub, .children = {&call, &literal}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&squared));
    expect_invocation(1, {std::any(3)});
    expect_invocation(0, {std::any(2), std::any(3)});
    const owned_t made = sut.evaluate(0, &top, {std::any(2), std::any(3)});
    EXPECT_EQ(output(*made, nullptr), 5);
    EXPECT_EQ(made->subcalls.size(), 1u);
    EXPECT_EQ(output(*made, at({1})), 4);
}

TEST_F(TracingEvaluatorTest, AFailingPrimitivePropagatesItsError) {
    const node failing{.content = node::call{.definition = &fail, .children = {&x}}};
    expect_invocation(0, {std::any(2)});
    EXPECT_THROW(sut.evaluate(0, &failing, {std::any(2)}), std::runtime_error);
}

TEST_F(TracingEvaluatorTest, AFailingPrimitiveInsideABodyLeavesNoInvocationBehind) {
    const node failing{.content = node::call{.definition = &fail, .children = {&x}}};
    const node call{.content = node::call{.definition = &square_body, .children = {&y}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&failing));
    expect_invocation(1, {std::any(3)});
    expect_invocation(0, {std::any(2), std::any(3)});
    EXPECT_THROW(sut.evaluate(0, &call, {std::any(2), std::any(3)}), std::runtime_error);
    EXPECT_TRUE(invocations.get_context_invocations(0).empty());
    EXPECT_TRUE(invocations.get_context_invocations(1).empty());
}

TEST_F(TracingEvaluatorTest, EvaluatingTwiceMakesTwoInvocations) {
    expect_invocation(0, {std::any(2)});
    expect_invocation(0, {std::any(2)});
    const owned_t first = sut.evaluate(0, &x, {std::any(2)});
    const owned_t second = sut.evaluate(0, &x, {std::any(2)});
    EXPECT_NE(first.get(), second.get());
}
