#ifndef TRACING_EVALUATOR_HPP
#define TRACING_EVALUATOR_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Runs an expression on arguments and returns the evaluation it made: a record for every node, under every root. A call runs its
// definition's callable, whatever the definition is, handing it the record being computed, which is charged the
// call's step and owns the evaluations made there.
struct tracing_evaluator {
    std::unique_ptr<evaluation> evaluate(std::shared_ptr<const expression> e, std::vector<bool> arguments,
                                         size_t& remaining_steps) const;
private:
    bool evaluate_node(evaluation& made, node_id id, size_t& remaining_steps) const;
};

#endif
