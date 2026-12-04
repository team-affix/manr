#ifndef NODE_HPP
#define NODE_HPP

#include <compare>
#include <cstddef>
#include <variant>
#include <vector>
#include "value_objects/function_definition.hpp"

// One piece of syntax: a param, which reads the argument at `index` of the body it is in, or a call, which runs a
// function definition on the values of its children. Nodes are syntax only and never values.
struct node {
    struct param {
        size_t index;
        auto operator<=>(const param&) const = default;
    };
    struct call {
        const function_definition* definition;
        std::vector<const node*> children;
        auto operator<=>(const call&) const = default;
    };
    std::variant<param, call> content;
    auto operator<=>(const node&) const = default;
};

#endif
