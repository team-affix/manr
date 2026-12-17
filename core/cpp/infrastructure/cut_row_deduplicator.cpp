#include "infrastructure/cut_row_deduplicator.hpp"
#include <cstddef>
#include <unordered_set>
#include "debug_assert.hpp"

std::vector<example> cut_row_deduplicator::deduplicate_rows(const std::vector<cut_row>& rows) const {
    std::unordered_set<std::vector<bool>> seen;
    std::vector<example> kept;
    for (const cut_row& row : rows) {
        const columns& inputs = row.seen.inputs;
        DEBUG_ASSERT(row.seen.output.size() == inputs.row_count);
        std::vector<bool> read(inputs.bits.size());
        for (size_t data_row = 0; data_row < inputs.row_count; ++data_row) {
            for (size_t input = 0; input < inputs.bits.size(); ++input)
                read[input] = inputs.bits[input][data_row];
            if (!seen.insert(read).second) continue;
            kept.push_back(example{.inputs = read, .output = row.seen.output[data_row]});
        }
    }
    return kept;
}
