#include <any>
#include <string>
#include <gtest/gtest.h>
#include "infrastructure/text_printer.hpp"

namespace {

struct TextPrinterTest : public ::testing::Test {
    text_printer sut;
};

}

TEST_F(TextPrinterTest, PrintsATextInDoubleQuotes) {
    EXPECT_EQ(sut(std::any(std::string("hey"))), "\"hey\"");
}

TEST_F(TextPrinterTest, PrintsTheEmptyTextAsTwoQuotes) {
    EXPECT_EQ(sut(std::any(std::string(""))), "\"\"");
}
