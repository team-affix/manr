#include "infrastructure/column_grouper.hpp"
#include <cstdint>
#include <map>

std::vector<size_t> column_grouper::group_columns(const std::vector<bit_column>& columns) const {
    std::map<std::vector<uint64_t>, size_t> firsts;
    std::vector<size_t> groups(columns.size());
    for (size_t index = 0; index < columns.size(); ++index) {
        // A column and its negation are told apart by their first row: the one that starts with 0 stands for both.
        const bit_column& column = columns[index];
        std::vector<uint64_t> words = column.words;
        const bool negated = column.row_count > 0 && (words.front() & 1) != 0;
        const bit_column ones = bit_column::fill(column.row_count, true);
        for (size_t word = 0; word < words.size(); ++word)
            if (negated) words[word] = ~words[word] & ones.words[word];
        groups[index] = firsts.try_emplace(std::move(words), index).first->second;
    }
    return groups;
}
