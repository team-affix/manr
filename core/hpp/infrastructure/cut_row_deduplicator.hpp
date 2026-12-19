#ifndef CUT_ROW_DEDUPLICATOR_HPP
#define CUT_ROW_DEDUPLICATOR_HPP

#include <cstddef>
#include <unordered_set>
#include <vector>
#include "value_objects/cut_row.hpp"
#include "value_objects/example.hpp"
#include "debug_assert.hpp"

// Reads what a cut saw as examples, one per distinct input, in the order each input is first seen: the evaluations'
// rows in turn, and in each its data rows in order. A cut inside a helper sees every row of every call, most of them
// repeats, so the repeats are dropped as they are read and never all held at once.
template<typename IReadBit>
struct cut_row_deduplicator {
    cut_row_deduplicator(IReadBit& read_bit);
    std::vector<example> deduplicate_rows(const std::vector<cut_row>& rows) const;
private:
    IReadBit& read_bit_;
};

#define CUT_ROW_DEDUPLICATOR_TEMPLATE template<typename IReadBit>
#define CUT_ROW_DEDUPLICATOR cut_row_deduplicator<IReadBit>

CUT_ROW_DEDUPLICATOR_TEMPLATE
CUT_ROW_DEDUPLICATOR::cut_row_deduplicator(IReadBit& read_bit)
    : read_bit_(read_bit) {}

CUT_ROW_DEDUPLICATOR_TEMPLATE
std::vector<example> CUT_ROW_DEDUPLICATOR::deduplicate_rows(const std::vector<cut_row>& rows) const {
    std::unordered_set<std::vector<bool>> seen;
    std::vector<example> kept;
    for (const cut_row& row : rows) {
        const columns& inputs = row.seen.inputs;
        DEBUG_ASSERT(row.seen.output.row_count == inputs.row_count);
        std::vector<bool> read(inputs.bits.size());
        for (size_t data_row = 0; data_row < inputs.row_count; ++data_row) {
            for (size_t input = 0; input < inputs.bits.size(); ++input)
                read[input] = read_bit_.read_bit(inputs.bits[input], data_row);
            if (!seen.insert(read).second) continue;
            kept.push_back(example{.inputs = read, .output = read_bit_.read_bit(row.seen.output, data_row)});
        }
    }
    return kept;
}

#undef CUT_ROW_DEDUPLICATOR_TEMPLATE
#undef CUT_ROW_DEDUPLICATOR

#endif
