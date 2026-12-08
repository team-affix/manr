#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/tree_fold_callable.hpp"
#include "value_objects/integer_tree.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockApplyFunction {
    MOCK_METHOD(std::any, apply_function, (const function_value&, record&, size_t&, const std::vector<std::any>&),
                (const));
};

// The applier answers each step with value + 10·left + 100·right, so the result shows where each subtree's fold went.
struct TreeFoldCallableTest : public ::testing::Test {
    NiceMock<MockApplyFunction> apply_function;
    tree_fold_callable<NiceMock<MockApplyFunction>> sut{apply_function};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::shared_ptr<const function_definition> definition = std::make_shared<const function_definition>(
        function_definition{.name = "step", .function_type = nullptr, .callable = {}, .expression = nullptr});
    function_value step{.definition = definition, .captured = {}};
    integer_tree empty{.node = nullptr};

    void SetUp() override {
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([](const function_value&, record&, size_t&, const std::vector<std::any>& stepped) {
                return std::any(integer(std::any_cast<const integer&>(stepped[0]) +
                                        10 * std::any_cast<const integer&>(stepped[1]) +
                                        100 * std::any_cast<const integer&>(stepped[2])));
            });
    }
    integer_tree make_node(integer_tree left, int value, integer_tree right) {
        return integer_tree{.node = std::make_shared<const integer_tree_node>(
                                integer_tree_node{.value = integer(value), .left = left, .right = right})};
    }
    std::any call(integer base, integer_tree tree) {
        const std::any arguments[] = {std::any(step), std::any(base), std::any(tree)};
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(TreeFoldCallableTest, TheEmptyTreeGivesTheBase) {
    EXPECT_CALL(apply_function, apply_function(_, _, _, _)).Times(0);
    EXPECT_EQ(std::any_cast<integer>(call(integer(5), empty)), integer(5));
}

TEST_F(TreeFoldCallableTest, ANodeGivesTheStepOfItsValueAndItsSubtreesFolds) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(0), make_node(empty, 3, empty))), integer(3));
}

TEST_F(TreeFoldCallableTest, TheLeftFoldIsTheStepsSecondArgumentAndTheRightItsThird) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(0), make_node(make_node(empty, 1, empty), 2,
                                                                make_node(empty, 3, empty)))),
              integer(2 + 10 * 1 + 100 * 3));
}

TEST_F(TreeFoldCallableTest, AppliesTheStepOncePerNodeThroughTheOwner) {
    EXPECT_CALL(apply_function, apply_function(_, ::testing::Ref(owner), _, _)).Times(2);
    call(integer(0), make_node(make_node(empty, 1, empty), 2, empty));
}
