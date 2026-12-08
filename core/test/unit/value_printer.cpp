#include <any>
#include <string>
#include <typeindex>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/value_printer.hpp"
#include "value_objects/type_format.hpp"

namespace {

using ::testing::_;
using ::testing::ReturnRef;

struct MockGetFormat {
    MOCK_METHOD(const type_format&, get, (std::type_index), (const));
};

struct ValuePrinterTest : public ::testing::Test {
    MockGetFormat get_format;
    value_printer<MockGetFormat> sut{get_format};

    type int_type{.content = std::type_index(typeid(int))};
    type int_to_int{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    type_format int_format{.print = [](const std::any& value) { return "#" + std::to_string(std::any_cast<int>(value)); }};
};

}

TEST_F(ValuePrinterTest, AValueOfABaseTypePrintsByItsTypesFormat) {
    EXPECT_CALL(get_format, get(std::type_index(typeid(int)))).WillOnce(ReturnRef(int_format));
    EXPECT_EQ(sut.print_value(&int_type, std::any(5)), "#5");
}

TEST_F(ValuePrinterTest, AFunctionValuePrintsAsFunctionAndNoFormatIsLookedUp) {
    EXPECT_CALL(get_format, get(_)).Times(0);
    EXPECT_EQ(sut.print_value(&int_to_int, std::any(5)), "<function>");
}
