#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/informative_wire_weigher.hpp"

namespace {

using weights_t = std::vector<std::optional<double>>;

// Rows over every combination of `count` inputs; input `index` is bit `index` of the row's number.
struct InformativeWireWeigherTest : public ::testing::Test {
    informative_wire_weigher sut;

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

TEST_F(InformativeWireWeigherTest, AWireThatSettlesAParityBesideTheGivenOnesWeighsEveryRow) {
    // y = x0 ^ x1 ^ x2: given x0 and x1, x2 settles each of four groups of eight rows, one bit a row; x3 and x4
    // split the groups but tell nothing.
    const std::vector<bit_column> inputs = make_inputs(5);
    const bit_column parity = make_parity(inputs, {0, 1, 2});
    EXPECT_EQ(sut.weigh_wires(point_at(inputs, {0, 1}), point_at(inputs, {3, 4, 2}), parity),
              (weights_t{0.0, 0.0, 32.0}));
}

TEST_F(InformativeWireWeigherTest, AWireAgreeingWithTheOutputWeighsMoreThanOneAgreeingOnlyInPart) {
    // y = x0 and x1: x0 lowers the entropy of eight rows, two of them true, to that of four rows, two true.
    const std::vector<bit_column> inputs = make_inputs(3);
    bit_column both = inputs[0];
    for (size_t word = 0; word < both.words.size(); ++word)
        both.words[word] &= inputs[1].words[word];
    const weights_t weights = sut.weigh_wires({}, point_at(inputs, {2, 0}), both);
    EXPECT_EQ(weights[0], std::optional<double>(0.0));
    EXPECT_NEAR(weights[1].value(), 8 * 3 - 6 * std::log2(6.0) - 2 - 4, 1e-9);
}

TEST_F(InformativeWireWeigherTest, AWireOnAnOutputTheGivenWiresAlreadySettleWeighsNothingAtAll) {
    const std::vector<bit_column> inputs = make_inputs(3);
    EXPECT_EQ(sut.weigh_wires(point_at(inputs, {1}), point_at(inputs, {2, 0}), inputs[1]),
              (weights_t{std::nullopt, std::nullopt}));
}

TEST_F(InformativeWireWeigherTest, AWireThatSplitsNoGroupOfMixedOutputsWeighsNothingAtAll) {
    // y = x0 and x1; given x0, only the rows where x0 holds are mixed, and x0 itself splits none of them.
    const std::vector<bit_column> inputs = make_inputs(2);
    bit_column both = inputs[0];
    for (size_t word = 0; word < both.words.size(); ++word)
        both.words[word] &= inputs[1].words[word];
    const bit_column never = bit_column::fill(4, false);
    const std::vector<const bit_column*> candidates{&inputs[0], &never, &inputs[1]};
    EXPECT_EQ(sut.weigh_wires(point_at(inputs, {0}), candidates, both),
              (weights_t{std::nullopt, std::nullopt, 2.0}));
}
