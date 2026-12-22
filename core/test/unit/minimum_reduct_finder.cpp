#include <cstddef>
#include <optional>
#include <random>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/minimum_reduct_finder.hpp"

namespace {

// Columns over the rows of every combination of `bits` inputs, input `index` being bit `index` of the row's number.
struct MinimumReductFinderTest : public ::testing::Test {
    minimum_reduct_finder sut;

    static std::vector<bit_column> make_inputs(size_t bits) {
        std::vector<bit_column> inputs;
        for (size_t index = 0; index < bits; ++index) {
            std::vector<bool> column;
            for (size_t row = 0; row < (size_t{1} << bits); ++row)
                column.push_back(((row >> index) & 1) != 0);
            inputs.push_back(bit_column::pack(column));
        }
        return inputs;
    }
    static std::vector<const bit_column*> point_at(const std::vector<bit_column>& columns) {
        std::vector<const bit_column*> pointed;
        for (const bit_column& column : columns)
            pointed.push_back(&column);
        return pointed;
    }
    // The column giving, on every row, the parity of the inputs at `indices`.
    static bit_column make_parity(size_t bits, const std::vector<size_t>& indices) {
        std::vector<bool> column;
        for (size_t row = 0; row < (size_t{1} << bits); ++row) {
            bool parity = false;
            for (const size_t index : indices)
                parity = parity != (((row >> index) & 1) != 0);
            column.push_back(parity);
        }
        return bit_column::pack(column);
    }
};

}

TEST_F(MinimumReductFinderTest, FindsTheTwoInputsOfAnXorAmongMany) {
    const std::vector<bit_column> inputs = make_inputs(6);
    const std::optional<std::vector<size_t>> found =
        sut.find_reduct(point_at(inputs), make_parity(6, {1, 4}), 2);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value(), (std::vector<size_t>{1, 4}));
}

TEST_F(MinimumReductFinderTest, FindsNoSetSmallerThanTheInputsAParityReads) {
    const std::vector<bit_column> inputs = make_inputs(6);
    EXPECT_FALSE(sut.find_reduct(point_at(inputs), make_parity(6, {0, 2, 5}), 2).has_value());
    EXPECT_EQ(sut.find_reduct(point_at(inputs), make_parity(6, {0, 2, 5}), 3).value(),
              (std::vector<size_t>{0, 2, 5}));
}

TEST_F(MinimumReductFinderTest, FindsTheEmptySetForAnOutputEveryRowGivesAlike) {
    const std::vector<bit_column> inputs = make_inputs(3);
    const std::optional<std::vector<size_t>> found =
        sut.find_reduct(point_at(inputs), bit_column::fill(8, true), 0);
    ASSERT_TRUE(found.has_value());
    EXPECT_TRUE(found.value().empty());
}

TEST_F(MinimumReductFinderTest, GivesTheFirstSetInOrderWhenSeveralDetermineTheOutput) {
    // Wires 0 and 2 are the same input, so {0} and {2} both determine it: the first is given.
    std::vector<bit_column> wires = make_inputs(2);
    wires.push_back(wires[0]);
    EXPECT_EQ(sut.find_reduct(point_at(wires), wires[0], 1).value(), (std::vector<size_t>{0}));
}

TEST_F(MinimumReductFinderTest, FindsASetOfAnyLargerSizeThatStillDeterminesTheOutput) {
    const std::vector<bit_column> inputs = make_inputs(4);
    const std::optional<std::vector<size_t>> found = sut.find_reduct(point_at(inputs), make_parity(4, {3}), 2);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().size(), 2u);
}

TEST_F(MinimumReductFinderTest, AgreesWithEveryRowPairOnRandomPartialRowsAcrossWordBoundaries) {
    std::mt19937_64 random(5);
    for (size_t trial = 0; trial < 40; ++trial) {
        const size_t row_count = 60 + random() % 140;
        std::vector<std::vector<bool>> columns(6, std::vector<bool>(row_count));
        std::vector<bool> output(row_count);
        for (size_t row = 0; row < row_count; ++row) {
            for (std::vector<bool>& column : columns)
                column[row] = (random() & 1) != 0;
            output[row] = columns[1][row] != (columns[3][row] && columns[4][row]);
        }
        std::vector<bit_column> wires;
        for (const std::vector<bool>& column : columns)
            wires.push_back(bit_column::pack(column));
        const std::optional<std::vector<size_t>> found =
            sut.find_reduct(point_at(wires), bit_column::pack(output), 3);
        ASSERT_TRUE(found.has_value()) << trial;
        for (size_t first = 0; first < row_count; ++first)
            for (size_t second = first + 1; second < row_count; ++second) {
                bool agree = true;
                for (const size_t wire : found.value())
                    agree = agree && columns[wire][first] == columns[wire][second];
                if (agree) {
                    EXPECT_EQ(output[first], output[second]) << trial;
                }
            }
    }
}

TEST_F(MinimumReductFinderTest, GivesUpOnceItHasTriedAsManyWiresAsItMay) {
    const std::vector<bit_column> inputs = make_inputs(8);
    const bit_column parity = make_parity(8, {5, 6, 7});
    EXPECT_FALSE(sut.find_reduct(point_at(inputs), parity, 3, 10).has_value());
    EXPECT_EQ(sut.find_reduct(point_at(inputs), parity, 3, 1000).value(), (std::vector<size_t>{5, 6, 7}));
}
