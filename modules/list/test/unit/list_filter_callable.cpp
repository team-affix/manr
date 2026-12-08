#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/list_filter_callable.hpp"
#include "value_objects/integer_list.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockApplyFunction {
    MOCK_METHOD(std::any, apply_function, (const function_value&, record&, size_t&, const std::vector<std::any>&),
                (const));
};

// The applier holds the predicate "is positive".
struct ListFilterCallableTest : public ::testing::Test {
    NiceMock<MockApplyFunction> apply_function;
    list_filter_callable<NiceMock<MockApplyFunction>> sut{apply_function};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::shared_ptr<const function_definition> definition = std::make_shared<const function_definition>(
        function_definition{.name = "p", .function_type = nullptr, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([](const function_value&, record&, size_t&, const std::vector<std::any>& arguments) {
                return std::any(std::any_cast<const integer&>(arguments[0]) > 0);
            });
    }
    integer_list call(integer_list list) {
        const std::any arguments[] = {std::any(function_value{.definition = definition, .captured = {}}),
                                      std::any(list)};
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListFilterCallableTest, KeepsTheIntegersThePredicateHoldsForInOrder) {
    EXPECT_EQ(call({integer(3), integer(-1), integer(2), integer(0)}), (integer_list{integer(3), integer(2)}));
}

TEST_F(ListFilterCallableTest, TheEmptyListStaysEmpty) {
    EXPECT_EQ(call({}), (integer_list{}));
}
