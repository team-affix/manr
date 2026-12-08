#include <any>
#include <gtest/gtest.h>
#include "infrastructure/list_printer.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListPrinterTest : public ::testing::Test {
    list_printer sut;
};

}

TEST_F(ListPrinterTest, PrintsTheEmptyListAsEmptyBrackets) {
    EXPECT_EQ(sut(std::any(integer_list{})), "[]");
}

TEST_F(ListPrinterTest, PrintsASingletonWithNoSeparator) {
    EXPECT_EQ(sut(std::any(integer_list{integer(5)})), "[5]");
}

TEST_F(ListPrinterTest, SeparatesIntegersByACommaAndASpace) {
    EXPECT_EQ(sut(std::any(integer_list{integer(1), integer(-2), integer(3)})), "[1, -2, 3]");
}

TEST_F(ListPrinterTest, PrintsALeadingMultiDigitIntegerAndStillSeparatesTheRest) {
    EXPECT_EQ(sut(std::any(integer_list{integer(-10), integer(20)})), "[-10, 20]");
}
