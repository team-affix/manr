#include <any>
#include <typeindex>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/value_comparer.hpp"
#include "value_objects/type_equality.hpp"

namespace {

using ::testing::_;
using ::testing::ReturnRef;

struct MockGetEquality {
    MOCK_METHOD(const type_equality&, get, (std::type_index), (const));
};

struct ValueComparerTest : public ::testing::Test {
    MockGetEquality get_equality;
    value_comparer<MockGetEquality> sut{get_equality};

    type int_type{.content = std::type_index(typeid(int))};
    type int_to_int{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    type_equality int_equality{.equals = [](const std::any& left, const std::any& right) {
        return std::any_cast<int>(left) == std::any_cast<int>(right);
    }};
};

}

TEST_F(ValueComparerTest, EqualValuesOfABaseTypeAreEqual) {
    EXPECT_CALL(get_equality, get(std::type_index(typeid(int)))).WillOnce(ReturnRef(int_equality));
    EXPECT_TRUE(sut.compare_values(&int_type, std::any(5), std::any(5)));
}

TEST_F(ValueComparerTest, DifferentValuesOfABaseTypeAreNotEqual) {
    EXPECT_CALL(get_equality, get(std::type_index(typeid(int)))).WillOnce(ReturnRef(int_equality));
    EXPECT_FALSE(sut.compare_values(&int_type, std::any(5), std::any(6)));
}

TEST_F(ValueComparerTest, TheValuesAreHandedToTheTypesEqualityInOrder) {
    const type_equality ordered{.equals = [](const std::any& left, const std::any& right) {
        return std::any_cast<int>(left) == 1 && std::any_cast<int>(right) == 2;
    }};
    EXPECT_CALL(get_equality, get(std::type_index(typeid(int)))).WillOnce(ReturnRef(ordered));
    EXPECT_TRUE(sut.compare_values(&int_type, std::any(1), std::any(2)));
}

TEST_F(ValueComparerTest, FunctionValuesAreNeverEqualAndNoEqualityIsLookedUp) {
    EXPECT_CALL(get_equality, get(_)).Times(0);
    EXPECT_FALSE(sut.compare_values(&int_to_int, std::any(5), std::any(5)));
}
