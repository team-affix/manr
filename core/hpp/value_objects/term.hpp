#ifndef TERM_HPP
#define TERM_HPP

#include <cstddef>
#include <memory>
#include <variant>
#include <vector>
#include "value_objects/function_definition.hpp"

// A tree of syntax not yet placed in an expression: what a synthesizer builds before it is written with node IDs.
// The same three kinds as a node. Its subtrees are held by value, so it has no `operator<=>`.
struct term {
    struct param {
        size_t index;
    };
    struct call {
        std::shared_ptr<const function_definition> definition;
        std::vector<term> children;
    };
    struct reference {
        std::shared_ptr<const function_definition> definition;
    };

    std::variant<param, call, reference> content;
};

#endif
