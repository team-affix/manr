#ifndef DEFAULT_BANKED_TERM_HPP
#define DEFAULT_BANKED_TERM_HPP

#include <any>
#include <cstddef>
#include <vector>
#include "value_objects/term.hpp"

struct type;

// A term the enumerator kept: the term, the type of its values, the value it gives on each input row, and its size in
// nodes.
struct default_banked_term {
    term built;
    const type* value_type;
    std::vector<std::any> values;
    size_t size;
};

#endif
