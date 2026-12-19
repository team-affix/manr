#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"

namespace {

struct BitReaderTest : public ::testing::Test {
    bit_reader sut;
};

TEST_F(BitReaderTest, ReadsTheBitOfEachRowInTheFirstWord) {
    const bit_column read{.row_count = 3, .words = {uint64_t{0b101}}};
    EXPECT_TRUE(sut.read_bit(read, 0));
    EXPECT_FALSE(sut.read_bit(read, 1));
    EXPECT_TRUE(sut.read_bit(read, 2));
}

TEST_F(BitReaderTest, ReadsRowsOnBothSidesOfAWordBoundary) {
    const bit_column read{.row_count = 66, .words = {uint64_t{1} << 63, uint64_t{0b10}}};
    EXPECT_TRUE(sut.read_bit(read, 63));
    EXPECT_FALSE(sut.read_bit(read, 64));
    EXPECT_TRUE(sut.read_bit(read, 65));
    EXPECT_FALSE(sut.read_bit(read, 62));
}

TEST_F(BitReaderTest, ReadsBackEveryBitAColumnWasPackedFrom) {
    std::vector<bool> bits;
    for (size_t row = 0; row < 300; ++row) bits.push_back((row * 7 + row / 5) % 3 == 0);
    const bit_column read = bit_column::pack(bits);
    for (size_t row = 0; row < bits.size(); ++row) EXPECT_EQ(sut.read_bit(read, row), bits[row]) << row;
}

TEST_F(BitReaderTest, RefusesARowPastTheLastUnderDebug) {
    const bit_column read = bit_column::pack({true, true});
    EXPECT_THROW(sut.read_bit(read, 2), std::logic_error);
}

}
