#ifndef EQUALITY_TABLE_HPP
#define EQUALITY_TABLE_HPP

#include <typeindex>
#include <unordered_map>
#include "value_objects/type_equality.hpp"

// The one place a base type's equality is found, keyed by the C++ type of its values. Each type is inserted once.
struct equality_table {
    equality_table();
    void insert(std::type_index key, type_equality equality);
    const type_equality& get(std::type_index key) const;
private:
    using map_t = std::unordered_map<std::type_index, type_equality>;

    map_t equalities_;
};

#endif
