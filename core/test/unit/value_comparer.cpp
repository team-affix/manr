#include <any>
#include <typeindex>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/value_comparer.hpp"
#include "value_objects/type_descriptor.hpp"

namespace {

using ::testing::_;
using ::testing::ReturnRef;

struct MockGetTypeDescriptor {
    MOCK_METHOD(const type_descriptor&, get, (std::type_index), (const));
};

struct ValueComparerTest : public ::testing::Test {
    MockGetTypeDescriptor get_type_descriptor;
    value_comparer<MockGetTypeDescriptor> sut{get_type_descriptor};
    type int_type{.content = std::type_index(typeid(int))};
    type function_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    type_descriptor int_descriptor{
        .equals = [](const std::any& left, const std::any& right) {
            return std::any_cast<int>(left) == std::any_cast<int>(right);
        },
        .hash = {}};
};

}

TEST_F(ValueComparerTest, ValuesOfABaseTypeAreComparedByItsDescriptor) {
    EXPECT_CALL(get_type_descriptor, get(std::type_index(typeid(int)))).WillRepeatedly(ReturnRef(int_descriptor));
    EXPECT_TRUE(sut.compare_values(&int_type, std::any(4), std::any(4)));
    EXPECT_FALSE(sut.compare_values(&int_type, std::any(4), std::any(5)));
}

TEST_F(ValueComparerTest, FunctionValuesAreNeverEqualAndNoDescriptorIsSought) {
    EXPECT_CALL(get_type_descriptor, get(_)).Times(0);
    const std::any value = 4;
    EXPECT_FALSE(sut.compare_values(&function_type, value, value));
}
