#include "infrastructure/informative_wire_weigher.hpp"
#include <bit>
#include <cmath>

std::vector<std::optional<double>> informative_wire_weigher::weigh_wires(
    const std::vector<const bit_column*>& given, const std::vector<const bit_column*>& candidates,
    const bit_column& output) const {
    const size_t word_count = output.words.size();
    std::vector<mask_t> groups{bit_column::fill(output.row_count, true).words};
    for (const bit_column* const column : given) {
        std::vector<mask_t> split;
        for (const mask_t& group : groups) {
            mask_t high(word_count);
            mask_t low(word_count);
            bool has_high = false;
            bool has_low = false;
            for (size_t word = 0; word < word_count; ++word) {
                high[word] = group[word] & column->words[word];
                low[word] = group[word] & ~column->words[word];
                has_high = has_high || high[word] != 0;
                has_low = has_low || low[word] != 0;
            }
            if (has_high) split.push_back(std::move(high));
            if (has_low) split.push_back(std::move(low));
        }
        groups = std::move(split);
    }
    std::vector<std::optional<double>> weights(candidates.size());
    for (const mask_t& group : groups) {
        size_t ones = 0;
        size_t rows = 0;
        for (size_t word = 0; word < word_count; ++word) {
            ones += std::popcount(group[word] & output.words[word]);
            rows += std::popcount(group[word]);
        }
        const bool mixed = ones != 0 && ones != rows;
        if (!mixed) continue;
        const double before = weigh_entropy(rows - ones, ones);
        for (size_t index = 0; index < candidates.size(); ++index) {
            const bit_column& column = *candidates[index];
            size_t high_ones = 0;
            size_t high_rows = 0;
            for (size_t word = 0; word < word_count; ++word) {
                const uint64_t high = group[word] & column.words[word];
                high_ones += std::popcount(high & output.words[word]);
                high_rows += std::popcount(high);
            }
            const bool splits = high_rows != 0 && high_rows != rows;
            if (!splits) continue;
            const size_t low_ones = ones - high_ones;
            const size_t low_rows = rows - high_rows;
            const double lowered = before - weigh_entropy(high_rows - high_ones, high_ones)
                                   - weigh_entropy(low_rows - low_ones, low_ones);
            weights[index] = weights[index].value_or(0.0) + lowered;
        }
    }
    return weights;
}

double informative_wire_weigher::weigh_entropy(size_t zeros, size_t ones) {
    const double rows = static_cast<double>(zeros + ones);
    if (zeros == 0 || ones == 0) return 0.0;
    return rows * std::log2(rows) - static_cast<double>(zeros) * std::log2(static_cast<double>(zeros))
           - static_cast<double>(ones) * std::log2(static_cast<double>(ones));
}
