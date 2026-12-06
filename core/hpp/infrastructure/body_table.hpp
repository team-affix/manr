#ifndef BODY_TABLE_HPP
#define BODY_TABLE_HPP

#include <unordered_map>
#include "infrastructure/body.hpp"
#include "value_objects/function_definition.hpp"

// Maps each live body definition to its body, for work on syntax: following a call into its callee. It owns nothing.
// A definition enters when it is made and leaves when it is destroyed, through its deleter. Evaluation never reads
// it. The table must outlive the definitions.
struct body_table {
    body_table();
    void insert(const function_definition* definition, body* syntax);
    body* get(const function_definition* definition) const;
    void erase(const function_definition* definition);
private:
    using map_t = std::unordered_map<const function_definition*, body*>;

    map_t bodies_;
};

#endif
