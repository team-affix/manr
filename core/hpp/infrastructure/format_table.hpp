#ifndef FORMAT_TABLE_HPP
#define FORMAT_TABLE_HPP

#include <typeindex>
#include <unordered_map>
#include "value_objects/type_format.hpp"

// The one place a base type's format is found, keyed by the C++ type of its values. Each type is inserted once.
struct format_table {
    format_table();
    void insert(std::type_index key, type_format format);
    const type_format& get(std::type_index key) const;
private:
    using map_t = std::unordered_map<std::type_index, type_format>;

    map_t formats_;
};

#endif
