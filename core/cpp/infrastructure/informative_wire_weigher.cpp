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
    std::vector<double> entropies(output.row_count + 1, 0.0);
    for (size_t rows = 1; rows <= output.row_count; ++rows)
        entropies[rows] = static_cast<double>(rows) * std::log2(static_cast<double>(rows));
    std::vector<std::optional<double>> weights(candidates.size());
    std::vector<size_t> places;
    std::vector<uint64_t> members;
    std::vector<uint64_t> member_ones;
    for (const mask_t& group : groups) {
        // The group's words that hold a row, which are few once the groups are many.
        places.clear();
        members.clear();
        member_ones.clear();
        size_t ones = 0;
        size_t rows = 0;
        for (size_t word = 0; word < word_count; ++word) {
            if (group[word] == 0) continue;
            places.push_back(word);
            members.push_back(group[word]);
            member_ones.push_back(group[word] & output.words[word]);
            ones += std::popcount(member_ones.back());
            rows += std::popcount(group[word]);
        }
        const bool mixed = ones != 0 && ones != rows;
        if (!mixed) continue;
        const double before = entropies[rows] - entropies[rows - ones] - entropies[ones];
        for (size_t index = 0; index < candidates.size(); ++index) {
            const std::vector<uint64_t>& words = candidates[index]->words;
            size_t high_ones = 0;
            size_t high_rows = 0;
            for (size_t place = 0; place < places.size(); ++place) {
                const uint64_t word = words[places[place]];
                high_ones += std::popcount(member_ones[place] & word);
                high_rows += std::popcount(members[place] & word);
            }
            const bool splits = high_rows != 0 && high_rows != rows;
            if (!splits) continue;
            const size_t low_ones = ones - high_ones;
            const size_t low_rows = rows - high_rows;
            const double high = entropies[high_rows] - entropies[high_rows - high_ones] - entropies[high_ones];
            const double low = entropies[low_rows] - entropies[low_rows - low_ones] - entropies[low_ones];
            // The two sides are summed first, so a column and its negation weigh the same to the last bit.
            const double lowered = before - (high + low);
            weights[index] = weights[index].value_or(0.0) + lowered;
        }
    }
    return weights;
}
