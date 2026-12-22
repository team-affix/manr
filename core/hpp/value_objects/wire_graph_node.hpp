#ifndef WIRE_GRAPH_NODE_HPP
#define WIRE_GRAPH_NODE_HPP

#include <cstddef>
#include <memory>
#include <variant>
#include <vector>
#include "value_objects/function_definition.hpp"

// One wire of a model being built: a param, which reads the input at `index`, or a call, which runs a definition on
// the wires at `children`, each an index of an earlier wire. Wires are listed in the order they are made, so a call's
// children come before it, and a wire read by several calls is one wire: the list is a graph, not a tree.
struct wire_graph_node {
    struct param {
        size_t index;
    };
    struct call {
        std::shared_ptr<const function_definition> definition;
        std::vector<size_t> children;
    };

    std::variant<param, call> content;
};

#endif
