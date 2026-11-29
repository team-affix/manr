#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/numbered_symbol_interner.hpp"

using ::testing::InSequence;
using ::testing::Return;
using ::testing::StrictMock;

namespace {

struct MockInternSymbol {
    MOCK_METHOD(uint32_t, intern_symbol, (const std::string&));
};

struct NumberedSymbolInternerTest : ::testing::Test {
    StrictMock<MockInternSymbol> intern_symbol;
    numbered_symbol_interner<MockInternSymbol> interner{intern_symbol};
};

}

TEST_F(NumberedSymbolInternerTest, TheNumberedSymbolsAreInternedInOrder) {
    InSequence sequence;
    EXPECT_CALL(intern_symbol, intern_symbol("hole_0")).WillOnce(Return(7));
    EXPECT_CALL(intern_symbol, intern_symbol("hole_1")).WillOnce(Return(3));
    EXPECT_CALL(intern_symbol, intern_symbol("hole_2")).WillOnce(Return(9));
    EXPECT_EQ(interner.intern_numbered("hole_", 3), (std::vector<uint32_t>{7, 3, 9}));
}

TEST_F(NumberedSymbolInternerTest, ACountOfZeroInternsNothing) {
    EXPECT_TRUE(interner.intern_numbered("hole_", 0).empty());
}
