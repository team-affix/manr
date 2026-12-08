#include <any>
#include <gtest/gtest.h>
#include "infrastructure/integer_pair_printer.hpp"
#include "value_objects/integer_pair.hpp"

namespace {

struct IntegerPairPrinterTest : public ::testing::Test {
    integer_pair_printer sut;
};

}

TEST_F(IntegerPairPrinterTest, PrintsBothIntegersInParentheses) {
    EXPECT_EQ(sut(std::any(integer_pair{.first = integer(-3), .second = integer(12)})), "(-3, 12)");
}
