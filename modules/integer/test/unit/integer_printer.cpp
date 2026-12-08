#include <any>
#include <gtest/gtest.h>
#include "infrastructure/integer_printer.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerPrinterTest : public ::testing::Test {
    integer_printer sut;
};

}

TEST_F(IntegerPrinterTest, PrintsAPositiveIntegerInDecimal) {
    EXPECT_EQ(sut(std::any(integer(42))), "42");
}

TEST_F(IntegerPrinterTest, PrintsANegativeIntegerWithAMinusSign) {
    EXPECT_EQ(sut(std::any(integer(-42))), "-42");
}

TEST_F(IntegerPrinterTest, PrintsZero) {
    EXPECT_EQ(sut(std::any(integer(0))), "0");
}

TEST_F(IntegerPrinterTest, PrintsAnIntegerPastAnyMachineWordInFull) {
    EXPECT_EQ(sut(std::any(integer(1) << 100)), "1267650600228229401496703205376");
}
