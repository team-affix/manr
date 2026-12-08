#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/list_zip_with_callable.hpp"
#include "value_objects/integer_list.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockApplyFunction {
    MOCK_METHOD(std::any, apply_function, (const function_value&, record&, size_t&, const std::vector<std::any>&),
                (const));
};

// The applier answers each pair with ten times the first plus the second.
struct ListZipWithCallableTest : public ::testing::Test {
    NiceMock<MockApplyFunction> apply_function;
    list_zip_with_callable<NiceMock<MockApplyFunction>> sut{apply_function};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::shared_ptr<const function_definition> definition = std::make_shared<const function_definition>(
        function_definition{.name = "f", .function_type = nullptr, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([](const function_value&, record&, size_t&, const std::vector<std::any>& arguments) {
                return std::any(integer(std::any_cast<const integer&>(arguments[0]) * 10 +
                                        std::any_cast<const integer&>(arguments[1])));
            });
    }
    integer_list call(integer_list left, integer_list right) {
        const std::any arguments[] = {std::any(function_value{.definition = definition, .captured = {}}),
                                      std::any(left), std::any(right)};
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListZipWithCallableTest, AppliesTheFunctionToTheIntegersInTheSamePlace) {
    EXPECT_EQ(call({integer(1), integer(2)}, {integer(3), integer(4)}), (integer_list{integer(13), integer(24)}));
}

TEST_F(ListZipWithCallableTest, StopsAtTheShorterList) {
    EXPECT_EQ(call({integer(1), integer(2), integer(5)}, {integer(3)}), (integer_list{integer(13)}));
}

TEST_F(ListZipWithCallableTest, AppliesOncePerPairUnderTheOwner) {
    EXPECT_CALL(apply_function, apply_function(_, ::testing::Ref(owner), ::testing::Ref(remaining_steps), _)).Times(2);
    call({integer(1), integer(2)}, {integer(3), integer(4)});
}
