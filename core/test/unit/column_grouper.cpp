#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/column_grouper.hpp"

namespace {

struct ColumnGrouperTest : public ::testing::Test {
    column_grouper sut;
};

}

TEST_F(ColumnGrouperTest, NoColumnsMakeNoGroups) {
    EXPECT_EQ(sut.group_columns({}), (std::vector<size_t>{}));
}

TEST_F(ColumnGrouperTest, ColumnsThatDifferAreEachTheirOwnGroup) {
    EXPECT_EQ(sut.group_columns({bit_column::pack({false, true, true}), bit_column::pack({false, false, true}),
                                 bit_column::pack({false, true, false})}),
              (std::vector<size_t>{0, 1, 2}));
}

TEST_F(ColumnGrouperTest, AnEqualColumnJoinsTheGroupOfTheFirst) {
    EXPECT_EQ(sut.group_columns({bit_column::pack({false, true, true}), bit_column::pack({true, true, true}),
                                 bit_column::pack({false, true, true})}),
              (std::vector<size_t>{0, 1, 0}));
}

TEST_F(ColumnGrouperTest, ANegatedColumnJoinsTheGroupOfTheColumnItNegates) {
    EXPECT_EQ(sut.group_columns({bit_column::pack({true, false, false}), bit_column::pack({false, true, true})}),
              (std::vector<size_t>{0, 0}));
}

TEST_F(ColumnGrouperTest, TheColumnsOfAllZerosAndAllOnesAreOneGroup) {
    EXPECT_EQ(sut.group_columns({bit_column::fill(70, true), bit_column::fill(70, false)}),
              (std::vector<size_t>{0, 0}));
}

TEST_F(ColumnGrouperTest, ANegationIsFoundAcrossWordsWhateverTheUnusedBitsOfTheLast) {
    std::vector<bool> bits(70, false);
    bits[0] = true;
    bits[69] = true;
    std::vector<bool> negated(70, true);
    negated[0] = false;
    negated[69] = false;
    EXPECT_EQ(sut.group_columns({bit_column::pack(bits), bit_column::pack(negated)}), (std::vector<size_t>{0, 0}));
}

TEST_F(ColumnGrouperTest, ColumnsThatDifferOnlyInALaterWordAreApart) {
    std::vector<bool> bits(70, false);
    std::vector<bool> other(70, false);
    other[69] = true;
    EXPECT_EQ(sut.group_columns({bit_column::pack(bits), bit_column::pack(other)}), (std::vector<size_t>{0, 1}));
}
