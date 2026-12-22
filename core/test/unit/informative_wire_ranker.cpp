#include <cstddef>
#include <cstdint>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/informative_wire_ranker.hpp"

namespace {

// Rows over every combination of `count` inputs; input `index` is bit `index` of the row's number.
struct InformativeWireRankerTest : public ::testing::Test {
    informative_wire_ranker sut;

    static std::vector<bit_column> make_inputs(size_t count) {
        std::vector<bit_column> inputs;
        for (size_t index = 0; index < count; ++index) {
            std::vector<bool> bits;
            for (uint64_t row = 0; row < (uint64_t{1} << count); ++row)
                bits.push_back(((row >> index) & 1) != 0);
            inputs.push_back(bit_column::pack(bits));
        }
        return inputs;
    }
    static bit_column make_parity(const std::vector<bit_column>& inputs, const std::vector<size_t>& read) {
        bit_column parity = bit_column::fill(inputs.front().row_count, false);
        for (const size_t index : read)
            for (size_t word = 0; word < parity.words.size(); ++word)
                parity.words[word] ^= inputs[index].words[word];
        return parity;
    }
    static std::vector<const bit_column*> point_at(const std::vector<bit_column>& columns,
                                                   const std::vector<size_t>& indices) {
        std::vector<const bit_column*> pointed;
        for (const size_t index : indices)
            pointed.push_back(&columns[index]);
        return pointed;
    }
};

}

TEST_F(InformativeWireRankerTest, RanksFirstTheWireThatSettlesAParityBesideTheGivenOnes) {
    // y = x0 ^ x1 ^ x2: alone no input tells anything; given x0 and x1, x2 settles it.
    const std::vector<bit_column> inputs = make_inputs(5);
    const bit_column parity = make_parity(inputs, {0, 1, 2});
    const std::vector<size_t> ranked =
        sut.rank_wires(point_at(inputs, {0, 1}), point_at(inputs, {3, 4, 2}), parity, 1);
    EXPECT_EQ(ranked, (std::vector<size_t>{2}));
}

TEST_F(InformativeWireRankerTest, KeepsTheCandidatesOrderWhenNoneTellsAnything) {
    const std::vector<bit_column> inputs = make_inputs(4);
    const bit_column parity = make_parity(inputs, {0, 1});
    EXPECT_EQ(sut.rank_wires({}, point_at(inputs, {2, 3, 0}), parity, 3), (std::vector<size_t>{0, 1, 2}));
}

TEST_F(InformativeWireRankerTest, RanksAWireAgreeingWithTheOutputAboveOneAgreeingOnlyInPart) {
    // y = x0 and x1: x0 tells more of it than x2, which tells nothing.
    const std::vector<bit_column> inputs = make_inputs(3);
    bit_column both = inputs[0];
    for (size_t word = 0; word < both.words.size(); ++word)
        both.words[word] &= inputs[1].words[word];
    EXPECT_EQ(sut.rank_wires({}, point_at(inputs, {2, 0}), both, 2), (std::vector<size_t>{1, 0}));
}

TEST_F(InformativeWireRankerTest, GivesAtMostAsManyAsAskedForOrAsThereAre) {
    const std::vector<bit_column> inputs = make_inputs(3);
    EXPECT_EQ(sut.rank_wires({}, point_at(inputs, {0, 1, 2}), inputs[1], 1), (std::vector<size_t>{1}));
    EXPECT_EQ(sut.rank_wires({}, point_at(inputs, {0, 1}), inputs[1], 5).size(), 2u);
}

TEST_F(InformativeWireRankerTest, ScoresNothingOnAnOutputTheGivenWiresAlreadySettle) {
    const std::vector<bit_column> inputs = make_inputs(3);
    EXPECT_EQ(sut.rank_wires(point_at(inputs, {1}), point_at(inputs, {2, 0}), inputs[1], 2),
              (std::vector<size_t>{0, 1}));
}
