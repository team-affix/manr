#ifndef DAG_REWRITES_HPP
#define DAG_REWRITES_HPP

#include <vector>
#include "value_objects/dag_rewrite.hpp"

// The rewrites of the laws that can be written at one place, those of laws that never grow the model apart from those
// of laws that may. Holds rewrites, so it has no `operator<=>`.
struct dag_rewrites {
    std::vector<dag_rewrite> nongrowing;
    std::vector<dag_rewrite> growing;
};

#endif
