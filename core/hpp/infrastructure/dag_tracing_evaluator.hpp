#ifndef DAG_TRACING_EVALUATOR_HPP
#define DAG_TRACING_EVALUATOR_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Runs an expression of shared syntax on every row of its arguments at once and returns the evaluation it made: a
// record for every node, under every root, each with a bit per row. Each node is run once, however many parents
// read it, and is charged once. A param's bits are its argument's column. A call runs its definition's callable on
// its children's bits, handing it the record being computed, which is charged the call's step and owns the
// evaluations made there.
struct dag_tracing_evaluator {
    std::unique_ptr<evaluation> evaluate(std::shared_ptr<const expression> e, columns arguments,
                                         size_t& remaining_steps) const;
private:
    const std::vector<bool>& evaluate_node(evaluation& made, node_id id, size_t& remaining_steps) const;
};

#endif
