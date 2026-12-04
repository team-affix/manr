#ifndef TYPE_TABLE_HPP
#define TYPE_TABLE_HPP

#include <typeindex>
#include <unordered_map>
#include "value_objects/type.hpp"

// The one place a type's equality and hash are found, keyed by the C++ type of its values. Each type is inserted once.
struct type_table {
    type_table();
    void insert(std::type_index key, type descriptor);
    const type& get(std::type_index key) const;
private:
    using map_t = std::unordered_map<std::type_index, type>;

    map_t types_;
};

#endif
