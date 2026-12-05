#ifndef INVOCATION_HPP
#define INVOCATION_HPP

#include <any>
#include <memory>
#include <unordered_map>
#include <vector>
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/context_id.hpp"
#include "value_objects/node_position.hpp"

// One call of a context on one row of arguments: the output of every position of its body on that row, and the
// invocation each call position made. Positions are interned, so both maps hash by address; the body's root is the
// null position. An invocation owns its subcalls, so the invocations form a tree, and destroying one destroys
// everything it called. Invocations are made by the invocation registry, which knows every invocation of a context.
struct invocation {
    context_id context;
    std::vector<std::any> arguments;
    std::unordered_map<std::shared_ptr<const node_position>, std::any> outputs;
    std::unordered_map<std::shared_ptr<const node_position>, std::unique_ptr<invocation, invocation_releaser>>
        subcalls;
};

#endif
