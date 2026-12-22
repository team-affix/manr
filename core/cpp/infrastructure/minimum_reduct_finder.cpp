#include "infrastructure/minimum_reduct_finder.hpp"
#include "debug_assert.hpp"

minimum_reduct_finder::minimum_reduct_finder() {}

std::optional<std::vector<size_t>> minimum_reduct_finder::find_reduct(const std::vector<const bit_column*>& wires,
                                                                      const bit_column& output, size_t size,
                                                                      size_t max_tries) const {
    std::vector<mask_t> masks;
    const mask_t every_row = bit_column::fill(output.row_count, true).words;
    if (test_mixed(every_row, output)) masks.push_back(every_row);
    std::vector<size_t> chosen;
    size_t tries_left = max_tries;
    if (!choose_wires(wires, output, size, 0, masks, chosen, tries_left)) return std::nullopt;
    return chosen;
}

bool minimum_reduct_finder::choose_wires(const std::vector<const bit_column*>& wires, const bit_column& output,
                                         size_t size, size_t first, const std::vector<mask_t>& masks,
                                         std::vector<size_t>& chosen, size_t& tries_left) const {
    if (chosen.size() == size) return masks.empty();
    const size_t left = size - chosen.size();
    for (size_t index = first; index + left <= wires.size(); ++index) {
        if (tries_left == 0) return false;
        --tries_left;
        const bit_column& column = *wires[index];
        DEBUG_ASSERT(column.row_count == output.row_count);
        std::vector<mask_t> split;
        for (const mask_t& mask : masks) {
            mask_t ones(mask.size());
            mask_t zeros(mask.size());
            for (size_t word = 0; word < mask.size(); ++word) {
                ones[word] = mask[word] & column.words[word];
                zeros[word] = mask[word] & ~column.words[word];
            }
            if (test_mixed(ones, output)) split.push_back(std::move(ones));
            if (test_mixed(zeros, output)) split.push_back(std::move(zeros));
        }
        chosen.push_back(index);
        if (choose_wires(wires, output, size, index + 1, split, chosen, tries_left)) return true;
        chosen.pop_back();
    }
    return false;
}

bool minimum_reduct_finder::test_mixed(const mask_t& mask, const bit_column& output) {
    bool any_one = false;
    bool any_zero = false;
    for (size_t word = 0; word < mask.size(); ++word) {
        any_one = any_one || (mask[word] & output.words[word]) != 0;
        any_zero = any_zero || (mask[word] & ~output.words[word]) != 0;
    }
    return any_one && any_zero;
}
