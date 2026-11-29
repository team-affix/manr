#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/abs_input_interner.hpp"

using ::testing::InSequence;
using ::testing::Return;
using ::testing::StrictMock;

namespace {

struct MockInternSymbol {
    MOCK_METHOD(uint32_t, intern_symbol, (const std::string&));
};

struct AbsInputInternerTest : ::testing::Test {
    StrictMock<MockInternSymbol> intern_symbol;
    abs_input_interner<MockInternSymbol> interner{intern_symbol};
};

}

TEST_F(AbsInputInternerTest, TheInputsAreInternedFirstToLastFromTheHighestIndexDown) {
    InSequence sequence;
    EXPECT_CALL(intern_symbol, intern_symbol("#2")).WillOnce(Return(7));
    EXPECT_CALL(intern_symbol, intern_symbol("#1")).WillOnce(Return(3));
    EXPECT_CALL(intern_symbol, intern_symbol("#0")).WillOnce(Return(9));
    EXPECT_EQ(interner.intern_inputs(3), (std::vector<uint32_t>{7, 3, 9}));
}

TEST_F(AbsInputInternerTest, OneInputIsIndexZero) {
    EXPECT_CALL(intern_symbol, intern_symbol("#0")).WillOnce(Return(4));
    EXPECT_EQ(interner.intern_inputs(1), (std::vector<uint32_t>{4}));
}

TEST_F(AbsInputInternerTest, AnArityOfZeroInternsNothing) {
    EXPECT_TRUE(interner.intern_inputs(0).empty());
}
