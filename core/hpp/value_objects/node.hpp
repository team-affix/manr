#ifndef NODE_HPP
#define NODE_HPP

#include <compare>
#include <cstddef>
#include <memory>
#include <variant>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/node_id.hpp"

// One piece of syntax: a param, which reads the argument at `index` of the expression it is in, or a call, which runs
// a definition on the bits of its children. No function is a value, so nothing refers to one but a call. A node keeps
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
    std::variant<param, call> content;
    auto operator<=>(const node&) const = default;
};

#endif
