#ifndef VALUE_TYPE_TABLE_HPP
#define VALUE_TYPE_TABLE_HPP

#include <typeindex>
#include <unordered_map>
#include "value_objects/value_type.hpp"

// The one place a type's equality and hash are found, keyed by the C++ type of its values. Each type is inserted once.
struct value_type_table {
    value_type_table();
    void insert(std::type_index type, value_type descriptor);
    const value_type& get(std::type_index type) const;
private:
    using map_t = std::unordered_map<std::type_index, value_type>;

    map_t descriptors_;
};

#endif
