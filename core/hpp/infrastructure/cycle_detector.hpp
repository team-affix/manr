#ifndef CYCLE_DETECTOR_HPP
#define CYCLE_DETECTOR_HPP

#include <unordered_set>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"

// Detects whether putting a definition into an expression would make a cycle: whether the definition reaches the
// expression, being defined by it, or calling or referencing a definition that does, and so on down.
struct cycle_detector {
    bool detect_cycle(const function_definition& placed, const expression* target) const;
private:
    using set_t = std::unordered_set<const function_definition*>;

    bool visit_definition(const function_definition& visited, const expression* target, set_t& seen) const;
};

#endif
