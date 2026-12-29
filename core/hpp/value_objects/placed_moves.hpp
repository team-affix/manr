#ifndef PLACED_MOVES_HPP
#define PLACED_MOVES_HPP

#include <utility>
#include <vector>
#include "value_objects/dag_merge.hpp"
#include "value_objects/dag_rewrites.hpp"
#include "value_objects/evaluation.hpp"

// What can be made at one place of shared syntax: the rewrites of the laws that can be written there; whether the
// place calls a helper, so that its call can be inlined; its merges, and the evaluations of its expression, each with
// the trace record it is under, that a merge is written through; and whether the model has a helper to reuse. Holds
// rewrites, so it has no `operator<=>`.
struct placed_moves {
    dag_rewrites rewrites;
    bool inlinable;
    std::vector<dag_merge> merges;
    std::vector<std::pair<evaluation*, record*>> evaluations;
    bool reusable;
};

#endif
