#ifndef ARITH_LITERAL_TABLE_HPP
#define ARITH_LITERAL_TABLE_HPP

#include <cstdint>
#include <optional>
#include <unordered_map>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

// The interned integer literals: the value of each literal symbol.
struct arith_literal_table {
    arith_literal_table();
    // Holds `value` as the value of `symbol`, unless the symbol already has one.
    void insert(uint32_t symbol, const integer& value);
    // The value e is, when e is a held literal symbol.
    std::optional<integer> find_value(const expr* e) const;
private:
    std::unordered_map<uint32_t, integer> values_;
};

#endif
