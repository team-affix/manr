#include <any>
#include <gtest/gtest.h>
#include "infrastructure/boolean_printer.hpp"

namespace {

struct BooleanPrinterTest : public ::testing::Test {
    boolean_printer sut;
};

}

TEST_F(BooleanPrinterTest, PrintsTrueAsTrue) {
    EXPECT_EQ(sut(std::any(true)), "true");
}

TEST_F(BooleanPrinterTest, PrintsFalseAsFalse) {
    EXPECT_EQ(sut(std::any(false)), "false");
}
