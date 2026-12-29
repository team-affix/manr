#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/column_joiner.hpp"

namespace {

struct ColumnJoinerTest : public ::testing::Test {
    column_joiner sut;
};

}

TEST_F(ColumnJoinerTest, OneColumnIsJoinedAsItIs) {
    const bit_column column = bit_column::pack({true, false, true});
    EXPECT_EQ(sut.join_columns({&column}), column);
}

TEST_F(ColumnJoinerTest, SeveralColumnsAreLaidEndToEndInTheirOrder) {
    const bit_column first = bit_column::pack({true, false});
    const bit_column second = bit_column::pack({false, false, true});
    EXPECT_EQ(sut.join_columns({&first, &second}), bit_column::pack({true, false, false, false, true}));
}
