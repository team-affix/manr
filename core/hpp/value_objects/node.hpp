#ifndef NODE_HPP
#define NODE_HPP

#include <compare>
#include <cstddef>
#include <memory>
#include <variant>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/node_id.hpp"

// One piece of syntax: a param, which reads the argument at `index` of the expression it is in; a call, which runs a
// definition on the values of its children; or a reference, which is a definition as a function value. A node keeps
// the definition it names alive. Nodes are syntax only and never values.
struct node {
    struct param {
        size_t index;
        auto operator<=>(const param&) const = default;
    };
    struct call {
        std::shared_ptr<const function_definition> definition;
        std::vector<node_id> children;
        auto operator<=>(const call&) const = default;
    };
    struct reference {
        std::shared_ptr<const function_definition> definition;
        auto operator<=>(const reference&) const = default;
    };
    std::variant<param, call, reference> content;
    auto operator<=>(const node&) const = default;
};

#endif
