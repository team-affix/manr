#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>
#include <gtest/gtest.h>
#include "value_objects/bit_column.hpp"

namespace {

// Row counts on both sides of every word boundary the tests cross, and none.
struct BitColumnTest : public ::testing::Test {
    std::vector<size_t> row_counts{0, 1, 2, 63, 64, 65, 127, 128, 129, 200};

    static bool read(const bit_column& column, size_t row) {
        return ((column.words[row / 64] >> (row % 64)) & 1) == 1;
    }

    static std::vector<bool> draw_bits(size_t row_count, std::mt19937_64& random) {
        std::vector<bool> bits(row_count);
        for (size_t row = 0; row < row_count; ++row) bits[row] = (random() & 1) == 1;
        return bits;
    }

    static bool clear_past_the_last_row(const bit_column& column) {
        for (size_t place = column.row_count; place < 64 * column.words.size(); ++place)
            if (read(column, place)) return false;
        return true;
    }
};

TEST_F(BitColumnTest, PackingPutsRowRAtBitRModSixtyFourOfWordRDividedBySixtyFour) {
    const bit_column packed = bit_column::pack({true, false, false, true});
    EXPECT_EQ(packed.row_count, 4u);
    ASSERT_EQ(packed.words.size(), 1u);
    EXPECT_EQ(packed.words[0], uint64_t{0b1001});
}

TEST_F(BitColumnTest, PackingRowSixtyFourStartsASecondWord) {
    std::vector<bool> bits(65, false);
    bits[63] = true;
    bits[64] = true;
    const bit_column packed = bit_column::pack(bits);
    ASSERT_EQ(packed.words.size(), 2u);
    EXPECT_EQ(packed.words[0], uint64_t{1} << 63);
    EXPECT_EQ(packed.words[1], uint64_t{1});
}

TEST_F(BitColumnTest, PackingNoBitsMakesNoWords) {
    const bit_column packed = bit_column::pack({});
    EXPECT_EQ(packed.row_count, 0u);
    EXPECT_TRUE(packed.words.empty());
}

TEST_F(BitColumnTest, PackingKeepsEveryBitAndUsesOneWordPerSixtyFourRowsRoundedUp) {
    std::mt19937_64 random(7);
    for (const size_t row_count : row_counts) {
        const std::vector<bool> bits = draw_bits(row_count, random);
        const bit_column packed = bit_column::pack(bits);
        EXPECT_EQ(packed.row_count, row_count);
        EXPECT_EQ(packed.words.size(), (row_count + 63) / 64);
        for (size_t row = 0; row < row_count; ++row) EXPECT_EQ(read(packed, row), bits[row]) << row_count << " " << row;
        EXPECT_TRUE(clear_past_the_last_row(packed)) << row_count;
    }
}

TEST_F(BitColumnTest, FillingWithTrueSetsEveryRowAndNoBitPastTheLast) {
    for (const size_t row_count : row_counts) {
        const bit_column filled = bit_column::fill(row_count, true);
        EXPECT_EQ(filled, bit_column::pack(std::vector<bool>(row_count, true))) << row_count;
        EXPECT_TRUE(clear_past_the_last_row(filled)) << row_count;
    }
}

TEST_F(BitColumnTest, FillingWithFalseClearsEveryRow) {
    for (const size_t row_count : row_counts)
        EXPECT_EQ(bit_column::fill(row_count, false), bit_column::pack(std::vector<bool>(row_count, false)))
            << row_count;
}

TEST_F(BitColumnTest, ColumnsOfTheSameBitsAreEqualAndOneBitApartAreNot) {
    std::mt19937_64 random(11);
    for (const size_t row_count : row_counts) {
        if (row_count == 0) continue;
        std::vector<bool> bits = draw_bits(row_count, random);
        EXPECT_EQ(bit_column::pack(bits), bit_column::pack(bits));
        bits[row_count - 1] = !bits[row_count - 1];
        const bit_column flipped = bit_column::pack(bits);
        bits[row_count - 1] = !bits[row_count - 1];
        EXPECT_NE(bit_column::pack(bits), flipped) << row_count;
    }
}

TEST_F(BitColumnTest, ColumnsOfDifferentRowCountsAreNotEqualEvenWhenTheirWordsAre) {
    EXPECT_NE(bit_column::pack({false}), bit_column::pack({false, false}));
}

TEST_F(BitColumnTest, ColumnsOrderAsTheirBitsDoSoTheyCanKeyAnOrderedSet) {
    const bit_column low = bit_column::pack({true, false});
    const bit_column high = bit_column::pack({false, true});
    EXPECT_TRUE(low < high || high < low);
    EXPECT_FALSE(low < low);
}

}
