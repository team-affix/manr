#ifndef ABS_INDEX_TABLE_HPP
#define ABS_INDEX_TABLE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>
#include "value_objects/expr.hpp"

// The interned de Bruijn indices: the symbol of `#k` at position k, and the index of each symbol.
struct abs_index_table {
    abs_index_table();
    // How many indices are held: `#0` up to `#(size - 1)`.
    size_t size() const;
    uint32_t get_symbol(size_t index) const;
    // Holds `symbol` as the next index, `#size`.
    void insert(uint32_t symbol);
    // The index e is, when e is a held index symbol.
    std::optional<size_t> find_index(const expr* e) const;
private:
    std::vector<uint32_t> symbols_;
    std::unordered_map<uint32_t, size_t> indices_;
};

#endif
