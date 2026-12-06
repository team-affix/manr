#ifndef INLINED_CALL_HPP
#define INLINED_CALL_HPP

#include <compare>
#include <utility>
#include <vector>
#include "value_objects/node_id.hpp"

// What inlining a call did to the caller's syntax. `copied` pairs each node of the callee that is not a param with
// its copy in the caller. A param's first occurrence became the argument's own node; `duplicated` pairs an argument
// node with each further copy of it, made for a param that occurs again. `unread` is the nodes of the argument
// subtrees no param read, which were erased, each before its children.
struct inlined_call {
    std::vector<std::pair<node_id, node_id>> copied;
    std::vector<std::pair<node_id, node_id>> duplicated;
    std::vector<node_id> unread;
    auto operator<=>(const inlined_call&) const = default;
};

#endif
