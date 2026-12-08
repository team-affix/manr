#ifndef EVALUATION_HPP
#define EVALUATION_HPP

#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

struct evaluation;

// What one node did in one evaluation: the value it gave, the steps charged at the node itself, and the evaluations
// made there, which it owns. The steps inside those evaluations are theirs, so a total is counted, never stored. Moves
// only. It shares this file with `evaluation` because each holds the other.
struct record {
    std::any output;
    size_t steps;
    std::vector<std::unique_ptr<evaluation>> evaluations;
};

// One run of an expression on arguments: a record for every node. It keeps its expression alive. Values are opaque,
// so neither type has an `operator<=>`.
struct evaluation {
    std::shared_ptr<const ::expression> expression;
    std::vector<std::any> arguments;
    std::map<node_id, record> records;
};

#endif
